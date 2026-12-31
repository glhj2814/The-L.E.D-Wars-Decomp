/* Network play. src/net.c stands in for the DirectPlay library; src/net_test.c drives scripted two-copy tests. */
#ifndef NET_H
#define NET_H
#include "host.h"
u32 net_dplay_create(Cpu *c, u32 *a), net_dplay_enumerate(Cpu *c, u32 *a);     /* dplayx.dll #1 and #2 */
void net_orders_whole(void);                          /* gives the orders of this step their upper bits back */
int net_war_choice(void *lobby, char *name);          /* the host chooses a War of Attrition: the name of its map, 28 bytes; 0: none */
/* src/invite.c: the port on the router and the code for friends */
#define INVITE_GAME 1                                /* our number in join codes */
void invite_host(void *lobby, int port); int invite_message(void *dialog, unsigned m, uintptr_t w); void invite_end(void);
/* test aids, only active in scripted runs */
void nettest_lobby(void);                            /* the lobby was opened */
void nettest_tick(u32 tick);                         /* our orders for this tick were just sent */
void nettest_window(const char *title);               /* takes a picture of this dialog and presses OK */
int nettest_ask(void);                               /* show the real address window and fill it in */
int nettest_evil(u8 *m, int n);                      /* LEDWARS_NETEVIL: damage an outgoing message */
#endif
