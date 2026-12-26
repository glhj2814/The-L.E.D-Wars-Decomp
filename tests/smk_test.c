/* Checks for src/smk.c.
     smk_test                         synthetic files (audio formats, SMK4 block modes, ring frame)
     smk_test fuzz ROUNDS FILE...     truncated and damaged variants of real files must not crash
     smk_test sum FILE...             checksum of everything decoded, to compare builds with each other
     smk_test compare SMACKW32.DLL FILE...   (32-bit build only) every frame against the original decoder
     smk_test vectors SMACKW32.DLL TMPFILE   (32-bit build only) synthetic audio against the original */
#include "../src/smk.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8; typedef uint32_t u32;
static int g_fail;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); g_fail++; } } while (0)

static u8 *load(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb"); u8 *p; long n;
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f);
    p = malloc(n ? n : 1);
    if (!p || fread(p, 1, n, f) != (size_t)n) { printf("cannot read %s\n", path); exit(2); }
    fclose(f); *size = n;
    return p;
}

/* ---- a tiny encoder: all trees are balanced, so codes are fixed length ---- */

typedef struct { u8 buf[1 << 17]; size_t bit; } Out;
static void put(Out *o, u32 v, int n) {
    for (; n--; v >>= 1, o->bit++) if (v & 1) o->buf[o->bit >> 3] |= 1 << (o->bit & 7);
}
static void align32(Out *o) { o->bit = (o->bit + 31) & ~(size_t)31; }
static void put32(Out *o, u32 v) { int i; for (i = 0; i < 32; i++) put(o, v >> i & 1, 1); }
static void code(Out *o, u32 v, int depth) { while (depth--) put(o, v >> depth & 1, 1); }
static void byte_nodes(Out *o, int depth, u32 v) {
    if (!depth) { put(o, 0, 1); put(o, v, 8); return; }
    put(o, 1, 1); byte_nodes(o, depth - 1, v * 2); byte_nodes(o, depth - 1, v * 2 + 1);
}
static void byte_tree(Out *o) { put(o, 1, 1); byte_nodes(o, 8, 0); put(o, 0, 1); }
static void word_nodes(Out *o, int depth, u32 i, const uint16_t *sym) {
    if (!depth) { put(o, 0, 1); code(o, sym[i] & 255, 8); code(o, sym[i] >> 8, 8); return; }
    put(o, 1, 1); word_nodes(o, depth - 1, i * 2, sym); word_nodes(o, depth - 1, i * 2 + 1, sym);
}
/* 2^depth symbols; escape codes 0xfff0..2 may be among them */
static void word_tree(Out *o, int depth, const uint16_t *sym) {
    int i;
    put(o, 1, 1); byte_tree(o); byte_tree(o);
    for (i = 0; i < 3; i++) put(o, 0xfff0 + i, 16);
    word_nodes(o, depth, 0, sym); put(o, 0, 1);
}

typedef struct { u8 *data; size_t size; } File;
/* frame: already encoded chunks; flags: bit 0 palette, 1.. audio */
static File make_file(int v4, int w, int h, int frames, int ring, u32 track0, u32 pcm, const Out *trees,
                      const Out *frame, const u8 *flags) {
    File f; int i, total = frames + ring; size_t at = 104 + total * 5, n = (trees->bit + 7) / 8;
    u32 hdr[26] = { 0 };
    f.size = at + n;
    for (i = 0; i < total; i++) f.size += frame[i].bit / 8;
    f.data = calloc(1, f.size);
    memcpy(hdr, v4 ? "SMK4" : "SMK2", 4);
    hdr[1] = w; hdr[2] = h; hdr[3] = frames; hdr[4] = 100; hdr[5] = ring; hdr[6] = pcm;
    hdr[13] = (u32)n; for (i = 14; i < 18; i++) hdr[i] = 4096;
    hdr[18] = track0;
    memcpy(f.data, hdr, 104);
    for (i = 0; i < total; i++) {
        u32 z = (u32)(frame[i].bit / 8);
        memcpy(f.data + 104 + i * 4, &z, 4); f.data[104 + total * 4 + i] = flags[i];
    }
    memcpy(f.data + at, trees->buf, n); at += n;
    for (i = 0; i < total; i++) { n = frame[i].bit / 8; memcpy(f.data + at, frame[i].buf, n); at += n; }
    return f;
}

enum { AFRAMES = 3, ASAMPLES = 1000 };
static File audio_file(int wide, int stereo, int packed, u8 pcm[AFRAMES][ASAMPLES * 4], unsigned *bytes) {
    static Out trees, fr[AFRAMES]; static const u8 flags[AFRAMES] = { 2, 2, 2 };
    int f, i, ch = stereo + 1, n = ASAMPLES * ch; u32 rnd = 12345 + wide * 2 + stereo;
    u32 track = 0x40000000u | (u32)packed << 31 | (u32)wide << 29 | (u32)stereo << 28 | 11025;
    *bytes = n << wide;
    memset(&trees, 0, sizeof trees); memset(fr, 0, sizeof fr);
    put(&trees, 0, 4); align32(&trees);
    for (f = 0; f < AFRAMES; f++) {
        Out *o = &fr[f]; int s[4000]; size_t start;
        for (i = 0; i < n; i++) {
            rnd = rnd * 1103515245 + 12345; s[i] = rnd >> 12 & (wide ? 0xffff : 0xff);
            if (wide) { pcm[f][i * 2] = (u8)s[i]; pcm[f][i * 2 + 1] = (u8)(s[i] >> 8); } else pcm[f][i] = (u8)s[i];
        }
        put32(o, 0);
        if (!packed) for (i = 0; i < (int)*bytes; i++) put(o, pcm[f][i], 8);
        else {
            put32(o, *bytes);
            put(o, 1, 1); put(o, stereo, 1); put(o, wide, 1);
            for (i = 0; i < ch << wide; i++) byte_tree(o);
            for (i = ch; i--; ) { if (wide) put(o, s[i] >> 8, 8); put(o, s[i], 8); }
            for (i = ch; i < n; i++) {
                int d = s[i] - s[i - ch]; code(o, d & 255, 8); if (wide) code(o, d >> 8 & 255, 8);
            }
        }
        align32(o);
        start = o->bit; o->bit = 0; put32(o, (u32)(start / 8)); o->bit = start;
        put32(o, 0);                    /* video: the type tree always gives a one-block mask block */
    }
    return make_file(0, 4, 4, AFRAMES, 0, track, *bytes, &trees, fr, flags);
}

static void test_audio(void) {
    static u8 pcm[AFRAMES][ASAMPLES * 4]; int k, f;
    for (k = 0; k < 8; k++) {
        int wide = k & 1, stereo = k >> 1 & 1; unsigned want, got; SmkInfo in;
        File file = audio_file(wide, stereo, k >> 2, pcm, &want);
        Smk *s = smk_open_memory(file.data, file.size);
        CHECK(s); if (!s) continue;
        smk_info(s, &in);
        CHECK(in.audio[0].present && in.audio[0].rate == 11025 && in.audio[0].bits == 8 << wide
              && in.audio[0].channels == stereo + 1 && in.audio[0].compressed == k >> 2 && !in.audio[1].present);
        for (f = 0; f < AFRAMES; f++) {
            const void *p; CHECK(!smk_decode_frame(s, f)); p = smk_audio(s, 0, &got);
            CHECK(got == want && p && !memcmp(p, pcm[f], want));
            CHECK(!smk_audio(s, 1, &got) && !got); CHECK(!smk_audio(s, 7, &got) && !smk_audio(s, -1, &got));
        }
        smk_close(s); free(file.data);
    }
}

/* 8x4 picture. SMK4 frame 0: one block of 2x2 pixels, one of doubled rows. Frame 1: plain + solid.
   Ring frame: solid + unchanged. */
static void test_video(void) {
    static Out trees, fr[3]; static const u8 flags[3] = { 1, 0, 0 };
    static const uint16_t full[4] = { 0x0201, 0x0403, 0x0605, 0x0807 };
    static const uint16_t type[4] = { 1, 7 << 8 | 3, 2, 9 << 8 | 3 };
    static const u8 want0[32] = { 1,1,2,2, 3,4,1,2, 1,1,2,2, 3,4,1,2, 3,3,4,4, 7,8,5,6, 3,3,4,4, 7,8,5,6 };
    static const u8 want1[32] = { 3,4,1,2, 7,7,7,7, 7,8,5,6, 7,7,7,7, 3,4,1,2, 7,7,7,7, 7,8,5,6, 7,7,7,7 };
    const u8 *px, *pal; int i, j, changed; SmkInfo in; File file; Smk *s;
    memset(&trees, 0, sizeof trees); memset(fr, 0, sizeof fr);
    put(&trees, 0, 2); word_tree(&trees, 2, full); word_tree(&trees, 2, type); align32(&trees);
    /* palette chunk of 4*4 bytes: two colours, copy 1 entry from 0, keep the rest */
    { static const u8 pc[16] = { 4, 63, 0, 32, 1, 2, 3, 0x40, 0, 0x80 | 127, 0x80 | 124, 0 };
      for (i = 0; i < 16; i++) put(&fr[0], pc[i], 8); }
    code(&fr[0], 0, 2); put(&fr[0], 1, 1); code(&fr[0], 0, 2); code(&fr[0], 1, 2);
    code(&fr[0], 0, 2); put(&fr[0], 2, 2); for (i = 0; i < 4; i++) code(&fr[0], i, 2);
    code(&fr[1], 0, 2); put(&fr[1], 0, 2); for (i = 0; i < 8; i++) code(&fr[1], i & 3, 2);
    code(&fr[1], 1, 2);
    code(&fr[2], 3, 2); code(&fr[2], 2, 2);
    for (i = 0; i < 3; i++) align32(&fr[i]);
    file = make_file(1, 8, 4, 2, 1, 0, 0, &trees, fr, flags);
    s = smk_open_memory(file.data, file.size);
    CHECK(s); if (!s) return;
    smk_info(s, &in);
    CHECK(in.width == 8 && in.height == 4 && in.frames == 2 && in.ms_per_frame == 100 && in.y_scale == 1);
    for (j = 0; j < 2; j++) {
        CHECK(!smk_decode_frame(s, 0));
        px = smk_pixels(s); CHECK(!memcmp(px, want0, 32));
        pal = smk_palette(s, &changed);
        CHECK(changed && pal[0] == 255 && pal[1] == 0 && pal[2] == 130 && pal[3] == 4 && pal[4] == 8 && pal[5] == 12);
        CHECK(!smk_decode_frame(s, 1)); CHECK(!memcmp(smk_pixels(s), want1, 32));
        smk_palette(s, &changed); CHECK(!changed);
        CHECK(!smk_decode_frame(s, 2));
        for (i = 0; i < 32; i++) CHECK(smk_pixels(s)[i] == (i % 8 < 4 ? 9 : 7));
        CHECK(smk_decode_frame(s, 3) && smk_decode_frame(s, -1));
    }
    smk_close(s); free(file.data);
}

/* ---- damaged input ---- */

static void try_all(const u8 *p, size_t n, int limit, long *opened, long *decoded, long *refused) {
    Smk *s = smk_open_memory(p, n); SmkInfo in; int i, t; unsigned b, sum = 0; const u8 *a;
    if (!s) return;
    ++*opened;
    smk_info(s, &in);
    for (i = 0; i < in.frames && i < limit; i++) {
        if (smk_decode_frame(s, i)) ++*refused; else ++*decoded;
        for (t = 0; t < 7; t++) if ((a = smk_audio(s, t, &b)) != NULL) sum += a[0] + a[b - 1];
        sum += smk_pixels(s)[(size_t)in.width * in.height - 1];
    }
    smk_decode_frame(s, 0);
    smk_close(s);
    if (sum == 0x12345678) printf(" ");
}

static void fuzz(int rounds, int nfiles, char **files) {
    int f, r, i; u32 x = 2463534242u; long opened = 0, decoded = 0, refused = 0;
#define RND (x ^= x << 13, x ^= x >> 17, x ^= x << 5, x)
    for (f = 0; f < nfiles; f++) {
        size_t n, z, heads; u8 *orig = load(files[f], &n), *p; u32 trees, frames;
        memcpy(&trees, orig + 52, 4); memcpy(&frames, orig + 12, 4);
        heads = 104 + (size_t)frames * 5 + trees;
        for (r = 0; r < rounds; r++) {
            z = r % 3 == 0 ? RND % (n + 1) : r % 3 == 1 && heads + 20000 < n ? heads + 20000 : n;
            if (z > heads + 60000) z = heads + 60000;           /* keep a round short */
            if (z > n) z = n;
            p = malloc(z ? z : 1); memcpy(p, orig, z);          /* exact size, for address sanitizer */
            if (r % 3 && z) for (i = 1 + RND % 8; i--; ) {
                size_t span = RND % 4 == 0 ? 104 : RND % 2 ? heads : z;
                p[RND % (span < z ? span : z)] = RND % 3 ? (u8)RND : 0xff;
            }
            if (r % 9 == 1 && z > 3) memcpy(p, "SMK4", 4);
            try_all(p, z, 12, &opened, &decoded, &refused);
            free(p);
        }
        free(orig);
    }
    printf("fuzz: %d variants, %ld opened, %ld frames decoded, %ld frames refused\n",
           rounds * nfiles, opened, decoded, refused);
}

static void sum_file(const char *path) {
    size_t n, i; u8 *file = load(path, &n), used[256] = { 0 }; Smk *s = smk_open_memory(file, n); SmkInfo in;
    u32 h[3] = { 2166136261u, 2166136261u, 2166136261u }; int f, t, bad = 0, colors = 0; unsigned b; const u8 *a;
    if (!s) { printf("%s: refused\n", path); g_fail++; return; }
    smk_info(s, &in);
    for (f = 0; f < in.frames; f++) {
        bad += smk_decode_frame(s, f) != 0;
        a = smk_pixels(s); n = (size_t)in.width * in.height;
        for (i = 0; i < n; i++) { h[0] = (h[0] ^ a[i]) * 16777619u; used[a[i]] = 1; }
        a = smk_palette(s, NULL); for (i = 0; i < 768; i++) h[1] = (h[1] ^ a[i]) * 16777619u;
        for (t = 0; t < 7; t++) for (a = smk_audio(s, t, &b), i = 0; i < b; i++) h[2] = (h[2] ^ a[i]) * 16777619u;
    }
    for (i = 0; i < 256; i++) colors += used[i];
    printf("%s: %d frames, %d refused, %d colours used, pixels %08x palette %08x audio %08x\n",
           path, in.frames, bad, colors, h[0], h[1], h[2]);
    smk_close(s); free(file);
}

/* ---- the original DLL ---- */
#if defined(_WIN32) && !defined(_WIN64)
#include <windows.h>
typedef struct { u32 Version, Width, Height, Frames, MSPerFrame, SmackerType, LargestInTrack[7], tablesize, codesize,
    absize, detailsize, typesize, TrackType[7], extra, NewPalette; u8 Palette[772]; u32 PalType, FrameNum; } Ref;
static Ref *(__stdcall *Open)(const char *, u32, u32);
static void (__stdcall *ToBuffer)(Ref *, u32, u32, u32, u32, void *, u32);
static u32 (__stdcall *DoFrame)(Ref *);
static void (__stdcall *NextFrame)(Ref *), (__stdcall *Close)(Ref *);
static u32 (__stdcall *TrackData)(Ref *, void *, u32);

/* The DLL would play the sound: give it a machine without a sound card instead. */
static UINT __stdcall no_wave_open(void *a, UINT b, void *c, DWORD d, DWORD e, DWORD f) {
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return 6;
}
static void load_ref(const char *path) {
    HMODULE m = LoadLibraryA(path); u8 *base = (u8 *)m; IMAGE_IMPORT_DESCRIPTOR *d; int patched = 0;
    if (!m) { printf("cannot load %s (error %lu)\n", path, GetLastError()); exit(2); }
    d = (void *)(base + ((IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew))
                 ->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; d++) {
        DWORD *name = (DWORD *)(base + d->OriginalFirstThunk), *slot = (DWORD *)(base + d->FirstThunk), old;
        for (; *name; name++, slot++)
            if (!(*name & 0x80000000) && !strcmp((char *)base + *name + 2, "waveOutOpen")) {
                VirtualProtect(slot, 4, PAGE_READWRITE, &old); *slot = (DWORD)no_wave_open; patched++;
            }
    }
    if (patched != 1) { printf("waveOutOpen not found\n"); exit(2); }
    *(FARPROC *)&Open = GetProcAddress(m, "_SmackOpen@12");
    *(FARPROC *)&ToBuffer = GetProcAddress(m, "_SmackToBuffer@28");
    *(FARPROC *)&DoFrame = GetProcAddress(m, "_SmackDoFrame@4");
    *(FARPROC *)&NextFrame = GetProcAddress(m, "_SmackNextFrame@4");
    *(FARPROC *)&Close = GetProcAddress(m, "_SmackClose@4");
    *(FARPROC *)&TrackData = GetProcAddress(m, "_SmackGetTrackData@12");
    if (!Open || !ToBuffer || !DoFrame || !NextFrame || !Close || !TrackData) { printf("missing export\n"); exit(2); }
}

static u8 g_ref_pcm[1 << 24];
/* The DLL does not check its input and can crash on a damaged file. */
static u32 safe_track(Ref *r, u32 track, int *crash) {
    __try { return TrackData(r, g_ref_pcm, track); } __except (EXCEPTION_EXECUTE_HANDLER) { *crash = 1; return 0; }
}
static void safe_frame(Ref *r, int *crash) {
    __try { DoFrame(r); } __except (EXCEPTION_EXECUTE_HANDLER) { *crash = 1; }
}
enum { TRACK1 = 0x2000, ALLTRACKS = 0xfe000, NOSKIP = 0x400 };

static void compare(const char *path) {
    size_t n, size; u8 *file = load(path, &n), *buf; Smk *s = smk_open_memory(file, n); SmkInfo in; Ref *r;
    int f, t, bad_px = 0, bad_pal = 0, bad_new = 0, bad_status = 0, pals = 0, chunks = 0, bad_pcm = 0, first = -1, crash = 0;
    double pcm = 0;
    if (!s) { printf("%s: my decoder refused it\n", path); g_fail++; return; }
    smk_info(s, &in);
    r = Open(path, ALLTRACKS | NOSKIP, (u32)-1);
    if (!r) { printf("%s: the DLL refused it\n", path); g_fail++; return; }
    CHECK(r->Width == (u32)in.width && r->Height == (u32)in.height && r->Frames == (u32)in.frames);
    size = (size_t)in.width * in.height; buf = calloc(1, size);
    ToBuffer(r, 0, 0, in.width, in.height, buf, 0);
    for (f = 0; f < in.frames; f++) {
        int changed, bad = 0; unsigned mine, ref; const u8 *a;
        if (smk_decode_frame(s, f)) {      /* the DLL could crash here: step over this frame in both */
            printf("   frame %d: refused by my decoder, not compared\n", f);
            bad_status++;
            if (f + 1 < in.frames) NextFrame(r);
            continue;
        }
        CHECK(r->FrameNum == (u32)f);
        for (t = 0; t < 7; t++) if (in.audio[t].present) {
            ref = safe_track(r, TRACK1 << t, &crash); a = smk_audio(s, t, &mine);
            if (ref == 0xffffffff) ref = 0;
            chunks += ref != 0; pcm += ref;
            if (ref != mine || (mine && memcmp(a, g_ref_pcm, mine))) { bad_pcm++; bad = 1; }
        }
        safe_frame(r, &crash);
        if (crash) { printf("   frame %d: the DLL crashed, stopping here\n", f); break; }
        a = smk_palette(s, &changed); pals += changed;
        if (memcmp(buf, smk_pixels(s), size)) { bad_px++; bad = 1; }
        if (memcmp(r->Palette, a, 768)) { bad_pal++; bad = 1; }
        if (!changed != !r->NewPalette) bad_new++;
        if (bad && first < 0) first = f;
        if (f + 1 < in.frames) NextFrame(r);
    }
    printf("%s: %dx%d %.2f ms, %d of %d frames compared: %d pixel, %d palette, %d new-palette-flag mismatches, %d refused "
           "(%d palettes); audio %d chunks, %.0f bytes, %d mismatches; first bad frame %d\n",
           strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path, in.width, in.height, in.ms_per_frame, f - bad_status, in.frames,
           bad_px, bad_pal, bad_new, bad_status, pals, chunks, pcm, bad_pcm, first);
    for (t = 0; t < 7; t++) if (in.audio[t].present)
        printf("   track %d: %d Hz, %d bit, %d channel(s), compressed %d, largest chunk %u\n", t, in.audio[t].rate,
               in.audio[t].bits, in.audio[t].channels, in.audio[t].compressed, in.audio[t].unpacked_size);
    g_fail += bad_px + bad_pal + bad_new + bad_status + bad_pcm + crash;
    if (!crash) Close(r); smk_close(s); free(buf); free(file);
}

static void vectors(const char *tmp) {
    static u8 pcm[AFRAMES][ASAMPLES * 4]; int k;
    for (k = 0; k < 8; k++) {
        unsigned want; File file = audio_file(k & 1, k >> 1 & 1, k >> 2, pcm, &want); FILE *o = fopen(tmp, "wb");
        if (!o) { printf("cannot write %s\n", tmp); exit(2); }
        fwrite(file.data, 1, file.size, o); fclose(o); free(file.data);
        printf("%d bit, %d channel(s), compressed %d: ", 8 << (k & 1), (k >> 1 & 1) + 1, k >> 2);
        compare(tmp);
    }
    remove(tmp);
}
#endif

int main(int argc, char **argv) {
    int i;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 1) { test_audio(); test_video(); }
    else if (argc > 3 && !strcmp(argv[1], "fuzz")) fuzz(atoi(argv[2]), argc - 3, argv + 3);
    else if (argc > 2 && !strcmp(argv[1], "sum")) for (i = 2; i < argc; i++) sum_file(argv[i]);
#if defined(_WIN32) && !defined(_WIN64)
    else if (argc > 3 && !strcmp(argv[1], "compare")) {
        load_ref(argv[2]); for (i = 3; i < argc; i++) compare(argv[i]);
    } else if (argc == 4 && !strcmp(argv[1], "vectors")) { load_ref(argv[2]); vectors(argv[3]); }
#endif
    else { printf("bad arguments\n"); return 2; }
    printf(g_fail ? "%d FAILURES\n" : "ok\n", g_fail);
    return g_fail != 0;
}
