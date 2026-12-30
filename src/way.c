/* The way finding on large maps. The game keeps the cells it has still to look at in a sorted list and walks along it for every new cell: nothing on the maps of 1997, a tenth of a second a tick with the
   thousands of cells of a large one. Here the first cell of every cost is remembered, so the place in the list is found at once. It is the same place, so the units take the same ways and games over the
   network stay equal. The recompiler puts the calls into find_path 0x401194 (WAY in tools/recomp/recomp.py). side: 0 the search from the unit, 1 the one from its goal. */
#include "settings.h"
#include <intrin.h>
enum { COSTS = 0x20000 };                             /* two numbers of 16 bits added */
static u32 g_first[2][COSTS], g_last[2]; static u64 g_used[2][COSTS / 64], g_words[2][COSTS / 4096];     /* the first cell of a cost, the last of the list, and which costs there are */
static u32 cost(u32 cell) { return M16(cell + 4) + M16(cell + 8); }
static void have(int s, u32 t, u32 cell) { g_first[s][t] = cell; g_used[s][t >> 6] |= 1ull << (t & 63); g_words[s][t >> 12] |= 1ull << (t >> 6 & 63); }
static void drop(int s, u32 t) { if (!(g_used[s][t >> 6] &= ~(1ull << (t & 63)))) g_words[s][t >> 12] &= ~(1ull << (t >> 6 & 63)); }
static u32 first(int s, u32 t) { return g_used[s][t >> 6] >> (t & 63) & 1 ? g_first[s][t] : 0; }
static u32 from(int s, u32 t) {                       /* the first cell that costs t or more */
    unsigned long b; u32 w = t >> 6, k; u64 v = g_used[s][w] & ~0ull << (t & 63); if (v) { _BitScanForward64(&b, v); return g_first[s][w << 6 | b]; }
    if (++w >= COSTS / 64) return 0; k = w >> 6; v = g_words[s][k] & ~0ull << (w & 63); while (!v) { if (++k >= COSTS / 4096) return 0; v = g_words[s][k]; }
    _BitScanForward64(&b, v); w = k << 6 | b; _BitScanForward64(&b, g_used[s][w]); return g_first[s][w << 6 | b];
}
/* the list is empty, by the end of the search or by the mistake of the original that forgets it when its first cell gets cheaper */
void way_none(int s) { int k; unsigned long b; for (k = 0; k < COSTS / 4096; k++) while (g_words[s][k]) { _BitScanForward64(&b, g_words[s][k]); g_used[s][k << 6 | b] = 0; g_words[s][k] &= g_words[s][k] - 1; } g_last[s] = 0; }
/* The original aims at the goal in a straight line. On a map of a thousand cells a search so fills the whole coast before it finds the way round a bay, a hundred thousand cells for every unit of an army.
   In the War of Attrition the search from the unit follows the land instead: the map in squares of four cells, and for each goal how far every square is from it, worked out once and shared by all who go there.
   Only the order in which cells are looked at changes; which cells are free is still decided by the search itself. */
enum { SQ = 4, NODES = 1 << 17, FIELDS = 48, FAR_ = 0x7fffffff };
static struct { u32 used, goal; int kind; int *far_; } g_field[FIELDS]; static u8 g_open[2][NODES], g_dirs[2][NODES]; static int g_nodes[2], g_sw, g_sh; static u32 g_uses, g_fields, g_total, g_goal; int large_map(void);
static int passes(int x, int y, int w, int h, int bit) { return x >= 0 && y >= 0 && x < w && y < h && !(M8(M32(0x4585e8) + (y * w + x) * 0x1a) & bit); }
static int round_(int k, int at, int d) {             /* the square in one of eight directions, -1 when one cannot pass; across a corner both ways round it must be free */
    static const u8 a[8] = {1, 2, 4, 8, 1, 2, 4, 8}, b[8] = {0, 0, 0, 0, 2, 4, 8, 1}; int step[4], i, p, q, m; const u8 *o = g_open[k]; step[0] = 1; step[1] = g_sw; step[2] = -1; step[3] = -g_sw; i = d & 3; if (!(o[at] & a[d])) return -1; p = at + step[i]; if (d < 4) return p;
    m = (i + 1) & 3; if (!(o[at] & b[d]) || !(o[p] & b[d])) return -1; q = at + step[m]; return o[q] & a[d] ? p + step[m] : -1;
}
static int g_to[8];                                    /* from a square to those around it */
static int beside(int k, int at, int d) { return g_dirs[k][at] >> d & 1 ? at + g_to[d] : -1; }
static void squares(int k) {                          /* between which squares one can pass: bit 0 to the right, 1 down, 2 left, 3 up */
    int w = M32(0x4585d4), h = M32(0x4585d8), bit = 1 << k, x, y, i, n; g_sw = (w + SQ - 1) / SQ; g_sh = (h + SQ - 1) / SQ; n = g_sw * g_sh; g_nodes[k] = n > NODES ? -1 : n; if (n > NODES) return; memset(g_open[k], 0, n);
    for (y = 0; y < g_sh; y++) for (x = 0; x < g_sw; x++) { int at = y * g_sw + x, r = 0, d = 0; for (i = 0; i < SQ; i++) { r |= passes(x * SQ + SQ - 1, y * SQ + i, w, h, bit) && passes(x * SQ + SQ, y * SQ + i, w, h, bit); d |= passes(x * SQ + i, y * SQ + SQ - 1, w, h, bit) && passes(x * SQ + i, y * SQ + SQ, w, h, bit); }
        if (r) { g_open[k][at] |= 1; g_open[k][at + 1] |= 4; } if (d) { g_open[k][at] |= 2; g_open[k][at + g_sw] |= 8; } }
    for (i = 0; i < 4; i++) { static const s8 dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1}; int m = (i + 1) & 3; g_to[i] = dy[i] * g_sw + dx[i]; g_to[i + 4] = (dy[i] + dy[m]) * g_sw + dx[i] + dx[m]; }
    for (y = 0; y < n; y++) for (g_dirs[k][y] = 0, i = 0; i < 8; i++) if (round_(k, y, i) >= 0) g_dirs[k][y] |= 1 << i;
}
static int *field(int k, u32 goal) {                  /* how far every square is from that of the goal */
    static struct { int at, next; } e[NODES * 8]; int head[32], i, d, n = 0, left = 0, now, best = 0, *f; for (i = 0; i < FIELDS; i++) { if (g_field[i].used && g_field[i].goal == goal && g_field[i].kind == k) { g_field[i].used = ++g_uses; return g_field[i].far_; } if (g_field[i].used < g_field[best].used) best = i; }
    if (!g_field[best].far_ && !(g_field[best].far_ = malloc(NODES * sizeof(int)))) return 0; g_field[best].used = ++g_uses; g_field[best].goal = goal; g_field[best].kind = k; f = g_field[best].far_; g_fields++;
    for (i = 0; i < g_nodes[k]; i++) f[i] = FAR_; for (i = 0; i < 32; i++) head[i] = -1; f[goal] = 0; e[n].at = goal; e[n].next = -1; head[0] = n++; left = 1;
    for (now = 0; left; now++) while ((i = head[now & 31]) >= 0) { int at = e[i].at, dirs = g_dirs[k][at]; head[now & 31] = e[i].next; left--; if (f[at] != now) continue;
        for (d = 0; d < 8; d++) { int t, to; if (!(dirs >> d & 1)) continue; to = at + g_to[d]; t = now + (d < 4 ? 5 * SQ : 15 * SQ / 2); if (f[to] <= t || n >= NODES * 8) continue; f[to] = t; e[n].at = to; e[n].next = head[t & 31]; head[t & 31] = n++; left++; } }
    return f;
}
static int line(int x, int y, int at) { int dx = abs(x * 2 + 1 - (at % g_sw * 2 + 1) * SQ), dy = abs(y * 2 + 1 - (at / g_sw * 2 + 1) * SQ); return dx > dy ? (dx * 10 + dy * 5) / 4 : (dy * 10 + dx * 5) / 4; }     /* 5 for a cell, as the original counts */
u32 way_aim(int s, u32 cell, u32 straight, u32 mask) {      /* how far a new cell seems to be from the goal; straight: what the original says */
    int k = mask & 1 ? 0 : mask & 2 ? 1 : -1, w = M32(0x4585d4), c, g, x, y, gx, gy, at, d, far_, *f; static int *last; static u32 last_goal, last_uses; static int last_kind; if (s || k < 0 || !g_goal || !large_map()) return straight;
    c = (cell - M32(0x4585e8)) / 0x1a; g = (g_goal - M32(0x4585e8)) / 0x1a; x = c % w; y = c / w; gx = g % w; gy = g / w; if (abs(x - gx) <= 2 * SQ && abs(y - gy) <= 2 * SQ) return straight;
    if (!g_nodes[k]) squares(k); if (g_nodes[k] < 0) return straight; g = gy / SQ * g_sw + gx / SQ; if (!last || last_goal != g || last_kind != k || last_uses != g_uses) { last = field(k, g); last_goal = g; last_kind = k; last_uses = g_uses; } if (!(f = last)) return straight;
    at = y / SQ * g_sw + x / SQ; if (f[at] == FAR_) return straight; far_ = f[at] + line(x, y, at);
    for (d = 0; d < 8; d++) { int to = beside(k, at, d), t; if (to >= 0 && f[to] != FAR_ && (t = f[to] + line(x, y, to)) < far_) far_ = t; } return min(far_, 60000);
}
/* A search that finds no way looks at every cell it can reach, and in a large war units ask for the same walled-off places again and again. The cells such a search has reached are kept for five seconds:
   between a cell of that room and one outside of it there is no way, so the next search need not begin. LEDWARS_WAYCHECK=2 searches all the same and counts the wrong refusals. */
enum { ROOMS = 8, ROOM_CELLS = 1 << 21, ROOM_TICKS = 100, ROOM_STEPS = 400 };
static struct { u32 tick, map, mask, w; u64 in[ROOM_CELLS / 64]; } g_room[ROOMS];     /* a map has up to 1000 x 1000 cells and more */
 static u32 g_taken[2][ROOM_CELLS], g_count[2], g_steps, g_lost, g_said, g_asked, g_spared, g_wrong; static int g_next, g_look = -1;
u32 g_way_ask[4];                  /* what find_path was asked: for which unit, to x, y, and what is in the way */
void way_new_map(void) { int i; for (i = 0; i < ROOMS; i++) g_room[i].w = 0; g_said = g_steps = g_goal = 0; g_nodes[0] = g_nodes[1] = 0; g_uses++; for (i = 0; i < FIELDS; i++) g_field[i].used = 0; }
static int in_room(int r, int x, int y) { u32 c = y * g_room[r].w + x; return g_room[r].in[c >> 6] >> (c & 63) & 1; }
void way_fail(int s, u32 mask) {                        /* side s has no cell left: what it has closed is a room */
    u32 a = M32(0x4585e8), w = M32(0x4585d4), n = w * M32(0x4585d8), i; int r = g_next; g_lost = 1; if (g_steps < ROOM_STEPS || n > ROOM_CELLS || g_count[s] == ROOM_CELLS) return;
    g_next = (r + 1) % ROOMS; memset(g_room[r].in, 0, n / 8 + 8); for (i = 0; i < g_count[s]; i++) { u32 k = (g_taken[s][i] - a) / 0x1a; if (k < n) g_room[r].in[k >> 6] |= 1ull << (k & 63); }
    g_room[r].tick = M32(0x4585cc); g_room[r].mask = mask & 0xff; g_room[r].w = w; g_room[r].map = a;
}
static int apart(int r, int ux, int uy, int x, int y, u32 mask) {     /* every free cell beside the unit on one side of the wall, the goal on the other */
    u32 a = M32(0x4585e8), w = M32(0x4585d4), h = M32(0x4585d8); int i, j, goal = in_room(r, x, y), any = 0; if (M8(a + (y * w + x) * 0x1a) & mask) return 0;
    for (j = -1; j < 2; j++) for (i = -1; i < 2; i++) { int cx = ux + i, cy = uy + j; if (!goal && (u32)(x + i) < w && (u32)(y + j) < h && in_room(r, x + i, y + j)) return 0;
        if ((!i && !j) || (u32)cx >= w || (u32)cy >= h || M8(a + (cy * w + cx) * 0x1a) & mask) continue; any = 1; if (in_room(r, cx, cy) == goal) return 0; }
    return any;
}
/* Asked before a new search: is it known that there is no way? Only for the armies of the computer in the War of Attrition: the units of a player always search, and the missions of 1997 play as they did.
   The time is counted in steps of the rules, so every player of a network game and every replay gets the same answer; a loaded game begins with nothing known. */
int way_known(u32 unit, int x, int y, u32 mask) { int ux = (s16)M16(unit + 0x222) / 32, uy = (s16)M16(unit + 0x224) / 32;
    u32 t = M32(0x4585cc), w = M32(0x4585d4), h = M32(0x4585d8); int i; if (M32(0x45890c) != ~0u || !large_map() || M32(0x477288 + M16(unit + 0x212) * 0x8e) != 1) return 0;     /* a search of several ticks goes on */
    if (g_look < 0) { char *e = getenv("LEDWARS_WAYCHECK"); g_look = e ? atoi(e) : 0; } if (g_said && !g_lost) g_wrong++; g_said = g_lost = 0;
    if (g_look && !(++g_asked % 500)) LOG("way: tick %u, %u searches asked for, %u refused at once, %u of them wrongly, %u steps in all, %u goals mapped", t, g_asked, g_spared, g_wrong, g_total, g_fields);
    if ((u32)ux >= w || (u32)uy >= h || (u32)x >= w || (u32)y >= h) return 0;
    for (i = 0; i < ROOMS; i++) if (g_room[i].w == w && g_room[i].map == M32(0x4585e8) && t - g_room[i].tick < ROOM_TICKS && !(g_room[i].mask & ~mask) && apart(i, ux, uy, x, y, mask & 0xff)) { g_spared++; if (g_look == 2) { g_said = 1; return 0; } return 1; }
    return 0;
}
/* The first cell of the list leaves it because a cheaper way to it was found. The original forgets all the others with it and may give up a goal that can be reached; so it stays in the missions of 1997.
   In the War of Attrition the list goes on with the next cell: units find their way over a large map, and a search that fails is the proof that there is none. */
u32 way_head(int s, u32 cell) { u32 n = large_map() ? M32(cell + 0x16) : 0; if (!n) way_none(s); return n; }
void way_first(int s, u32 cell) { if (!s && !M16(cell + 4)) g_steps = g_count[0] = g_count[1] = 0; if (s && !M16(cell + 4)) g_goal = cell; way_none(s); have(s, cost(cell), cell); g_last[s] = cell; }
void way_leave(int s, u32 cell) {                     /* still in the list and with its old cost; cells of a forgotten list are not known here */
    u32 t = cost(cell), n = M32(cell + 0x16); if (first(s, t) == cell) { if (n && cost(n) == t) g_first[s][t] = n; else drop(s, t); } if (g_last[s] == cell) g_last[s] = M32(cell + 0x12);
}
void way_take(int s, u32 cell) { g_steps++; g_total++; if (g_count[s] < ROOM_CELLS) g_taken[s][g_count[s]++] = cell;                      /* the search takes the first cell. Is the list another one than before, it is read anew */
    if (from(s, 0) != cell) { u32 p, t = ~0u; way_none(s); for (p = cell; p; p = M32(p + 0x16)) { if (cost(p) != t) have(s, t = cost(p), p); g_last[s] = p; } } way_leave(s, cell);
}
static u32 walk(u32 list, u32 t) { u32 after = 0; for (; list && cost(list) < t; list = M32(list + 0x16)) after = list; return after; }
u32 way_place(int s, u32 cell) {                      /* the cell after which a new one belongs, 0 for the front */
    static int check = -1; static u32 n, bad; u32 t = cost(cell), next = from(s, t), after = next ? M32(next + 0x12) : g_last[s];
    if (check < 0) check = getenv("LEDWARS_WAYCHECK") != 0; if (check) { bad += after != walk(M32(0x45a018), t); if (!(++n % 500000)) LOG("way: %u places compared with the old search, %u differ", n, bad); }     /* test aid */
    have(s, t, cell); if (!next) g_last[s] = cell; return after;
}
