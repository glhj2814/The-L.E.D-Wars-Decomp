/* The banners of the armies: banner.c. 0 to 4: a country under each form of rule, 5: company, 6: mercenaries, 7: zealots, 8: state company, 9: rebels, 10: the Assassins Guild */
#ifndef BANNER_H_
#define BANNER_H_
#define BANNER_W 150
#define BANNER_H 220
#define BANNER_S 3                                    /* pixels per unit */
#define BANNERS 11
void banner_draw(int which, unsigned char *rgba);
#endif
