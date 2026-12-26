/* Network play. src/net.c stands in for the DirectPlay library; src/net_test.c drives scripted two-copy tests. */
#ifndef NET_H
#define NET_H
#include "host.h"
u32 net_dplay_create(Cpu *c, u32 *a), net_dplay_enumerate(Cpu *c, u32 *a);     /* dplayx.dll #1 and #2 */
/* test aids, only active in scripted runs */
void nettest_lobby(void);                            /* the lobby was opened */
void nettest_tick(u32 tick);                         /* our orders for this tick were just sent */
int nettest_ask(void);                               /* show the real address window and fill it in */
int nettest_evil(u8 *m, int n);                      /* LEDWARS_NETEVIL: damage an outgoing message */
#endif
