/* Orders of people in a war of this mode over the network: people.c */
enum { TO_PACT = 1, TO_PLAN, TO_DUTY, TO_HIRE, TO_INTEL, TO_SPY, TO_SUIT, TO_FORT, TO_TOWER, TO_RND, TO_RANK, TO_LEAD, TO_KILL, TO_SUB };
int war_send(int page, int what, int q); int war_send_at(int page, int what, int how, int object, int q); int war_as(int p); void *war_of(int p, void *at); void war_mine(void *at, u32 n, int rule); int war_acting(void); int war_elsewhere(void); void war_each(void (*f)(void));
int war_out(void); void war_back(int token); int war_view(int *x, int *y); int war_seen(int p, int x, int y); void war_people_new(void); void war_people(void); void war_people_sum(void);
#define OF(p, v) (*(int *)war_of(p, &(v)))            /* a number that every person has for himself */
#define MINE(v) war_mine(&(v), sizeof(v), 1)
#define VIEW(v) war_mine(&(v), sizeof(v), 0)
void pact_mine(void); void plan_mine(void); void duty_mine(void); void hire_mine(void); void rnd_mine(void); void ai_mine(void); void claim_mine(void); void sub_mine(void);
void assassin_do(void); void sub_do(int s); void sub_frame(void); int ai_helps_of(int p); void rts_storm(int p, int unit, int house);
