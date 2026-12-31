/* See join.h. One worker thread does all the talking, so nothing here holds the game up. */
#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#define CLOSE closesocket
#define BLOCKED() (WSAGetLastError() == WSAEWOULDBLOCK)
typedef CRITICAL_SECTION Lock;
#define LOCK() EnterCriticalSection(&lock)
#define UNLOCK() LeaveCriticalSection(&lock)
#define NOW() GetTickCount()
#define REST(ms) Sleep(ms)
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define CLOSE close
#define INVALID_SOCKET (-1)
#define BLOCKED() (errno == EINPROGRESS || errno == EWOULDBLOCK)
typedef int SOCKET;
typedef pthread_mutex_t Lock;
#define LOCK() pthread_mutex_lock(&lock)
#define UNLOCK() pthread_mutex_unlock(&lock)
static uint32_t NOW(void);
#define REST(ms) usleep((ms) * 1000)
#endif
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "join.h"

#ifndef _WIN32
static uint32_t NOW(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
#endif

#define LEASE 7200                          /* seconds; renewed at half of it, so a crash does not leave the port open for long */

static Lock lock;
static int ready, running;
static JoinInfo info;
static struct { int serial; uint16_t port; int game, protocols, ask; char what[48]; } want;        /* port 0: closed */
static int done_serial;                     /* the last wish that was carried out */
static void (*logger)(const char *);

/* for the tests: where to look instead of the real network */
#ifdef JOIN_TEST
const char *join_test_ssdp, *join_test_gateway, *join_test_stun; int join_test_ssdp_port, join_test_pmp_port, join_test_stun_port;
#endif

static void note(const char *f, ...) {
    char s[200]; va_list v;
    if (!logger) return;
    va_start(v, f); vsnprintf(s, sizeof s, f, v); va_end(v);
    logger(s);
}

/* ---- the code: 4 bits game number, 32 address, 16 port, 8 check, in Crockford's base 32 ---- */
static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static uint8_t check(uint64_t v) {
    uint8_t c = 0x5a;
    for (int i = 48; i >= 0; i -= 8) { c ^= (uint8_t)(v >> i); for (int k = 0; k < 8; k++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 0x07 : c << 1); }
    return c;
}
void join_make(int game, uint32_t ip, uint16_t port, char code[JOIN_CODE]) {
    uint64_t v = (uint64_t)(game & 15) << 48 | (uint64_t)ip << 16 | port;
    v = v << 8 | check(v);
    char *q = code;
    for (int i = 0; i < 12; i++) { if (i && i % 4 == 0) *q++ = '-'; *q++ = letters[v >> (55 - i * 5) & 31]; }
    *q = 0;
}
int join_read(int game, const char *s, uint32_t *ip, uint16_t *port) {
    uint64_t v = 0; int n = 0;
    for (; *s; s++) {
        int c = toupper((unsigned char)*s);
        if (c == ' ' || c == '-' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == 'O') c = '0';
        if (c == 'I' || c == 'L') c = '1';
        const char *l = strchr(letters, c);
        if (!l || ++n > 12) return JOIN_NO_CODE;
        v = v << 5 | (uint64_t)(l - letters);
    }
    if (n != 12) return JOIN_NO_CODE;
    if (check(v >> 8) != (uint8_t)v || !(uint16_t)(v >> 8) || !(uint32_t)(v >> 24)) return JOIN_TYPO;
    if ((int)(v >> 56) != game) return JOIN_OTHER_GAME;
    *ip = (uint32_t)(v >> 24); *port = (uint16_t)(v >> 8);
    return JOIN_GOOD;
}

/* ---- sockets with a time limit ---- */
static int wait_for(SOCKET s, int write, int ms) {
    fd_set f; struct timeval t; t.tv_sec = ms / 1000; t.tv_usec = ms % 1000 * 1000;
    FD_ZERO(&f); FD_SET(s, &f);
    return select((int)s + 1, write ? NULL : &f, write ? &f : NULL, NULL, &t) == 1;
}
static void unblock(SOCKET s) {
#ifdef _WIN32
    u_long on = 1; ioctlsocket(s, FIONBIO, &on);
#else
    fcntl(s, F_SETFL, O_NONBLOCK);
#endif
}
static struct sockaddr_in place(uint32_t ip, int port) {
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(ip); a.sin_port = htons((uint16_t)port);
    return a;
}
static int number(const char *s, uint32_t *ip) {                /* a.b.c.d */
    unsigned a, b, c, d; char x;
    if (sscanf(s, "%3u.%3u.%3u.%3u%c", &a, &b, &c, &d, &x) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return 0;
    *ip = a << 24 | b << 16 | c << 8 | d;
    return 1;
}
static int is_private(uint32_t a) {
    return a >> 24 == 10 || a >> 24 == 127 || a >> 24 == 0 || a >> 20 == 0xac1 || a >> 16 == 0xc0a8 || a >> 16 == 0xa9fe || a >> 22 == 0x64400000u >> 22 || a >> 28 >= 0xe;
}
static int is_shared(uint32_t a) { return a >> 22 == 0x64400000u >> 22; }      /* 100.64.0.0/10: a provider's own network */
static uint32_t local_address(uint32_t toward) {                /* the address this PC uses to reach another; nothing is sent */
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = place(toward, 9), me; socklen_t n = sizeof me; uint32_t r = 0;
    if (s == INVALID_SOCKET) return 0;
    if (!connect(s, (struct sockaddr *)&a, sizeof a) && !getsockname(s, (struct sockaddr *)&me, &n)) r = ntohl(me.sin_addr.s_addr);
    CLOSE(s);
    return r;
}
static uint32_t gateway(void) {
#ifdef JOIN_TEST
    uint32_t g = 0; if (join_test_gateway) { number(join_test_gateway, &g); return g; }
#endif
#ifdef _WIN32
    struct { DWORD dest, mask, policy, next, rest[10]; } r;     /* MIB_IPFORWARDROW */
    HMODULE m = LoadLibraryExA("iphlpapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    DWORD (WINAPI *best)(DWORD, DWORD, void *) = m ? (DWORD (WINAPI *)(DWORD, DWORD, void *))(void *)GetProcAddress(m, "GetBestRoute") : NULL;
    return best && !best(htonl(0x08080808), 0, &r) ? ntohl(r.next) : 0;
#else
    return 0;
#endif
}

/* ---- the public address, asked from a public STUN server (RFC 5389) ---- */
static uint32_t stun(const char *host, int port) {
    struct addrinfo hint, *a = NULL; char p[8]; uint32_t r = 0; uint8_t q[20] = {0, 1, 0, 0, 0x21, 0x12, 0xa4, 0x42}, b[600];
    memset(&hint, 0, sizeof hint); hint.ai_family = AF_INET; hint.ai_socktype = SOCK_DGRAM; sprintf(p, "%d", port);
    if (getaddrinfo(host, p, &hint, &a) || !a) return 0;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    for (int i = 8; i < 20; i++) q[i] = (uint8_t)(rand() >> 4 ^ NOW() >> (i & 7));
    for (int k = 0; k < 3 && !r && s != INVALID_SOCKET; k++) {
        sendto(s, (char *)q, 20, 0, a->ai_addr, (int)a->ai_addrlen);
        if (!wait_for(s, 0, 400 << k)) continue;
        int n = (int)recvfrom(s, (char *)b, sizeof b, 0, NULL, NULL);
        if (n < 20 || b[0] != 1 || b[1] != 1 || memcmp(b + 4, q + 4, 16)) continue;
        for (int i = 20; i + 4 <= n;) {
            int t = b[i] << 8 | b[i + 1], l = b[i + 2] << 8 | b[i + 3]; const uint8_t *d = b + i + 4;
            if (i + 4 + l > n) break;
            if ((t == 0x20 || t == 1) && l >= 8 && d[1] == 1) {
                r = (uint32_t)d[4] << 24 | d[5] << 16 | d[6] << 8 | d[7];
                if (t == 0x20) { r ^= 0x2112a442; break; }
            }
            i += 4 + ((l + 3) & ~3);
        }
    }
    if (s != INVALID_SOCKET) CLOSE(s);
    freeaddrinfo(a);
    return r;
}
static uint32_t public_address(void) {
#ifdef JOIN_TEST
    if (join_test_stun) return stun(join_test_stun, join_test_stun_port);
#endif
    uint32_t r = stun("stun.l.google.com", 19302);
    return r ? r : stun("stun.cloudflare.com", 3478);
}

/* ---- UPnP: find the router, read its description, ask it for the port ---- */
typedef struct { int kind; uint32_t ip, me; int port; char path[256], service[80]; } Router;       /* kind: 0 none, 1 UPnP, 2 NAT-PMP */

/* one HTTP request; the answer's body is returned, *status gets its number */
static char *http(uint32_t ip, int port, const char *head, const char *body, int *status) {
    enum { MOST = 256 * 1024 };
    struct sockaddr_in a = place(ip, port); SOCKET s = socket(AF_INET, SOCK_STREAM, 0); uint32_t t0 = NOW();
    char *b = NULL; int n = 0, cap = 0;
    *status = 0;
    if (s == INVALID_SOCKET) return NULL;
    unblock(s);
    if (connect(s, (struct sockaddr *)&a, sizeof a) && !BLOCKED()) { CLOSE(s); return NULL; }
    const char *part[2]; part[0] = head; part[1] = body ? body : "";
    for (int i = 0; i < 2; i++) for (int at = 0, l = (int)strlen(part[i]); at < l;) {
        int c = wait_for(s, 1, 2000) ? (int)send(s, part[i] + at, l - at, 0) : -1;
        if (c <= 0) { CLOSE(s); return NULL; }
        at += c;
    }
    while (n < MOST && NOW() - t0 < 5000) {
        if (n + 4097 > cap) { char *q = realloc(b, cap = cap ? cap * 2 : 16384); if (!q) break; b = q; }
        if (!wait_for(s, 0, 2000)) break;
        int c = (int)recv(s, b + n, 4096, 0);
        if (c <= 0) break;
        n += c; b[n] = 0;
        char *e = strstr(b, "\r\n\r\n");                        /* some routers keep the line open: stop at the stated length */
        if (e) for (char *l = b; l < e; l++) if (*l == '\n') {
            char k[17]; int i = 0; for (; i < 16 && l[1 + i]; i++) k[i] = (char)tolower((unsigned char)l[1 + i]); k[i] = 0;
            if (!strncmp(k, "content-length:", 15)) { int want_n = atoi(l + 16); if (want_n >= 0 && n >= e + 4 - b + want_n) goto got; }
        }
    }
got:
    CLOSE(s);
    if (!b) return NULL;
    b[n < cap ? n : cap - 1] = 0;
    char *e = n ? strstr(b, "\r\n\r\n") : NULL;
    if (!e || sscanf(b, "HTTP/%*d.%*d %d", status) != 1) { free(b); return NULL; }
    memmove(b, e + 4, strlen(e + 4) + 1);
    return b;
}
/* http://1.2.3.4:80/path */
static int split(const char *url, uint32_t *ip, int *port, char *path, int size) {
    char h[32]; int n = 0;
    if (strncmp(url, "http://", 7) && strncmp(url, "HTTP://", 7)) return 0;
    for (url += 7; *url && *url != ':' && *url != '/' && n < 31; n++) h[n] = *url++;
    h[n] = 0; *port = 80;
    if (*url == ':') *port = (int)strtol(url + 1, (char **)&url, 10);
    if (*url && *url != '/') return 0;
    n = (int)strcspn(url, " \t\r\n<>\"");
    if (n >= size || !number(h, ip) || *port < 1 || *port > 65535) return 0;
    memcpy(path, url, n); path[n] = 0; if (!n) strcpy(path, "/");
    return 1;
}
/* the text of <tag> between s and e */
static int tag(const char *s, const char *e, const char *name, char *out, int size) {
    char open[64]; snprintf(open, sizeof open, "<%s>", name);
    const char *a = strstr(s, open); if (!a || (e && a > e)) return 0;
    a += strlen(open); while (isspace((unsigned char)*a)) a++;
    int n = (int)strcspn(a, "<"); while (n && isspace((unsigned char)a[n - 1])) n--;
    if (n >= size) return 0;
    memcpy(out, a, n); out[n] = 0;
    return 1;
}
static int describe(Router *r, const char *url) {
    uint32_t ip; int port, status, found = 0; char path[256], head[400];
    if (!split(url, &ip, &port, path, sizeof path) || ip != r->ip) return 0;    /* only the device that answered */
    snprintf(head, sizeof head, "GET %s HTTP/1.1\r\nHost: %u.%u.%u.%u:%d\r\nConnection: close\r\n\r\n", path, ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, port);
    char *x = http(ip, port, head, NULL, &status), control[256], base[256];
    if (!x) return 0;
    for (const char *s = x; status == 200 && !found && (s = strstr(s, "<service>")) != NULL; s++) {
        const char *e = strstr(s, "</service>");
        if (!e) break;
        if (!tag(s, e, "serviceType", r->service, sizeof r->service) || !tag(s, e, "controlURL", control, sizeof control)) continue;
        if (!strstr(r->service, ":WANIPConnection:") && !strstr(r->service, ":WANPPPConnection:")) continue;
        if (strpbrk(r->service, "\"\r\n ") || strpbrk(control, "\r\n ")) continue;
        r->port = port;
        if (!strncmp(control, "http://", 7)) found = split(control, &ip, &r->port, r->path, sizeof r->path) && ip == r->ip;
        else {
            if (tag(x, NULL, "URLBase", base, sizeof base) && base[0]) { char p[256]; if (split(base, &ip, &port, p, sizeof p) && ip == r->ip) r->port = port; }
            snprintf(r->path, sizeof r->path, "%s%s", control[0] == '/' ? "" : "/", control); found = 1;
        }
    }
    free(x);
    if (found) r->kind = 1;
    return found;
}
static int find_upnp(Router *r) {
    static const char *kind[] = {"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2", "urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1"};
    uint32_t group = 0xeffffffa; int port = 1900, found = 0, n_seen = 0; char seen[8][256];
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in me = place(r->me, 0), to; char b[1600];
#ifdef JOIN_TEST
    if (join_test_ssdp) { number(join_test_ssdp, &group); port = join_test_ssdp_port; }
#endif
    if (s == INVALID_SOCKET) return 0;
    bind(s, (struct sockaddr *)&me, sizeof me);                 /* on the network that leads to the internet */
    setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (char *)&me.sin_addr, sizeof me.sin_addr);
    to = place(group, port);
    for (int round = 0; round < 2 && !found; round++) {
        for (int k = 0; k < 4; k++) {
            int n = snprintf(b, sizeof b, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: %s\r\n\r\n", kind[k]);
            sendto(s, b, n, 0, (struct sockaddr *)&to, sizeof to);
        }
        for (uint32_t t0 = NOW(); !found && NOW() - t0 < 1300;) {
            struct sockaddr_in from; socklen_t fl = sizeof from; char url[256];
            if (!wait_for(s, 0, 200)) continue;
            int n = (int)recvfrom(s, b, sizeof b - 1, 0, (struct sockaddr *)&from, &fl), i = 0;
            if (n <= 0) continue;
            b[n] = 0; url[0] = 0;
            for (char *l = strchr(b, '\n'); l; l = strchr(l, '\n')) {
                static const char key[] = "location:"; l++;
                for (i = 0; key[i] && tolower((unsigned char)l[i]) == key[i]; i++) {}
                if (!key[i]) { l += i + strspn(l + i, " \t"); int c = (int)strcspn(l, "\r\n \t"); if (c < 256) { memcpy(url, l, c); url[c] = 0; } break; }
            }
            r->ip = ntohl(from.sin_addr.s_addr);
            for (i = 0; i < n_seen && strcmp(seen[i], url); i++) {}
            if (!url[0] || i < n_seen || n_seen == 8 || (!is_private(r->ip) && r->ip != r->me)) continue;
            strcpy(seen[n_seen++], url);
            found = describe(r, url);
        }
    }
    CLOSE(s);
    return found;
}
static char *soap(const Router *r, const char *action, const char *args, int *status) {
    char body[1500], head[900];
    int n = snprintf(body, sizeof body, "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n", action, r->service, args, action);
    snprintf(head, sizeof head, "POST %s HTTP/1.1\r\nHost: %u.%u.%u.%u:%d\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%s#%s\"\r\nContent-Length: %d\r\nConnection: close\r\n\r\n",
        r->path, r->ip >> 24, r->ip >> 16 & 255, r->ip >> 8 & 255, r->ip & 255, r->port, r->service, action, n);
    return http(r->ip, r->port, head, body, status);
}
static int upnp_add(const Router *r, int udp, uint16_t in, uint16_t out, const char *what, int lease) {     /* 0: done, otherwise the router's error */
    char a[700], no[16]; int status, e = -1;
    snprintf(a, sizeof a, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>%s</NewProtocol><NewInternalPort>%u</NewInternalPort>"
        "<NewInternalClient>%u.%u.%u.%u</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>%s</NewPortMappingDescription><NewLeaseDuration>%d</NewLeaseDuration>",
        out, udp ? "UDP" : "TCP", in, r->me >> 24, r->me >> 16 & 255, r->me >> 8 & 255, r->me & 255, what, lease);
    char *x = soap(r, "AddPortMapping", a, &status);
    if (x) { e = status == 200 ? 0 : tag(x, NULL, "errorCode", no, sizeof no) ? atoi(no) : status; free(x); }
    return e;
}
static void upnp_remove(const Router *r, int udp, uint16_t out) {
    char a[200]; int status;
    snprintf(a, sizeof a, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>%s</NewProtocol>", out, udp ? "UDP" : "TCP");
    free(soap(r, "DeletePortMapping", a, &status));
}

/* ---- NAT-PMP (RFC 6886): what routers without UPnP often speak ---- */
static int pmp(uint32_t ip, const uint8_t *q, int n, uint8_t *a, int size) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); int port = 5351, got = 0;
#ifdef JOIN_TEST
    if (join_test_pmp_port) port = join_test_pmp_port;
#endif
    struct sockaddr_in to = place(ip, port);
    if (s == INVALID_SOCKET) return 0;
    if (!connect(s, (struct sockaddr *)&to, sizeof to))         /* so that only the router's answers arrive */
        for (int k = 0; k < 3 && !got; k++) {
            send(s, (const char *)q, n, 0);
            if (!wait_for(s, 0, 250 << k)) continue;
            int c = (int)recv(s, (char *)a, size, 0);
            got = c >= 8 && a[0] == 0 && a[1] == (q[1] | 128) && !a[2] && !a[3] ? c : 0;
        }
    CLOSE(s);
    return got;
}
static uint16_t pmp_map(const Router *r, int udp, uint16_t in, uint16_t out, uint32_t lease) {       /* the public port, or 0 */
    uint8_t a[16], q[12]; memset(q, 0, sizeof q);
    q[1] = udp ? 1 : 2; q[4] = in >> 8; q[5] = (uint8_t)in; q[6] = out >> 8; q[7] = (uint8_t)out; q[10] = (uint8_t)(lease >> 8); q[11] = (uint8_t)lease;
    return pmp(r->ip, q, 12, a, 16) >= 16 && (a[8] << 8 | a[9]) == in ? (uint16_t)(a[10] << 8 | a[11]) : 0;
}

static uint32_t router_address(const Router *r) {               /* what the router takes for its public address */
    uint32_t ip = 0; int status;
    if (r->kind == 1) {
        char *x = soap(r, "GetExternalIPAddress", "", &status), t[32];
        if (x) { if (status == 200 && tag(x, NULL, "NewExternalIPAddress", t, sizeof t)) number(t, &ip); free(x); }
    } else if (r->kind == 2) { uint8_t q[2] = {0, 0}, a[12]; if (pmp(r->ip, q, 2, a, 12) >= 12) ip = (uint32_t)a[8] << 24 | a[9] << 16 | a[10] << 8 | a[11]; }
    return ip;
}

/* ---- the worker ---- */
typedef struct { Router r; uint32_t pub, routers, gate; } Net;
static void look(Net *n) {
    memset(n, 0, sizeof *n);
    uint32_t g = n->gate = gateway();
    n->r.me = local_address(g ? g : 0x08080808);
    if (n->r.me && !find_upnp(&n->r)) {
        uint8_t q[2] = {0, 0}, a[12];
        n->r.ip = g;
        if (g && pmp(g, q, 2, a, 12) >= 12) n->r.kind = 2;
    }
    n->routers = router_address(&n->r);
    note("join: router %s", n->r.kind == 1 ? "found by UPnP" : n->r.kind == 2 ? "found by NAT-PMP" : "does not open ports");
}
/* opens all protocols on one and the same public port; 0: refused */
static uint16_t open_all(const Router *r, uint16_t in, uint16_t first, int protocols, const char *what) {
    for (int k = 0; k < 10; k++) {
        uint16_t out = (uint16_t)(first + k); int good = 1, last = 0;
        if (!out) return 0;
        for (int u = 0; u < 2 && good; u++) {
            if (!(protocols & (u ? JOIN_UDP : JOIN_TCP))) continue;
            if (r->kind == 1) {
                last = upnp_add(r, u, in, out, what, LEASE);
                if (last == 725) last = upnp_add(r, u, in, out, what, 0);           /* it only knows "until further notice" */
                good = !last;
            } else { uint16_t got = pmp_map(r, u, in, out, LEASE); if (got && got != out) pmp_map(r, u, in, 0, 0); good = got == out; }
            if (!good && u && protocols & JOIN_TCP) { if (r->kind == 1) upnp_remove(r, 0, out); else pmp_map(r, 0, in, 0, 0); }
        }
        if (good) return out;
        note("join: port %u refused by the router (%d)", out, last);
        if (r->kind == 1 && last != 718 && last != 501 && last != 729) return 0;    /* 718: taken by another PC, so try the next */
    }
    return 0;
}
static void close_all(const Router *r, uint16_t in, uint16_t out, int protocols) {
    for (int u = 0; u < 2; u++) if (protocols & (u ? JOIN_UDP : JOIN_TCP)) { if (r->kind == 1) upnp_remove(r, u, out); else pmp_map(r, u, in, 0, 0); }
}
#ifdef _WIN32
static DWORD WINAPI worker(void *x)
#else
static void *worker(void *x)
#endif
{
    Net net; uint16_t in = 0, out = 0; int protocols = 0, serial = 0, game = 0, ask = 0; uint32_t opened = 0; char what[48] = "";
    (void)x; look(&net);
    for (;;) {
        LOCK();
        int news = want.serial != serial; uint16_t next = want.port;
        serial = want.serial;
        int old = protocols; uint16_t old_in = in;
        if (news) { protocols = want.protocols; game = want.game; ask = want.ask; strcpy(what, want.what); in = next; }
        UNLOCK();
        if (news) {
            JoinInfo i; memset(&i, 0, sizeof i);
            if (out && (next != old_in || protocols != old)) { close_all(&net.r, old_in, out, old); out = 0; }
            if (next) {
                if (!net.r.kind) look(&net);
                if (!net.r.kind && net.r.me && !is_private(net.r.me)) net.pub = net.r.me;       /* no router in between */
                if (ask && !net.pub) net.pub = public_address();
                if (net.r.kind && !out) out = open_all(&net.r, next, next, protocols, what);
                if (net.r.kind == 1 && !out && net.gate) {          /* some routers refuse by UPnP what they allow by NAT-PMP */
                    Router p = net.r; p.kind = 2; p.ip = net.gate;
                    if ((out = open_all(&p, next, next, protocols, what)) != 0) net.r = p;
                }
                uint32_t pub = net.pub ? net.pub : is_private(net.routers) ? 0 : net.routers;
                int behind = net.routers && (is_private(net.routers) || (net.pub && net.routers != net.pub));
                opened = NOW();
                i.ip = pub; i.port = out ? out : next;
                i.state = behind || is_shared(net.r.me) ? JOIN_SHARED : !pub ? JOIN_NO_ANSWER : out ? JOIN_OPEN : JOIN_BY_HAND;
                if (pub) join_make(game, pub, i.port, i.code);
                note("join: %s", join_text(i.state));
            }
            LOCK(); if (want.serial == serial) info = i; done_serial = serial; UNLOCK();
        } else if (out && NOW() - opened > LEASE * 500u) {      /* half of the lease has passed */
            opened = NOW();
            if (!open_all(&net.r, in, out, protocols, what)) note("join: the router did not renew the port");
        }
        REST(50);
    }
    return 0;
}
static int begin(void) {
    if (!ready) {
#ifdef _WIN32
        WSADATA w; WSAStartup(0x202, &w); InitializeCriticalSection(&lock);
#else
        pthread_mutex_init(&lock, NULL);
#endif
        srand(NOW()); ready = 1;
    }
    if (!running) {
#ifdef _WIN32
        HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL); running = t != NULL; if (t) CloseHandle(t);
#else
        pthread_t t; running = !pthread_create(&t, NULL, worker, NULL); if (running) pthread_detach(t);
#endif
    }
    return running;
}
static void wish(int game, const char *what, uint16_t port, int protocols) {
    LOCK();
    want.serial++; want.port = port; want.game = game; want.ask = 0; want.protocols = protocols;
    int n = 0; for (; what && *what && n < 47; what++) if (isalnum((unsigned char)*what) || strchr(" .-_", *what)) want.what[n++] = *what;      /* goes into XML */
    want.what[n] = 0;
    memset(&info, 0, sizeof info); info.state = port ? JOIN_WORKING : JOIN_IDLE;
    UNLOCK();
}
void join_look(void) { begin(); }
void join_open(int game, const char *what, uint16_t port, int protocols) { if (begin()) wish(game, what, port, protocols); }
void join_ask(void) {
    if (!running) return;
    LOCK(); if (want.port) { want.serial++; want.ask = 1; memset(&info, 0, sizeof info); info.state = JOIN_WORKING; } UNLOCK();
}
void join_info(JoinInfo *i) { memset(i, 0, sizeof *i); if (!ready) return; LOCK(); *i = info; UNLOCK(); }
int join_wait(int ms, JoinInfo *i) {
    for (uint32_t t0 = NOW();; REST(20)) { join_info(i); if (i->state != JOIN_WORKING) return 1; if ((int)(NOW() - t0) >= ms) return 0; }
}
void join_close(void) {
    if (!running) return;
    LOCK(); int open = want.port != 0; UNLOCK();
    if (!open) return;
    wish(0, "", 0, 0);
    for (uint32_t t0 = NOW(); NOW() - t0 < 2000; REST(20)) { LOCK(); int over = done_serial == want.serial; UNLOCK(); if (over) break; }
}
void join_log(void (*f)(const char *)) { logger = f; }
const char *join_text(int s) {
    switch (s) {
    case JOIN_WORKING: return "Asking the router to open the game...";
    case JOIN_OPEN:    return "Your router opened the port. Friends can join with this code.";
    case JOIN_BY_HAND: return "The port is not open yet. Forward it to this PC on your router, then friends can join with this code.";
    case JOIN_SHARED:  return "Your internet connection is shared with other customers or behind a second router, so friends probably cannot reach this PC. Let someone else host.";
    case JOIN_NO_ANSWER: return "Your router did not open the port, so there is no code yet. Players on your own network can still join.";
    }
    return "";
}
