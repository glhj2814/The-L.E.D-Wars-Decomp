/* Test of src/join.c without a router and without the internet: codes, and a pretend router on 127.0.0.1 (tests/join_test.py starts it).
   join_test codes | join_test SSDP_PORT PMP_PORT STUN_PORT [ask] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "join.h"
extern const char *join_test_ssdp, *join_test_gateway, *join_test_stun; extern int join_test_ssdp_port, join_test_pmp_port, join_test_stun_port;
static int bad; static void check(int ok, const char *what) { if (!ok) { bad++; printf("WRONG: %s\n", what); } }
static void line(const char *s) { printf("%s\n", s); }
static void codes(void) {
    static const char set[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; char c[JOIN_CODE], d[40]; uint32_t ip; uint16_t port; int i, k, n = 0, missed = 0; uint32_t r = 1;
    for (i = 0; i < 20000; i++) {
        uint32_t a; uint16_t p; r = r * 1103515245u + 12345u; a = r ^ r >> 13; r = r * 1103515245u + 12345u; p = (uint16_t)(r >> 8); if (!a || !p) continue;
        join_make(1, a, p, c); ip = 0; port = 0; if (join_read(1, c, &ip, &port) != JOIN_GOOD || ip != a || port != p) { check(0, "a code gives back its address and port"); break; }
        if (join_read(2, c, &ip, &port) != JOIN_OTHER_GAME) { check(0, "a code of another game is noticed"); break; }
        k = (int)(r >> 16) % 14; if (c[k] == '-') k--; { char was = c[k]; c[k] = set[(strchr(set, was) - set + 1 + (r >> 24) % 31) % 32]; n++; missed += join_read(1, c, &ip, &port) == JOIN_GOOD; }
    }
    printf("%d codes with one wrong character, %d not noticed\n", n, missed); check(n > 19000 && !missed, "one wrong character is noticed");
    join_make(1, 0x01020304, 47621, c); k = 0; for (i = 0; c[i]; i++) if (c[i] != '-') { d[k++] = ' '; d[k++] = (char)(c[i] >= 'A' ? c[i] + 32 : c[i]); } d[k] = 0; check(join_read(1, d, &ip, &port) == JOIN_GOOD && ip == 0x01020304 && port == 47621, "small letters and spaces");
    check(join_read(1, "192.168.1.20", &ip, &port) == JOIN_NO_CODE && join_read(1, "", &ip, &port) == JOIN_NO_CODE && join_read(1, "ABCD-EFGH-JKMNP", &ip, &port) == JOIN_NO_CODE, "an address and other texts are no codes");
}
int main(int n, char **a) {
    JoinInfo i; uint32_t ip = 0; uint16_t port = 0; setvbuf(stdout, NULL, _IONBF, 0);
    if (n < 3) { codes(); printf(bad ? "FAILED\n" : "codes: good\n"); return bad != 0; }
    join_test_ssdp = join_test_gateway = "127.0.0.1"; join_test_ssdp_port = atoi(a[1]); join_test_pmp_port = atoi(a[2]); join_test_stun = "127.0.0.1"; join_test_stun_port = n > 3 ? atoi(a[3]) : 9; join_log(line);
    join_info(&i); check(i.state == JOIN_IDLE, "idle before anything"); join_close();
    join_open(1, "The L.E.D. Wars", 47621, JOIN_TCP); check(join_wait(30000, &i), "an answer within 30 seconds"); printf("state %d port %u code %s\n", i.state, i.port, *i.code ? i.code : "none");
    if (n > 4) { check(i.state == JOIN_NO_ANSWER, "nobody but the router was asked so far"); printf("now asking\n"); join_ask(); check(join_wait(30000, &i), "an answer within 30 seconds"); printf("state %d port %u code %s\n", i.state, i.port, *i.code ? i.code : "none"); }     /* the host pressed the button */
    if (*i.code) check(join_read(1, i.code, &ip, &port) == JOIN_GOOD && ip == i.ip && port == i.port, "the code holds the address and port that the router gave");
    join_close(); join_info(&i); check(i.state == JOIN_IDLE, "idle after closing"); return bad != 0;
}
