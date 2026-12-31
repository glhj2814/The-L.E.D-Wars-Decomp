/* Network play over Winsock. The game was written for DirectPlay 2: it lists "service providers" and sessions, creates or joins one, and
   exchanges small messages. Here the host's copy listens on one TCP port and passes messages on between the others (a star), so everybody
   sees them in one order; a UDP answer on the same port lets games on the local network be found. Sockets belong to one thread.
   The original trusted its peers. Nothing from the network reaches the game before its size, sender and every index in it were checked. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include "settings.h"
#include "net.h"
#include "tutorial.h"
#include "join.h"
#include <objbase.h>
#pragma comment(lib, "ws2_32")
#pragma comment(lib, "ole32")
#define H(n) static u32 n(Cpu *c, u32 *a)

#define PORT 47621
#define PROTO 2                                      /* raise when the messages or the simulation change */
#define MAGIC 0x4e44454cu                            /* "LEDN" */
#define E_NOMSG 0x887700beu
#define E_FAIL_ 0x80004005u
#define ALIVE 15000                                  /* ms of silence before a player counts as gone */
#define MAXMSG 2048
#define HDR 12                                       /* u16 length, u16 kind, u32 from, u32 to */
enum { K_HELLO = 1, K_WELCOME, K_REFUSE, K_DATA, K_LEFT, K_PING, K_MAP };
enum { ST_FREE, ST_HELLO, ST_IN };

/* the game's own variables */
#define TICK M32(0x4585cc)
#define PLAYERS M32(0x4585ac)
#define ME M32(0x4585b4)
#define HOSTING M32(0x4585b0)
#define INGAME M32(0x4587d4)
#define NORDERS M32(0x4585c0)
#define NPENDING M32(0x4585c4)
#define ORDERS 0x476048u
#define PENDING 0x475648u
#define HISTORY 0x477718u
#define REC(i, f) (0x477288u + 0x8e * (i) + (f))     /* player record: 0 controller, 0x54 network id, 0x58 name */
#define READY_SEEN(i) M32(0x4883d0 + 4 * (i))        /* this tick: ready message seen, messages counted, messages announced */
#define GOT(i) M32(0x477268 + 4 * (i))
#define WANT(i) M32(0x4776f8 + 4 * (i))

typedef struct { SOCKET s; int state, dead; u32 id; u8 in[MAXMSG * 4]; int nin; u8 *out; int nout, room; double seen, pinged, kick; } Peer;
typedef struct Msg { struct Msg *next; u32 from; int n; u8 d[1]; } Msg;
static CRITICAL_SECTION g_cs; static int g_up;
static Peer g_peer[7]; static Msg *g_q; static int g_nq;
static SOCKET g_listen = INVALID_SOCKET, g_udp = INVALID_SOCKET;
static HANDLE g_thread; static volatile int g_run;
static int g_open, g_host, g_away, g_lost, g_started, g_told, g_warned;     /* g_away: our player left, but the others still play through us */
static u32 g_me, g_nextid, g_mapsum; static u8 g_guid[16]; static char g_hostname[12]; static u32 g_datasum;
static int g_cap; static u32 g_slotid[8]; static int g_gone[8];
static struct { u8 guid[16]; struct sockaddr_in at; } g_found[32]; static int g_nfound;
static int g_byaddr, g_bycode; static struct sockaddr_in g_addr;
#define LOCK EnterCriticalSection(&g_cs)
#define UNLOCK LeaveCriticalSection(&g_cs)
static u16 rd16(const u8 *p) { u16 v; memcpy(&v, p, 2); return v; }
static u32 rd32(const u8 *p) { u32 v; memcpy(&v, p, 4); return v; }
static void wr16(u8 *p, u32 v) { memcpy(p, &v, 2); }
static void wr32(u8 *p, u32 v) { memcpy(p, &v, 4); }

static int start_up(void) { WSADATA w; if (g_up) return 1; if (WSAStartup(MAKEWORD(2, 2), &w)) { LOG("net: no Winsock"); return 0; } InitializeCriticalSection(&g_cs); return g_up = 1; }
static int port(void) { const char *e = getenv("LEDWARS_NETPORT"); int p = e ? atoi(e) : 0; return p > 0 && p < 65536 ? p : PORT; }
static u32 bind_ip(void) { const char *e = getenv("LEDWARS_NETBIND"); struct in_addr i; if (!e && g_test) e = "127.0.0.1"; return e && InetPtonA(AF_INET, e, &i) == 1 ? i.s_addr : INADDR_ANY; }     /* scripted runs stay on this PC */
static struct sockaddr_in addr(u32 ip, int p) { struct sockaddr_in s = {0}; s.sin_family = AF_INET; s.sin_addr.s_addr = ip; s.sin_port = htons((u_short)p); return s; }
static u32 sum_file(u32 h, const char *rel) {         /* FNV-1a over a game file, mods included */
    char b[MAX_PATH]; u8 k[4096]; size_t n, i; FILE *f; _snprintf(b, sizeof b - 1, "%s\\%s", game_dir(), rel); b[sizeof b - 1] = 0;
    f = file_open(b); if (!f) return h * 16777619u ^ 0x55; while ((n = fread(k, 1, sizeof k, f)) > 0) for (i = 0; i < n; i++) h = (h ^ k[i]) * 16777619u; fclose(f); return h;
}
static u32 sum_data(void) { static const char *const f[] = {"static\\unit.000", "static\\building.000", "static\\col.000", "static\\groups.000", "static\\animt.000"}; u32 h = 2166136261u; int i; for (i = 0; i < 5; i++) h = sum_file(h, f[i]); return h; }
/* 0: no such map */
static u32 sum_map(const char *name) { char b[80], *d; u32 h; if (!*name) return 0; if (!strncmp(name, "WOA-", 4) && !large_net(name)) return 0; _snprintf(b, sizeof b - 1, "multi\\%.40s", name); b[sizeof b - 1] = 0; h = sum_file(2166136261u, b); if (h == (2166136261u * 16777619u ^ 0x55)) return 0; d = strrchr(b, '.'); if (d) strcpy(d, ".dat"); return sum_file(h, b); }

/* ---- queue of messages for our own player (locked) ---- */
static int enqueue(u32 from, const u8 *d, int n) {
    Msg *m, **p; if (g_away) return 1; if (g_nq > 20000 || !(m = malloc(sizeof *m + n))) return 0; m->next = NULL; m->from = from; m->n = n; memcpy(m->d, d, n);
    for (p = &g_q; *p; p = &(*p)->next); *p = m; g_nq++; return 1;
}
static void drop(Msg **p) { Msg *m = *p; *p = m->next; free(m); g_nq--; }
static void enqueue_left(u32 id) { u8 b[0x1c] = {0}; wr32(b, 5); wr32(b + 4, 1); wr32(b + 8, id); enqueue(0, b, sizeof b); }     /* DirectPlay's "player destroyed" */

/* ---- sending (locked) ---- */
static void flush(Peer *p) {
    int n; while (p->nout && !p->dead) { n = send(p->s, (char *)p->out, p->nout, 0); if (n <= 0) { if (WSAGetLastError() != WSAEWOULDBLOCK) p->dead = 1; return; } memmove(p->out, p->out + n, p->nout - n); p->nout -= n; }
}
static void put(Peer *p, int kind, u32 from, u32 to, const void *d, int n) {
    u8 *q; if (p->dead) return;
    if (p->nout + HDR + n > p->room) { int r = (p->nout + HDR + n) * 2; if (r > 1 << 21 || !(q = realloc(p->out, r))) { LOG("net: player %u does not take our data", p->id); p->dead = 1; return; } p->out = q; p->room = r; }
    q = p->out + p->nout; wr16(q, n); wr16(q + 2, kind); wr32(q + 4, from); wr32(q + 8, to); if (n) memcpy(q + HDR, d, n); p->nout += HDR + n; flush(p);
}
static void put_others(int kind, u32 from, const void *d, int n) { int i; for (i = 0; i < 7; i++) if (g_peer[i].state == ST_IN && g_peer[i].id != from) put(&g_peer[i], kind, from, 0, d, n); }
static Peer *by_id(u32 id) { int i; for (i = 0; i < 7; i++) if (g_peer[i].state == ST_IN && g_peer[i].id == id) return &g_peer[i]; return NULL; }

/* ---- checks that need no knowledge of the map. 1: the message has the right size and its texts and numbers are in range ---- */
static int great(void) { return M32(0x4585d4) * M32(0x4585d8) > 65536; }     /* there an order carries the upper bits of its values above its kind, cells.c */
static int is_order(u32 t) { u32 k = t & 0xffff; return k >= 0xc8 && k <= 0xe4 && k != 0xd0 && t >> 28 == 0 && (t < 0x10000 || great()); }     /* 0xde: nothing to the original; with a page number in it a button of War of Attrition, people.c */
static void clean(u8 *s, int n) { int i; s[n - 1] = 0; for (i = 0; s[i]; i++) if (s[i] < 32 || s[i] == 127) s[i] = '?'; }
static int map_name_ok(const u8 *s, int n) { int i; if (!s[0]) return 1; for (i = 0; i < n && s[i]; i++) if (s[i] < 32 || strchr("\\/:*?\"<>|%", s[i])) return 0; return i < n && i > 4 && s[0] != '.' && !_stricmp((const char *)s + i - 4, ".map"); }
static int well_formed(u8 *m, int n, u32 from) {
    u32 t; int i, host = from == 1; if (n < 4) return 0; t = rd32(m);
    if (is_order(t)) return n == 0x14 && rd16(m + 12) < 8 && rd32(m + 16) < 128;
    switch (t) {
    case 0x64: if (n != 0x14 || host) return 0; clean(m + 4, 12); wr32(m + 0x10, from); return 1;
    case 0x65: if (n != 0x1c || !host || rd32(m + 0x14) > 7 || rd32(m + 0x18) < 1 || rd32(m + 0x18) > 8) return 0; clean(m + 4, 12); return 1;
    case 0x66: if (n != 0x98 || !host || rd16(m + 0x94) > 7 || rd16(m + 0x96) < 1 || rd16(m + 0x96) > 8) return 0; for (i = 0; i < 8; i++) { clean(m + 0x24 + 12 * i, 12); if (rd16(m + 0x84 + 2 * i) > 3) return 0; } return 1;
    case 0x67: return n == 4 && host;
    case 0x68: return n == 8 && host && rd16(m + 4) < 8 && rd16(m + 6) < 4;
    case 0x69: return n == 0x24 && host && map_name_ok(m + 4, 30);
    case 0x6a: return n == 8 && host;
    case 0x6e: return n == 0x10 && rd16(m + 8) >= 1 && rd16(m + 8) <= 129 && rd16(m + 10) < 8;       /* tick, messages sent for it, player, checksum */
    case 0x6f: return n == 4 && host;
    case 0x70: return n == 4 && !host;
    }
    return 0;
}

/* ---- checks against the map. Every copy does this for the same order in the same tick, when all of them hold the same map, so an order
        that fails becomes the same harmless one (0xde, no meaning) everywhere, on the PC that gave it too ---- */
static int order_fits(const u8 *m) {
    u32 u = rd32(m), t = u & 0xffff, a1 = rd16(m + 8) | (u >> 16 & 15) << 16, a2 = rd16(m + 10) | (u >> 20 & 15) << 16, a3 = rd16(m + 14) | (u >> 24 & 15) << 16, units = M32(0x4585fc), blds = M32(0x4586bc), types = M32(0x4586b4), w = M32(0x4585d4), h = M32(0x4585d8), cells = w * h; int one = a2 == 0xffff;
    if (!cells) return 0;
    switch (t) {
    case 0xc8: return a3 < cells && (!one || a1 < units);
    case 0xc9: case 0xd1: case 0xe0: return a3 < units && (!one || a1 < units);
    case 0xca: { u32 s; if (a1 >= units || a2 >= cells || a3 >= types) return 0; s = M16(M32(0x4586b0) + a3 * 0x114 + 0x20); return a2 % w + s <= w && a2 / w + s <= h; }
    case 0xcb: return a1 < blds && a3 < M16(M32(0x4586b8) + a1 * 0x114 + 0x7a);
    case 0xcc: case 0xcd: return a1 < units && a2 < cells;
    case 0xce: case 0xcf: return a1 < units && (a3 < blds || a3 == 0xffff);
    case 0xd2: case 0xdd: return a1 < units;
    case 0xd3: return a3 < blds && (!one || a1 < units);
    case 0xd4: return a1 < cells && a2 < cells;
    case 0xd6: case 0xd8: return a1 < units && a3 < blds;
    case 0xd7: return !a2 || a1 < 256;
    case 0xd9: return a1 >= 10 && a1 <= 100;
    case 0xda: case 0xdb: case 0xdc: return a1 < blds;
    case 0xdf: case 0xe1: case 0xe2: return a1 < 8;                 /* F9 and F10 reached into the next player's groups */
    case 0xe3: return !one || a1 < units;
    }
    return 1;
}
/* The original takes only the kinds it knows, so an order from another PC gets its upper bits back when all of the step are there */
static struct { u32 tick, high; u8 player, index; } g_high[128]; static int g_highs;
static void keep_high(u8 *m) { u32 t = rd32(m); if (g_highs && g_high[0].tick != rd32(m + 4)) g_highs = 0; if (t < 0x10000) return; if (g_highs < 128) { g_high[g_highs].tick = rd32(m + 4); g_high[g_highs].high = t & 0xffff0000; g_high[g_highs].player = (u8)rd16(m + 12); g_high[g_highs++].index = (u8)rd32(m + 16); } wr32(m, t & 0xffff); }
void net_orders_whole(void) { u32 i; int k; for (k = 0; k < g_highs; k++) if (g_high[k].tick == M32(0x4585cc)) for (i = 0; i < NORDERS && i < 128; i++) { u32 o = ORDERS + 20 * i; if (M16(o + 12) == g_high[k].player && M32(o + 16) == g_high[k].index && M32(o) < 0x10000) M32(o) |= g_high[k].high; } g_highs = 0; }
static void fit_order(u8 *m, const char *who) { if (!order_fits(m)) { LOG("net: %s order %x (%d %d %d) does not fit the map, ignored", who, rd32(m), rd16(m + 8), rd16(m + 10), rd16(m + 14)); wr32(m, 0xde); wr16(m + 8, 0); } }

/* ---- the socket thread ---- */
static void refuse(Peer *p, const char *why) { LOG("net: refused a player: %s", why); put(p, K_REFUSE, 1, 0, why, (int)strlen(why)); p->dead = 1; }
static int handle(Peer *p, int kind, u32 from, u32 to, u8 *d, int n) {     /* 0: this peer breaks the rules */
    if (kind == K_PING) return n == 0;
    if (g_host) {
        if (p->state == ST_HELLO) {
            int i, k = 0; u8 w[4]; if (kind != K_HELLO || n != 12 || rd32(d) != MAGIC) return 0;
            for (i = 0; i < 7; i++) k += g_peer[i].state == ST_IN;
            if (rd32(d + 4) != PROTO) { refuse(p, "The other PC has a different version of this program."); return 1; }
            if (rd32(d + 8) != g_datasum) { refuse(p, "The game data differs. Both PCs need the same mods."); return 1; }
            if (g_started) { refuse(p, "That game has already begun."); return 1; } if (k >= 7) { refuse(p, "That game is full."); return 1; }
            p->state = ST_IN; p->id = g_nextid++; wr32(w, p->id); put(p, K_WELCOME, 1, p->id, w, 4); LOG("net: player %u connected", p->id); return 1;
        }
        if (kind != K_DATA || !well_formed(d, n, p->id)) return 0; from = p->id;                     /* nobody can speak for somebody else */
        if (rd32(d) == 0x64) { if (!g_started) enqueue(from, d, n); return 1; }
        if (!g_started) return 0;
        if (to > 1) { Peer *q = by_id(to); if (q) put(q, K_DATA, from, to, d, n); return 1; }
        if (!to) put_others(K_DATA, from, d, n); return enqueue(from, d, n);
    }
    if (kind == K_LEFT) { if (n || !from) return 0; enqueue_left(from); return 1; }
    if (kind == K_MAP) { if (n != 4) return 0; g_mapsum = rd32(d); return 1; }
    if (kind != K_DATA || !from || from == g_me || !well_formed(d, n, from)) return 0;
    if (rd32(d) == 0x69 && !d[4]) return 1;           /* no map chosen yet. The original then builds a file name from whatever is on its stack */
    if (rd32(d) == 0x6a) g_started = 1; if (!g_started && rd32(d) >= 0x6e) return 0; return enqueue(from, d, n);
}
static void remove_peer(Peer *p) {
    if (p->state == ST_IN) { LOG("net: %s", g_host ? "player disconnected" : "connection to the host closed"); if (!g_host) g_lost = 1; else if (g_away) put_others(K_LEFT, p->id, NULL, 0); else enqueue_left(p->id); }
    closesocket(p->s); free(p->out); memset(p, 0, sizeof *p);
}
static void answer_search(void) {
    u8 b[128]; struct sockaddr_in f; int fl = sizeof f, n, k = 1, i; char t[48];
    while (fl = sizeof f, (n = recvfrom(g_udp, (char *)b, sizeof b, 0, (struct sockaddr *)&f, &fl)) > 0) {
        if (n != 96 || rd32(b) != MAGIC || rd32(b + 4) != PROTO || rd32(b + 8) != 1 || g_started || !g_hostname[0]) continue;
        for (k = 1, i = 0; i < 7; i++) k += g_peer[i].state == ST_IN; if (k > 7) continue;
        memset(b + 16, 0, 80); wr32(b + 8, 2); memcpy(b + 16, g_guid, 16); _snprintf(t, 47, "%s, %d player%s", g_hostname, k, k > 1 ? "s" : ""); t[47] = 0; strcpy((char *)b + 32, t);     /* same size as the question */
        sendto(g_udp, (char *)b, 96, 0, (struct sockaddr *)&f, fl);
    }
}
static DWORD WINAPI net_thread(void *arg) {
    int i, n; (void)arg;
    while (g_run) {
        fd_set r, w; struct timeval tv = {0, 5000}; double t; int any = 0; FD_ZERO(&r); FD_ZERO(&w); LOCK;
        if (g_listen != INVALID_SOCKET) { FD_SET(g_listen, &r); FD_SET(g_udp, &r); any = 1; }
        for (i = 0; i < 7; i++) if (g_peer[i].state) { FD_SET(g_peer[i].s, &r); if (g_peer[i].nout) FD_SET(g_peer[i].s, &w); any = 1; }
        UNLOCK; if (!any) { if (g_away) break; Sleep(5); FD_ZERO(&r); } else if (select(0, &r, &w, NULL, &tv) == SOCKET_ERROR) { Sleep(5); FD_ZERO(&r); }
        LOCK; t = now_ms();
        if (g_listen != INVALID_SOCKET && FD_ISSET(g_listen, &r)) {
            SOCKET s = accept(g_listen, NULL, NULL); u_long nb = 1; int on = 1;
            if (s != INVALID_SOCKET) { for (i = 0; i < 7 && g_peer[i].state; i++); if (i == 7) closesocket(s); else { ioctlsocket(s, FIONBIO, &nb); setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof on); memset(&g_peer[i], 0, sizeof *g_peer); g_peer[i].s = s; g_peer[i].state = ST_HELLO; g_peer[i].seen = t; } }
        }
        if (g_udp != INVALID_SOCKET && FD_ISSET(g_udp, &r)) answer_search();
        for (i = 0; i < 7; i++) {
            Peer *p = &g_peer[i]; int at = 0; if (!p->state) continue;
            if (FD_ISSET(p->s, &r) && !p->dead) {
                n = recv(p->s, (char *)p->in + p->nin, sizeof p->in - p->nin, 0);
                if (n > 0) { p->nin += n; p->seen = t; } else if (!n || WSAGetLastError() != WSAEWOULDBLOCK) p->dead = 1;
                while (p->nin - at >= HDR && !(p->dead && p->state == ST_HELLO)) {
                    u8 *q = p->in + at; int k = rd16(q); if (k > MAXMSG) { LOG("net: message too long (%d)", k); p->dead = 1; break; } if (p->nin - at < HDR + k) break;
                    if (!handle(p, rd16(q + 2), rd32(q + 4), rd32(q + 8), q + HDR, k)) { LOG("net: bad message kind %d type %x size %d from %u, connection closed", rd16(q + 2), k >= 4 ? rd32(q + HDR) : 0, k, g_host ? p->id : rd32(q + 4)); p->dead = 1; break; }
                    at += HDR + k;
                }
                if (at) { memmove(p->in, p->in + at, p->nin - at); p->nin -= at; }
            }
            flush(p);
            if (p->state == ST_IN && t - p->pinged > 2000) { p->pinged = t; put(p, K_PING, 0, 0, NULL, 0); }
            if (t - p->seen > (p->state == ST_IN ? ALIVE : 5000)) { LOG("net: no sign of life for %.0f s", (t - p->seen) / 1000); p->dead = 1; }
            if (p->kick && t > p->kick) p->dead = 1;
            if (p->dead) remove_peer(p);
        }
        UNLOCK; if (g_cap && !INGAME && !g_away) { if (g_host) g_away = 1; else break; }      /* the last player left does not announce that he quits */
    }
    for (i = 0; i < 7; i++) if (g_peer[i].state) { Peer *p = &g_peer[i]; LOCK; flush(p); UNLOCK; shutdown(p->s, SD_SEND); closesocket(p->s); free(p->out); memset(p, 0, sizeof *p); }
    if (g_listen != INVALID_SOCKET) { closesocket(g_listen); closesocket(g_udp); g_listen = g_udp = INVALID_SOCKET; }
    if (g_host) invite_end(); LOG("net: closed"); return 0;
}
static void net_stop(void) {
    if (g_thread) { g_run = 0; WaitForSingleObject(g_thread, INFINITE); CloseHandle(g_thread); g_thread = NULL; }
    while (g_q) drop(&g_q); g_open = g_away = 0;
}
static void net_start(int host) {
    int i; g_host = host; g_lost = g_started = g_told = g_warned = g_away = g_cap = 0; g_mapsum = 0; memset(g_gone, 0, sizeof g_gone); for (i = 0; i < 8; i++) g_slotid[i] = 0;
    g_run = 1; g_thread = CreateThread(NULL, 0, net_thread, NULL, 0, NULL); SetThreadPriority(g_thread, THREAD_PRIORITY_ABOVE_NORMAL); g_open = 1;
}
static void tell(const char *s) { LOG("net: %s", s); if (!g_test) MessageBoxA((HWND)HND(M32(0x4587cc)), s, "L.E.D. Wars", MB_ICONINFORMATION); }

/* ---- hosting and joining ---- */
static int open_host(void) {
    struct sockaddr_in s = addr(bind_ip(), port()); u_long nb = 1; int on = 1; GUID g;
    g_listen = socket(AF_INET, SOCK_STREAM, 0); g_udp = socket(AF_INET, SOCK_DGRAM, 0); setsockopt(g_listen, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&on, sizeof on); setsockopt(g_udp, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&on, sizeof on);
    if (bind(g_listen, (struct sockaddr *)&s, sizeof s) || listen(g_listen, 8) || bind(g_udp, (struct sockaddr *)&s, sizeof s)) {
        char b[160]; sprintf(b, "The network port %d cannot be used (error %d). Is another game already being hosted on this PC?", port(), WSAGetLastError()); closesocket(g_listen); closesocket(g_udp); g_listen = g_udp = INVALID_SOCKET; tell(b); return 0; }
    ioctlsocket(g_listen, FIONBIO, &nb); ioctlsocket(g_udp, FIONBIO, &nb); CoCreateGuid(&g); memcpy(g_guid, &g, 16); g_hostname[0] = 0; g_me = 1; g_nextid = 2; g_datasum = sum_data(); net_start(1);
    LOG("net: hosting on port %d, data %08x", port(), g_datasum); invite_host(HND(M32(0x4587cc)), port()); return 1;
}
static int read_all(SOCKET s, u8 *b, int n, double until) { int k = 0; while (k < n) { fd_set r; struct timeval tv = {0, 50000}; int g; FD_ZERO(&r); FD_SET(s, &r); if (now_ms() > until) return 0; if (select(0, &r, NULL, NULL, &tv) != 1) continue; g = recv(s, (char *)b + k, n - k, 0); if (g <= 0) return 0; k += g; } return 1; }
static int open_join(const struct sockaddr_in *to) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in me = addr(bind_ip(), 0); u_long nb = 1; int on = 1, k; fd_set w, x; struct timeval tv = {4, 0}; u8 b[HDR + 256]; double until = now_ms() + 8000; Peer *p = &g_peer[0];
    if (me.sin_addr.s_addr) bind(s, (struct sockaddr *)&me, sizeof me); ioctlsocket(s, FIONBIO, &nb); setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof on);
    connect(s, (const struct sockaddr *)to, sizeof *to); FD_ZERO(&w); FD_ZERO(&x); FD_SET(s, &w); FD_SET(s, &x);
    if (select(0, NULL, &w, &x, &tv) != 1 || !FD_ISSET(s, &w)) { closesocket(s); tell("The other PC does not answer. Check the code or address, and whether the game is still open there. A firewall on that PC can also be in the way."); return 0; }
    memset(b, 0, sizeof b); wr16(b, 12); wr16(b + 2, K_HELLO); wr32(b + HDR, MAGIC); wr32(b + HDR + 4, PROTO); wr32(b + HDR + 8, sum_data()); send(s, (char *)b, HDR + 12, 0);
    if (!read_all(s, b, HDR, until) || (k = rd16(b)) > 255 || !read_all(s, b + HDR, k, until)) { closesocket(s); tell("The other PC closed the connection."); return 0; }
    if (rd16(b + 2) != K_WELCOME || k != 4 || rd32(b + HDR) < 2) { closesocket(s); b[HDR + k] = 0; clean(b + HDR, k + 1); tell(rd16(b + 2) == K_REFUSE ? (char *)b + HDR : "The other PC gave an answer this program does not understand."); return 0; }
    g_me = rd32(b + HDR); memset(p, 0, sizeof *p); p->s = s; p->id = 1; p->state = ST_IN; p->seen = now_ms(); net_start(0); LOG("net: joined as player %u", g_me); return 1;
}
static int find_games(u32 cb, u32 ctx, u32 desc) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); u8 q[96] = {0}, b[128]; struct sockaddr_in to[33]; int nto = 0, on = 1, i, j, n, r = 0; u32 ip = bind_ip(), gd, gt, nonce = (u32)now_ms() ^ GetCurrentProcessId(); u_long nb = 1; double t0 = now_ms(), sent = -1000; char name[32][52];
    g_nfound = 0; if (s == INVALID_SOCKET) return 0; setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char *)&on, sizeof on); ioctlsocket(s, FIONBIO, &nb); if (ip) { struct sockaddr_in me = addr(ip, 0); bind(s, (struct sockaddr *)&me, sizeof me); }
    if (g_byaddr) to[nto++] = g_addr;
    else {
        to[nto++] = addr(htonl(INADDR_LOOPBACK), port());
        if (!ip) { INTERFACE_INFO f[32]; DWORD got = 0; if (!WSAIoctl(s, SIO_GET_INTERFACE_LIST, NULL, 0, f, sizeof f, &got, NULL, NULL)) for (i = 0; i < (int)(got / sizeof *f); i++) if (f[i].iiFlags & IFF_UP && !(f[i].iiFlags & IFF_LOOPBACK)) to[nto++] = addr(f[i].iiAddress.AddressIn.sin_addr.s_addr | ~f[i].iiNetmask.AddressIn.sin_addr.s_addr, port()); }     /* the broadcast address of each local network */
    }
    wr32(q, MAGIC); wr32(q + 4, PROTO); wr32(q + 8, 1); wr32(q + 12, nonce);
    while (now_ms() - t0 < 900 && !(g_byaddr && g_nfound)) {
        struct sockaddr_in f; int fl = sizeof f; if (now_ms() - sent > 300) { sent = now_ms(); for (i = 0; i < nto; i++) sendto(s, (char *)q, sizeof q, 0, (struct sockaddr *)&to[i], sizeof *to); }
        n = recvfrom(s, (char *)b, sizeof b, 0, (struct sockaddr *)&f, &fl); if (n < 0) { Sleep(5); continue; }
        if (n != 96 || rd32(b) != MAGIC || rd32(b + 4) != PROTO || rd32(b + 8) != 2 || rd32(b + 12) != nonce || g_nfound >= 32) continue;
        for (j = 0; j < g_nfound && memcmp(g_found[j].guid, b + 16, 16); j++); if (j < g_nfound) continue;
        memcpy(g_found[g_nfound].guid, b + 16, 16); g_found[g_nfound].at = f; clean(b + 32, 48); strcpy(name[g_nfound++], (char *)b + 32);
    }
    closesocket(s);
    if (g_byaddr && !g_nfound) { char t[32]; GUID g; CoCreateGuid(&g); memcpy(g_found[0].guid, &g, 16); g_found[0].at = g_addr; InetNtopA(AF_INET, &g_addr.sin_addr, t, sizeof t); if (g_bycode) strcpy(name[0], "The game of your code"); else sprintf(name[0], "PC at %s", t); g_nfound = 1; }     /* searching may be blocked where joining is not */
    LOG("net: %d game(s) found", g_nfound); gd = galloc(0x50 + 64); gt = galloc(4);
    for (i = 0; i < g_nfound && !r; i++) { memcpy(MEM(gd), MEM(desc), 0x50); memcpy(MEM(gd + 8), g_found[i].guid, 16); M32(gd + 0x30) = gd + 0x50; strcpy(MEM(gd + 0x50), name[i]); r = !guest_call(cb, 4, gd, gt, 0, ctx); }
    gfree(gd); gfree(gt); return 1;
}

/* ---- asking for an address ---- */
static char g_typed[40];
static int parse_addr(const char *s) { char b[40], *q; struct in_addr i; int p = port(); while (*s == ' ') s++; strncpy(b, s, 39); b[39] = 0; q = b + strlen(b); while (q > b && q[-1] == ' ') *--q = 0; q = strchr(b, ':'); if (q) { *q = 0; p = atoi(q + 1); } if (InetPtonA(AF_INET, b, &i) != 1 || p < 1 || p > 65535) return 0; g_addr = addr(i.s_addr, p); return 1; }
static const char *read_typed(void) {                 /* NULL: g_addr is set, otherwise what is wrong with the text */
    u32 ip; u16 p; int k; if (parse_addr(g_typed)) { g_bycode = 0; return NULL; } k = join_read(INVITE_GAME, g_typed, &ip, &p); if (k == JOIN_GOOD) { g_addr = addr(htonl(ip), p); g_bycode = 1; return NULL; }
    return k == JOIN_TYPO ? "There is a mistake in that code. Compare it with the one your friend sent." : k == JOIN_OTHER_GAME ? "That code belongs to another game." : "That is no code and no address. Examples: ABCD-EFGH-JKMN or 192.168.1.20";
}
static INT_PTR CALLBACK addr_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    (void)l; if (m == WM_INITDIALOG) { SetDlgItemTextA(h, 10, g_typed); SendDlgItemMessageA(h, 10, EM_SETSEL, 0, -1); SetFocus(GetDlgItem(h, 10)); return FALSE; }
    if (m == WM_COMMAND && LOWORD(w) == IDCANCEL) return EndDialog(h, 0);
    if (m == WM_COMMAND && LOWORD(w) == IDOK) { GetDlgItemTextA(h, 10, g_typed, sizeof g_typed); { const char *no = read_typed(); if (!no) return EndDialog(h, 1); SetDlgItemTextA(h, 11, no); } }
    return FALSE;
}
static u16 *item(u16 *p, u32 style, int x, int y, int w, int h, int id, u16 cls, const char *s) {
    p = (u16 *)(((uintptr_t)p + 3) & ~(uintptr_t)3); wr32((u8 *)p, style | WS_CHILD | WS_VISIBLE); wr32((u8 *)(p + 2), 0); p[4] = (u16)x; p[5] = (u16)y; p[6] = (u16)w; p[7] = (u16)h; p[8] = (u16)id; p[9] = 0xffff; p[10] = cls; p += 11; while (*s) *p++ = *s++; *p++ = 0; *p++ = 0; return p;
}
static int ask_address(void) {
    static __declspec(align(4)) u16 t[512]; u16 *p = t; const char *s = "Join by code or address"; char f[MAX_PATH]; FILE *k; const char *e = getenv("LEDWARS_NETADDR");
    if (g_test && !nettest_ask()) return e && parse_addr(e);
    _snprintf(f, MAX_PATH - 1, "%s\\network.txt", user_dir()); f[MAX_PATH - 1] = 0; if (!*g_typed && (k = fopen(f, "r"))) { if (!fgets(g_typed, sizeof g_typed, k)) *g_typed = 0; g_typed[strcspn(g_typed, "\r\n")] = 0; fclose(k); }
    memset(t, 0, sizeof t); wr32((u8 *)p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT); p[4] = 4; p[7] = 190; p[8] = 78; p += 11; while (*s) *p++ = *s++; *p++ = 0; *p++ = 8; for (s = "MS Shell Dlg"; *s;) *p++ = *s++; *p++ = 0;
    p = item(p, 0, 8, 8, 174, 18, 11, 0x82, "Join code from the host, or the address of that PC:"); p = item(p, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 8, 30, 174, 13, 10, 0x81, ""); p = item(p, WS_TABSTOP | BS_DEFPUSHBUTTON, 74, 54, 50, 15, IDOK, 0x80, "OK"); item(p, WS_TABSTOP, 132, 54, 50, 15, IDCANCEL, 0x80, "Cancel");
    if (DialogBoxIndirectParamA(GetModuleHandleA(NULL), (LPCDLGTEMPLATEA)t, (HWND)HND(M32(0x4587cc)), addr_proc, 0) != 1) return 0; if ((k = fopen(f, "w"))) { fprintf(k, "%s\n", g_typed); fclose(k); } return 1;
}

/* ---- the host sets up a War of Attrition. Its name says everything, large.c; every PC makes the same map from it ---- */
static int g_warpick[4] = {0, 0, 0, 1}; enum { W_ARMIES = 20, W_SIZE, W_MAP, W_SIDES };
static const char *const g_warlist[4][14] = {{"2 armies", "4 armies"}, {"60 units each", "150 units each, for fast PCs"}, {"By chance", "Landlocked", "Open Sea", "Coast", "Small Land", "Small Sea", "Small Coast"},
    {"By chance", "Country - Country", "Country - Company", "Company - Country", "Zealots - Mercs", "Mercs - Zealots", "Mercs - Country", "Company - Company", "30% Company", "50% Company", "70% Company", "Rebels first", "Assassins Guild first"}};
static INT_PTR CALLBACK war_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int i, k; (void)l; if (m == WM_INITDIALOG) { for (i = 0; i < 4; i++) { for (k = 0; g_warlist[i][k]; k++) SendDlgItemMessageA(h, W_ARMIES + i, CB_ADDSTRING, 0, (LPARAM)g_warlist[i][k]); SendDlgItemMessageA(h, W_ARMIES + i, CB_SETCURSEL, g_warpick[i], 0); } return TRUE; }
    if (m == WM_COMMAND && LOWORD(w) == IDCANCEL) return EndDialog(h, 0);
    if (m == WM_COMMAND && LOWORD(w) == IDOK) { for (i = 0; i < 4; i++) g_warpick[i] = max((int)SendDlgItemMessageA(h, W_ARMIES + i, CB_GETCURSEL, 0, 0), 0); return EndDialog(h, 1); }
    return FALSE;
}
int net_war_choice(void *lobby, char *name) {
    static __declspec(align(4)) u16 t[768]; static const char *const what[4] = {"Armies:", "Size:", "Map:", "Sides:"}; u16 *p = t; const char *s = "War of Attrition"; int i, land; LARGE_INTEGER r; const char *e = getenv("LEDWARS_NETWARPICK");
    if (g_test && !(e && !strcmp(e, "show"))) { if (!e || sscanf(e, "%d,%d,%d,%d", &g_warpick[0], &g_warpick[1], &g_warpick[2], &g_warpick[3]) != 4) return 0; }
    else {
        memset(t, 0, sizeof t); wr32((u8 *)p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT); p[4] = 11; p[7] = 200; p[8] = 130; p += 11; while (*s) *p++ = *s++; *p++ = 0; *p++ = 8; for (s = "MS Shell Dlg"; *s;) *p++ = *s++; *p++ = 0;
        for (i = 0; i < 4; i++) { p = item(p, 0, 8, 10 + 17 * i, 40, 10, 0xffff, 0x82, what[i]); p = item(p, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 50, 8 + 17 * i, 142, 160, W_ARMIES + i, 0x85, ""); }
        p = item(p, 0, 8, 78, 184, 24, 0xffff, 0x82, "Armies without a player are led by the computer. This mode is new over the network and not yet tested over the internet."); p = item(p, WS_TABSTOP | BS_DEFPUSHBUTTON, 84, 109, 50, 15, IDOK, 0x80, "OK"); item(p, WS_TABSTOP, 142, 109, 50, 15, IDCANCEL, 0x80, "Cancel");
        if (g_test) nettest_window("War of Attrition"); if (DialogBoxIndirectParamA(GetModuleHandleA(NULL), (LPCDLGTEMPLATEA)t, (HWND)lobby, war_proc, 0) != 1) return 0;
    }
    QueryPerformanceCounter(&r); land = g_warpick[2] ? g_warpick[2] : 1 + (int)(r.QuadPart / 7 % 6); sprintf(name, "WOA-%d-%d-%d-%d-%x.map", g_warpick[0] ? 4 : 2, g_warpick[1] ? 150 : 60, land, g_warpick[3], (unsigned)(r.QuadPart * 2654435761u) | 1); return 1;
}

/* ---- the IDirectPlay2A object ---- */
static u32 o_dp;
H(dp_query) { M32(a[2]) = a[0]; return 0; }
H(dp_ok) { return 0; }
/* The original leaves its connection open when a player quits a game. We close it, but the host's copy goes on passing messages between the
   others until they are done; the thread then ends by itself. */
static void leave(void) {
    int i, n = 0; if (!g_open) return; if (!g_host || !g_started) { net_stop(); return; }
    LOCK; for (i = 0; i < 7; i++) n += g_peer[i].state == ST_IN; g_away = 1; while (g_q) { if (!g_q->from) put_others(K_LEFT, rd32(g_q->d + 8), NULL, 0); drop(&g_q); } UNLOCK; g_open = 0;
    if (n > 1) { LOG("net: %d others play on through this PC", n); notice("The others play on through this PC. Keep the game open."); }
}
H(dp_close) { leave(); return 0; }
H(dp_open) {
    int i; net_stop(); if (a[2] & 2) return open_host() ? 0 : E_FAIL_;
    for (i = 0; i < g_nfound; i++) if (!memcmp(g_found[i].guid, MEM(a[1] + 8), 16)) return open_join(&g_found[i].at) ? 0 : E_FAIL_;
    return E_FAIL_;
}
H(dp_enum_sessions) { return find_games(a[3], a[4], a[1]) ? 0 : E_FAIL_; }
H(dp_create_player) { if (!g_open) return E_FAIL_; if (g_host && a[2] && M32(a[2] + 8)) { char b[12]; strncpy(b, GP(M32(a[2] + 8)), 11); b[11] = 0; clean((u8 *)b, 12); LOCK; strcpy(g_hostname, *b ? b : "Unknown"); UNLOCK; } M32(a[1]) = g_me; return 0; }

static int slot_of(u32 id) { int i; for (i = 0; i < 8; i++) if (id && g_slotid[i] == id) return i; return -1; }
static void learn_slots(void) {                       /* who plays which colour is fixed once the game begins */
    int i; if (g_cap) return; g_cap = 128 / (PLAYERS > 1 ? PLAYERS : 2); if (g_cap < 16) g_cap = 16; g_slotid[0] = 1; for (i = 1; i < 8; i++) { g_slotid[i] = M32(REC(i, 0)) == 2 ? M32(REC(i, 0x54)) : 0; } g_slotid[ME & 7] = g_me;
}
H(dp_send) {
    u32 to = a[2], n = a[5], t; int first = M32(ESP) == 0x42a07b; u8 m[MAXMSG + 4], was[16]; int i; if (!g_open || n < 4 || n > MAXMSG) return 0;     /* an error here would end the game: a lost connection shows up in dp_receive */
    memcpy(m, MEM(a[4]), n); t = rd32(m);
    if (INGAME && M32(ESP) == 0x42a012 && (t == 0x6e || t < 0x64 || is_order(t))) return 0;     /* after a wait of some seconds the original sends its last tick again. Nothing gets lost here, and at tick 0 it would send zeros */
    if (INGAME && t >= 0x6e) {
        learn_slots();
        if (is_order(t) && first) {                   /* buffers hold 128 orders for all players together: a share for each */
            if ((int)NORDERS > g_cap) { LOG("net: %d orders dropped, the limit is %d for a tick", NORDERS - g_cap, g_cap); NORDERS = g_cap; }
            memcpy(was, m + 4, 16); fit_order(m, "our");
            if (rd32(m) != t) { for (i = 0; i < 128; i++) { u32 k = ORDERS + 20 * i, h = HISTORY + 20 * i; if (i < (int)NORDERS && !memcmp(MEM(k + 4), was, 16)) { M32(k) = 0xde; M16(k + 8) = 0; } if (!memcmp(MEM(h + 4), was, 16)) { M32(h) = 0xde; M16(h + 8) = 0; } } }
        }
        if (t == 0x6e && first) nettest_tick(TICK);
    }
    if (g_test && nettest_evil(m, n)) return 0;
    LOCK;
    if (g_host) {
        if (t == 0x6a) { g_started = 1; for (i = 0; i < 7; i++) if (g_peer[i].state) { int k; for (k = 1; k < 8 && !(M32(REC(k, 0)) == 2 && M32(REC(k, 0x54)) == g_peer[i].id); k++); if (g_peer[i].state != ST_IN || k == 8) { put(&g_peer[i], K_REFUSE, 1, 0, NULL, 0); g_peer[i].state = ST_HELLO; g_peer[i].dead = 1; } } }     /* connected, but without a place yet */
        if (t == 0x69) { u8 s[4]; wr32(s, sum_map((char *)m + 4)); put_others(K_MAP, 1, s, 4); }
        if (!to) put_others(K_DATA, 1, m, n); else { Peer *p = by_id(to); if (p) { put(p, K_DATA, 1, to, m, n); if (t == 0x67) p->kick = now_ms() + 3000; } }
    } else put(&g_peer[0], K_DATA, g_me, to, m, n);
    UNLOCK; if (t == 0x6f || t == 0x70) leave(); return 0;
}
/* One message for the game, or none. During the game only messages for the current tick are handed over; those for the next one wait here,
   so the original's own store for early messages stays empty and every order is checked against the map it was given for. */
H(dp_receive) {
    u32 r = E_NOMSG, held[16]; int nheld = 0, lobby = M32(ESP) == 0x42befe, game = INGAME != 0, i, s; Msg **p, *m; if (!g_open) return E_FAIL_;
    if (lobby && game) return E_NOMSG;                /* the game has just begun inside the lobby's own loop */
    if (game) { learn_slots(); if ((int)NPENDING > g_cap) NPENDING = g_cap; }      /* clicks while waiting would run over the 128 places */
    LOCK;
    for (p = &g_q; (m = *p);) {
        u32 t = rd32(m->d), from = m->from ? m->from : rd32(m->d + 8);
        if (game) {
            for (i = 0; i < nheld && held[i] != from; i++); if (i < nheld) { p = &m->next; continue; }
            if (t < 0x6e && t != 5) { drop(p); continue; } s = slot_of(from); if (s < 0) { LOG("net: message %x from %u, who has no place", t, from); drop(p); continue; }
            if (t == 5 || t == 0x6f || t == 0x70) {   /* the original counted a leaver twice when his "ready" for this tick had already come: wait for the next one */
                if (!g_gone[s] && READY_SEEN(s) && GOT(s) == WANT(s)) { if (nheld < 16) held[nheld++] = from; p = &m->next; continue; }
                if (g_host && t == 5) put_others(K_LEFT, from, NULL, 0); if (g_gone[s]) { drop(p); continue; }
                g_gone[s] = 1; wr32(m->d, s ? 0x70 : 0x6f); m->n = 4; LOG("net: player %d left at tick %d", s, TICK); war_left(s);
            } else {
                s32 d = (s32)(rd32(m->d + 4) - TICK); if (d == 1) { if (nheld < 16) held[nheld++] = from; p = &m->next; continue; }
                if (d > 1 || rd16(m->d + (t == 0x6e ? 10 : 12)) != s || (is_order(t) && NORDERS >= 128)) { Peer *q = g_host ? by_id(from) : NULL; LOG("net: player %d broke the rules (type %x, tick %+d)", s, t, d); if (q) q->dead = 1; drop(p); continue; }
                if (d < 0) { drop(p); continue; }     /* already done */
                if (t == 0x6e) { u32 k = rd32(m->d + 12); if (k != ~0u && k != M32(0x48824c)) { if (!g_warned) { g_warned = 1; LOG("net: OUT OF STEP with player %d at tick %d (%08x, ours %08x)", s, TICK, k, M32(0x48824c)); notice("The games are no longer the same on all PCs"); } wr32(m->d + 12, ~0u); } }     /* else the original writes debug files at every tick */
                else { fit_order(m->d, "a received"); keep_high(m->d); }
            }
        } else {
            if (t == 5 && g_host) put_others(K_LEFT, from, NULL, 0); if (t >= 0x6e) { p = &m->next; continue; }
            if (t == 0x6a && !g_host && (!g_mapsum || g_mapsum != sum_map((char *)MEM(0x4587e8)))) { drop(p); tell("Your copy of this scenario differs from the host's, or is missing."); for (i = 0; i < 7; i++) g_peer[i].dead = 1; continue; }
        }
        if (g_test && lobby) LOG("net: the lobby gets message %x", t);
        M32(a[1]) = m->from; M32(a[2]) = g_me; if (M32(a[5]) < (u32)m->n) m->n = M32(a[5]); memcpy(MEM(a[4]), m->d, m->n); M32(a[5]) = m->n; drop(p); r = 0; break;
    }
    if (r == E_NOMSG && g_lost && !nheld) {
        if (lobby) { if (!g_told) { g_told = 1; M32(a[1]) = 1; M32(a[2]) = g_me; M32(a[4]) = 0x67; M32(a[5]) = 4; r = 0; } }     /* as if the host had removed us: the lobby opens up again */
        else { if (!g_told) { g_told = 1; notice("The connection to the host was lost"); } r = E_FAIL_; }
    }
    UNLOCK;
    if (r == E_NOMSG && M32(0x458474)) { MSG w; PeekMessageA(&w, NULL, 0, 0, PM_NOREMOVE); script_poll(); Sleep(1); }     /* the first ticks wait in a tight loop */
    return r;
}
static u32 dp_object(void) {
    static const struct { int at, n; HostFn f; } v[] = {{0, 3, dp_query}, {1, 1, dp_ok}, {2, 1, dp_ok}, {4, 1, dp_close}, {6, 7, dp_create_player}, {13, 6, dp_enum_sessions}, {24, 3, dp_open}, {25, 6, dp_receive}, {26, 6, dp_send}}; int i, k; u32 t;
    if (o_dp) return o_dp; t = galloc(4 * 32); o_dp = galloc(16); M32(o_dp) = t;
    for (i = 0; i < 32; i++) { for (k = 0; k < 9 && v[k].at != i; k++); M32(t + 4 * i) = k < 9 ? host_fn("IDirectPlay2", v[k].n, v[k].f) : host_fn("IDirectPlay2 (unused)", 0, NULL); }
    return o_dp;
}
static u32 g_prov[2];
/* The title menu has already asked what to do: press the lobby's own buttons for it. It runs beside the dialog, which waits for messages. */
static int g_how; void net_lobby(int how) { g_how = how; }
static DWORD WINAPI helper(void *arg) {
    int how = (int)(intptr_t)arg, i; char name[32] = ""; HWND d; for (i = 0; i < 200 && !M32(0x4587cc); i++) Sleep(20); Sleep(150); if (!(d = (HWND)HND(M32(0x4587cc)))) return 0;
    GetDlgItemTextA(d, 0x66, name, sizeof name); if (!*name) SetDlgItemTextA(d, 0x66, how == 1 ? "Host" : "Player");
    SendDlgItemMessageA(d, 0x67, CB_SETCURSEL, how == 3, 0); PostMessageA(d, WM_COMMAND, MAKEWPARAM(0x67, CBN_SELENDOK), 0); if (how != 1) return 0;
    for (i = 0; i < 250 && IsWindow(d) && !M32(0x458588); i++) Sleep(20); if (IsWindow(d) && M32(0x458588)) { Sleep(100); PostMessageA(d, WM_COMMAND, 0x76, 0); } return 0;
}
u32 net_dplay_enumerate(Cpu *c, u32 *a) {             /* the choices in the lobby's "Server provider" list */
    static const char *const n[2] = {"Local network", "Join by code or address"}; static u32 s[2]; int i; (void)c; if (!start_up()) return E_FAIL_;
    for (i = 0; i < 2; i++) { if (!s[i]) { g_prov[i] = galloc(16); M32(g_prov[i]) = MAGIC + i; s[i] = galloc(32); strcpy(MEM(s[i]), n[i]); } guest_call(a[0], 5, g_prov[i], s[i], 1, 0, a[1]); }
    if (g_how) { CloseHandle(CreateThread(NULL, 0, helper, (void *)(intptr_t)g_how, 0, NULL)); g_how = 0; } if (g_test) nettest_lobby(); return 0;
}
u32 net_dplay_create(Cpu *c, u32 *a) { (void)c; if (!start_up()) return E_FAIL_; g_byaddr = a[0] && a[0] == g_prov[1]; if (g_byaddr && !ask_address()) return E_FAIL_; M32(a[1]) = dp_object(); return 0; }
