/* Join codes for a game that one player hosts. Plain C, Windows (and Linux, for the tests), knows nothing about the game.

   The host's code holds the public address and port, so no server of ours is needed. The port is opened on the router by itself where
   the router allows it (UPnP or NAT-PMP) and closed again at the end.

       host:   join_look();                               early, e.g. when the multiplayer menu opens; optional
               join_open(2, "My Game", 47650, JOIN_TCP);    once the game listens on that port
               join_wait(4000, &i);  show i.code and, unless i.state is JOIN_OPEN, join_text(i.state)
               if i.state is JOIN_NO_ANSWER and the player agrees: join_ask(), then join_wait again
               join_close();                              when the game ends
       guest:  join_read(2, text, &ip, &port): JOIN_GOOD, connect there; JOIN_NO_CODE, treat the text as an ordinary address

   game: a number from 0 to 15, so that a code of another game is noticed. 1 The L.E.D. Wars, 2 Lords of Magic, 3 Zax.
   Tell the player that a code gives away the host's internet address: it is that address in another spelling. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { JOIN_TCP = 1, JOIN_UDP = 2 };
enum {
    JOIN_IDLE,          /* no game is open */
    JOIN_WORKING,       /* still looking */
    JOIN_OPEN,          /* the router opened the port: the code works */
    JOIN_BY_HAND,       /* the port is not open yet: the code works once it is forwarded by hand on the router */
    JOIN_SHARED,        /* the provider shares one address between customers: this PC cannot host over the internet */
    JOIN_NO_ANSWER      /* the router does not open ports and does not say the public address: no code, see join_ask */
};
enum { JOIN_NO_CODE, JOIN_GOOD, JOIN_TYPO, JOIN_OTHER_GAME };       /* what join_read says */
#define JOIN_CODE 15    /* "ABCD-EFGH-JKMN" and the end */

typedef struct {
    int state;
    char code[JOIN_CODE];       /* empty while there is none */
    uint32_t ip;                /* public address, 1.2.3.4 is 0x01020304 */
    uint16_t port;              /* public port; it can differ from the game's own */
} JoinInfo;

void join_look(void);
void join_open(int game, const char *what, uint16_t port, int protocols);
void join_ask(void);                        /* asks a public server (Google's, else Cloudflare's STUN) for the public address. It tells that
                                               server the address, so ask the player first. The code then still needs the port forwarded by hand */
void join_info(JoinInfo *i);
int  join_wait(int ms, JoinInfo *i);        /* waits until it is known, at most ms; 0: still working */
void join_close(void);                      /* takes the port back; waits for the router up to 2 seconds */
const char *join_text(int state);           /* one English sentence for the player */

void join_make(int game, uint32_t ip, uint16_t port, char code[JOIN_CODE]);
int  join_read(int game, const char *text, uint32_t *ip, uint16_t *port);       /* case, spaces and dashes do not matter; O is 0, I and L are 1 */

void join_log(void (*f)(const char *line)); /* optional; addresses are not written to it */
#ifdef __cplusplus
}
#endif
