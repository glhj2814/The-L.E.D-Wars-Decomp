/* Smacker video decoder. All input is untrusted: every read is bounds-checked, and reading past the
   end of a bit stream yields zeros and sets a flag. */
#include "smk.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER = 104, TRACKS = 7, MAX_DIM = 8192, MAX_PCM = 1 << 24, MAX_NODES = 1 << 24 };
#define NODE 0x80000000u            /* branch: low bits index the right child, the left child is next */
#define NONE 0x7fffffffu

typedef struct { const uint8_t *p, *end; unsigned acc, n; int over; } Bits;     /* LSB first */
typedef struct { uint32_t node[511]; } ByteTree;
/* 16-bit symbols; the leaves at last[] always hold the three most recent symbols */
typedef struct { uint32_t *node, last[3]; } WordTree;
enum { T_MMAP, T_MCLR, T_FULL, T_TYPE, T_COUNT };

struct Smk {
    uint8_t *data;
    size_t size, *offset;           /* offset[i]..offset[i+1] is frame i */
    const uint8_t *frame_type;
    int v4, ring, cur, status, pal_changed;
    SmkInfo info;
    WordTree tree[T_COUNT];
    uint8_t *pixels, palette[768];
    struct { uint8_t *buf; unsigned cap, bytes; } pcm[TRACKS];
};

static uint32_t rd32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* ---- bit stream and Huffman trees ---- */

static void bits_init(Bits *b, const uint8_t *p, const uint8_t *end) {
    b->p = p; b->end = end; b->acc = b->n = 0; b->over = 0;
}
static unsigned bit(Bits *b) {
    unsigned v;
    if (!b->n) {
        if (b->p < b->end) b->acc = *b->p++;
        else { b->acc = 0; b->over = 1; }
        b->n = 8;
    }
    v = b->acc & 1; b->acc >>= 1; b->n--;
    return v;
}
static unsigned bits(Bits *b, int n) {
    unsigned v = 0; int i;
    for (i = 0; i < n; i++) v |= bit(b) << i;
    return v;
}
static uint32_t find_leaf(Bits *b, const uint32_t *node) {
    uint32_t i = 0;
    while (node[i] & NODE) i = bit(b) ? node[i] & ~NODE : i + 1;
    return i;
}
#define BYTE_SYM(b, t) ((t)->node[find_leaf(b, (t)->node)])

/* Trees are stored in preorder: 1 = branch, 0 = leaf followed by its symbol. While building,
   branches whose right child has not started yet form a list threaded through their own slots. */
static int read_byte_tree(Bits *b, ByteTree *t) {
    uint32_t n = 0, pending = NONE, up;
    t->node[0] = 0;
    if (!bit(b)) return 0;          /* absent: the symbol is always 0 */
    for (;;) {
        if (n >= 511 || b->over) return -1;
        if (bit(b)) { t->node[n] = pending; pending = n++; continue; }
        t->node[n++] = bits(b, 8);
        if (pending == NONE) break;
        up = t->node[pending]; t->node[pending] = NODE | n; pending = up;
    }
    bit(b);                         /* terminator */
    return b->over ? -1 : 0;
}

static int read_word_tree(Bits *b, WordTree *t) {
    ByteTree lo, hi;
    uint32_t n = 0, cap = 1024, pending = NONE, up, v, *grown;
    unsigned esc[3]; int i;
    if (!(t->node = malloc((cap + 3) * sizeof *t->node))) return -1;
    t->last[0] = t->last[1] = t->last[2] = NONE;
    if (!bit(b)) t->node[n++] = 0;
    else {
        if (read_byte_tree(b, &lo) || read_byte_tree(b, &hi)) return -1;
        for (i = 0; i < 3; i++) esc[i] = bits(b, 16);
        for (;;) {
            if (n >= MAX_NODES || b->over) return -1;
            if (n == cap) {
                cap *= 2;
                if (!(grown = realloc(t->node, (cap + 3) * sizeof *t->node))) return -1;
                t->node = grown;
            }
            if (bit(b)) { t->node[n] = pending; pending = n++; continue; }
            v = BYTE_SYM(b, &lo);
            v |= BYTE_SYM(b, &hi) << 8;
            for (i = 0; i < 3; i++) if (v == esc[i]) { t->last[i] = n; v = 0; break; }
            t->node[n++] = v;
            if (pending == NONE) break;
            up = t->node[pending]; t->node[pending] = NODE | n; pending = up;
        }
        bit(b);
    }
    for (i = 0; i < 3; i++) if (t->last[i] == NONE) { t->node[n] = 0; t->last[i] = n++; }
    return b->over ? -1 : 0;
}

static unsigned word_sym(Bits *b, WordTree *t) {
    uint32_t *node = t->node, v = node[find_leaf(b, node)];
    if (v != node[t->last[0]]) {
        node[t->last[2]] = node[t->last[1]];
        node[t->last[1]] = node[t->last[0]];
        node[t->last[0]] = v;
    }
    return v;
}

/* ---- frame parts ---- */

static int decode_palette(Smk *s, const uint8_t *p, const uint8_t *end) {
    uint8_t old[768];
    unsigned dst = 0, src, n; int i;
    memcpy(old, s->palette, sizeof old);
    while (dst < 256) {
        if (p >= end) return -1;
        if (*p & 0x80) dst += (*p++ & 0x7f) + 1;            /* keep a run */
        else if (*p & 0x40) {                               /* copy a run of the old palette */
            if (end - p < 2) return -1;
            n = (p[0] & 0x3f) + 1; src = p[1]; p += 2;
            if (n > 256 - dst || n > 256 - src) return -1;
            memcpy(s->palette + dst * 3, old + src * 3, n * 3);
            dst += n;
        } else {                                            /* new colour, 6 bits per channel */
            if (end - p < 3) return -1;
            for (i = 0; i < 3; i++) {
                n = *p++ & 0x3f;
                s->palette[dst * 3 + i] = (uint8_t)(n << 2 | n >> 4);
            }
            dst++;
        }
    }
    return 0;
}

static int decode_audio(Smk *s, int track, const uint8_t *p, const uint8_t *end) {
    int channels = s->info.audio[track].channels, wide = s->info.audio[track].bits == 16;
    unsigned bytes, i, n, ch, pred[2] = { 0, 0 };
    uint8_t *out;
    ByteTree tree[4];
    Bits b;
    if (!s->info.audio[track].present) return 0;
    if (s->info.audio[track].compressed) {
        if (end - p < 4) return -1;
        bytes = rd32(p); p += 4;
    } else bytes = (unsigned)(end - p);
    if (bytes > MAX_PCM) return -1;
    if (bytes > s->pcm[track].cap) {
        if (!(out = realloc(s->pcm[track].buf, bytes))) return -1;
        s->pcm[track].buf = out; s->pcm[track].cap = bytes;
    }
    out = s->pcm[track].buf;
    if (!s->info.audio[track].compressed) {
        if (bytes) memcpy(out, p, bytes);
        s->pcm[track].bytes = bytes;
        return 0;
    }
    bits_init(&b, p, end);
    if (!bit(&b)) return 0;         /* no sound in this chunk */
    if ((int)bit(&b) + 1 != channels || (int)bit(&b) != wide) return -1;
    for (i = 0; i < (unsigned)(channels << wide); i++) if (read_byte_tree(&b, &tree[i])) return -1;
    /* Each channel starts with a full sample (right channel first, 16-bit ones high byte first);
       everything after that is a difference. */
    for (ch = channels; ch--; ) {
        pred[ch] = bits(&b, 8);
        if (wide) pred[ch] = pred[ch] << 8 | bits(&b, 8);
    }
    n = bytes / (unsigned)(channels << wide) * channels;
    for (i = 0; i < n; i++) {
        ch = channels == 2 ? i & 1 : 0;
        if (i >= (unsigned)channels) {
            if (wide) {
                pred[ch] += BYTE_SYM(&b, &tree[ch * 2]);
                pred[ch] += BYTE_SYM(&b, &tree[ch * 2 + 1]) << 8;
            } else pred[ch] += BYTE_SYM(&b, &tree[ch]);
        }
        if (b.over) break;
        if (wide) { out[i * 2] = (uint8_t)pred[ch]; out[i * 2 + 1] = (uint8_t)(pred[ch] >> 8); }
        else out[i] = (uint8_t)pred[ch];
    }
    s->pcm[track].bytes = i << wide;
    return i < n ? -1 : 0;
}

static int decode_video(Smk *s, const uint8_t *p, const uint8_t *end) {
    static const uint16_t long_run[5] = { 128, 256, 512, 1024, 2048 };
    size_t w = (size_t)s->info.width;
    unsigned bw = s->info.width / 4, blocks = bw * (s->info.height / 4), blk = 0;
    unsigned type, run, mode, colors, map, a, c, x, y; int i;
    uint8_t *out;
    WordTree *t = s->tree;
    Bits b;
    bits_init(&b, p, end);
    for (i = 0; i < T_COUNT; i++)
        for (x = 0; x < 3; x++) t[i].node[t[i].last[x]] = 0;
    while (blk < blocks) {
        type = word_sym(&b, &t[T_TYPE]);
        run = type >> 2 & 0x3f;
        run = run < 59 ? run + 1 : long_run[run - 59];
        if (run > blocks - blk) run = blocks - blk;
        if (b.over) return -1;
        if ((type & 3) == 2) { blk += run; continue; }      /* unchanged */
        mode = 0;
        if ((type & 3) == 1 && s->v4) mode = bit(&b) ? 1 : bit(&b) ? 2 : 0;
        for (; run--; blk++) {
            out = s->pixels + blk / bw * 4 * w + blk % bw * 4;
            switch (type & 3) {
            case 0:                                         /* two colours and a bit mask */
                colors = word_sym(&b, &t[T_MCLR]);
                map = word_sym(&b, &t[T_MMAP]);
                for (y = 0; y < 4; y++, out += w)
                    for (x = 0; x < 4; x++, map >>= 1)
                        out[x] = (uint8_t)(map & 1 ? colors >> 8 : colors);
                break;
            case 1:
                if (mode == 1) for (y = 0; y < 4; y += 2, out += 2 * w) {       /* 2x2 pixels */
                    a = word_sym(&b, &t[T_FULL]);
                    out[0] = out[1] = out[w] = out[w + 1] = (uint8_t)a;
                    out[2] = out[3] = out[w + 2] = out[w + 3] = (uint8_t)(a >> 8);
                } else for (y = 0; y < 4; y++, out += w) {
                    a = word_sym(&b, &t[T_FULL]);           /* right half comes first */
                    c = word_sym(&b, &t[T_FULL]);
                    out[0] = (uint8_t)c; out[1] = (uint8_t)(c >> 8);
                    out[2] = (uint8_t)a; out[3] = (uint8_t)(a >> 8);
                    if (mode == 2) { memcpy(out + w, out, 4); out += w; y++; }  /* doubled rows */
                }
                break;
            case 3:                                         /* one colour */
                for (y = 0; y < 4; y++, out += w) memset(out, type >> 8, 4);
                break;
            }
            if (b.over) return -1;
        }
    }
    return 0;
}

static int decode(Smk *s, int index, int want_audio) {
    const uint8_t *p, *end;
    unsigned type = s->frame_type[index]; size_t n;
    int i, bad = 0;
    s->pal_changed = 0;
    for (i = 0; i < TRACKS; i++) s->pcm[i].bytes = 0;
    if (s->offset[index + 1] == s->offset[index]) return 0;     /* empty: nothing changes */
    if (s->offset[index] >= s->size) return -1;
    p = s->data + s->offset[index];
    end = s->data + (s->offset[index + 1] < s->size ? s->offset[index + 1] : s->size);
    if (type & 1) {
        if (p >= end || !*p || (n = (size_t)*p * 4) > (size_t)(end - p)) return -1;
        s->pal_changed = 1;
        bad |= decode_palette(s, p + 1, p + n);
        p += n;
    }
    for (i = 0; i < TRACKS; i++) if (type >> (i + 1) & 1) {
        if (end - p < 4 || (n = rd32(p)) < 4 || n > (size_t)(end - p)) return -1;
        if (want_audio) bad |= decode_audio(s, i, p + 4, p + n);
        p += n;
    }
    return bad | decode_video(s, p, end);
}

/* ---- interface ---- */

Smk *smk_open_memory(const void *data, size_t size) {
    const uint8_t *h = data, *p;
    uint32_t w, ht, frames, total, trees, flags, rate, i;
    size_t at; int32_t pace; Bits b; Smk *s;
    if (!data || size < HEADER || memcmp(h, "SMK", 3) || (h[3] != '2' && h[3] != '4')) return NULL;
    w = rd32(h + 4); ht = rd32(h + 8); frames = rd32(h + 12); flags = rd32(h + 20); trees = rd32(h + 52);
    if (!w || !ht || w > MAX_DIM || ht > MAX_DIM || !frames || frames >= (size - HEADER) / 5 + 1) return NULL;
    total = frames + (flags & 1);
    if (total > (size - HEADER) / 5) return NULL;
    at = HEADER + (size_t)total * 5;
    if (trees > size - at) return NULL;
    if (!(s = calloc(1, sizeof *s))) return NULL;
    s->data = malloc(size);
    s->offset = malloc(((size_t)total + 1) * sizeof *s->offset);
    s->pixels = calloc(w, ht);
    if (!s->data || !s->offset || !s->pixels) goto fail;
    h = memcpy(s->data, data, size);
    s->size = size; s->v4 = h[3] == '4'; s->ring = flags & 1; s->cur = -1;

    s->info.width = (int)w; s->info.height = (int)ht; s->info.frames = (int)frames;
    s->info.y_scale = flags & 6 ? 2 : 1;
    pace = (int32_t)rd32(h + 16);   /* > 0: milliseconds, < 0: units of 10 microseconds */
    s->info.ms_per_frame = pace > 0 ? pace : pace < 0 ? pace / -100.0 : 100.0;
    for (i = 0; i < TRACKS; i++) {
        rate = rd32(h + 72 + i * 4);
        if (!(rate & 0x40000000)) continue;
        s->info.audio[i].present = !(rate & 0x0c000000);    /* those bits mean Bink audio */
        s->info.audio[i].compressed = rate >> 31;
        s->info.audio[i].bits = rate & 0x20000000 ? 16 : 8;
        s->info.audio[i].channels = rate & 0x10000000 ? 2 : 1;
        s->info.audio[i].rate = rate & 0xffffff;
        s->info.audio[i].unpacked_size = rd32(h + 24 + i * 4);
    }

    bits_init(&b, h + at, h + at + trees);
    for (i = 0; i < T_COUNT; i++) if (read_word_tree(&b, &s->tree[i])) goto fail;
    s->frame_type = h + HEADER + (size_t)total * 4;
    at += trees;
    for (i = 0, p = h + HEADER; i < total; i++, p += 4) {
        s->offset[i] = at;
        rate = rd32(p) & ~3u;       /* the low two bits are flags */
        at = rate > (size_t)-1 - at ? (size_t)-1 : at + rate;
    }
    s->offset[total] = at;
    return s;
fail:
    smk_close(s);
    return NULL;
}

void smk_close(Smk *s) {
    int i;
    if (!s) return;
    for (i = 0; i < T_COUNT; i++) free(s->tree[i].node);
    for (i = 0; i < TRACKS; i++) free(s->pcm[i].buf);
    free(s->pixels); free(s->offset); free(s->data); free(s);
}

void smk_info(const Smk *s, SmkInfo *info) { *info = s->info; }

int smk_decode_frame(Smk *s, int index) {
    if (index < 0 || index >= s->info.frames + s->ring) return -1;
    if (index == s->cur) return s->status;
    if (index < s->cur) {
        s->cur = -1;
        memset(s->pixels, 0, (size_t)s->info.width * s->info.height);
        memset(s->palette, 0, sizeof s->palette);
    }
    while (s->cur < index) { s->cur++; s->status = decode(s, s->cur, s->cur == index); }
    return s->status;
}

const unsigned char *smk_pixels(const Smk *s) { return s->pixels; }

const unsigned char *smk_palette(const Smk *s, int *changed) {
    if (changed) *changed = s->pal_changed;
    return s->palette;
}

const void *smk_audio(const Smk *s, int track, unsigned *bytes) {
    unsigned n = track >= 0 && track < TRACKS ? s->pcm[track].bytes : 0;
    if (bytes) *bytes = n;
    return n ? s->pcm[track].buf : NULL;
}
