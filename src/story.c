/* The story of War of Attrition: one long tale in chapters that goes on from war to war. Which chapter comes next and what was done so far stands in large\STORY.TXT in the
   user folder; the chapters are in story_text.h. It branches: victory, defeat, a betrayed ally and the answers of the player lead to different chapters. HOW TO GO ON WITH THE STORY: add chapters and
   let an open end (NULL) point to them. Never change or remove an id that was published: players' progress is kept by it. Who stands at an open end goes on in his next war. */
#include "settings.h"
#include "tutorial.h"
typedef struct { const char *id, *title, *text, *won, *lost; int wars, cause; const char *to_won, *to_lost, *to_false, *ask, *a, *to_a, *b, *to_b; } Chapter;
/* wars: how many to win; two lost ones carry the story on as well. cause: which cause of war fits, -1: any (war.c). to_won, to_lost: the id of the chapter that follows; to_false: if an ally
   was sold out in this chapter, NULL: that makes no difference. ask, a, b: after a victory the player chooses between two ways, to_a and to_b. NULL: not written yet */
#include "story_text.h"
#define CHAPTERS (int)(sizeof g_chapter / sizeof *g_chapter)
static struct { char id[32], how[200], last[260], deed[160], way[8]; int won, lost, wars, wins, done, sold; }     /* way: how the chapter ended: won, lost, false, a, b, or ask while the player has not chosen */ g; static int g_on, g_over;     /* g_on: 1 the way of the mercenary, 2 that of the zealot, 3 of the country, 4 of the company, 5 of the rebels; each has its own file */
#define FILE_ (g_on == 2 ? "STORYZ.TXT" : g_on == 3 ? "STORYC.TXT" : g_on == 4 ? "STORYF.TXT" : g_on == 5 ? "STORYR.TXT" : "STORY.TXT")
static FILE *file(const char *how) { char p[MAX_PATH]; _snprintf(p, MAX_PATH - 1, "%s\\large", user_dir()); p[MAX_PATH - 1] = 0; CreateDirectoryA(p, NULL); _snprintf(p, MAX_PATH - 1, "%s\\large\\%s", user_dir(), FILE_); p[MAX_PATH - 1] = 0; return fopen(p, how); }
static int now(void) { int i; for (i = 0; i < CHAPTERS; i++) if (!strcmp(g_chapter[i].id, g.id)) return i; return -1; }
static void save(void) {
    FILE *f = file("w"); if (!f) { LOG("story: cannot save it"); return; } fprintf(f, "chapter=%s\nwon=%d\nlost=%d\nwars=%d\nwins=%d\ndone=%d\nhow=%s\nlast=%s\ndeed=%s\nway=%s\nsold=%d\n", g.id, g.won, g.lost, g.wars, g.wins, g.done, g.how, g.last, g.deed, g.way, g.sold); fclose(f);
}
static void field(const char *l, const char *key, char *to, int size) { int n = (int)strlen(key); if (!strncmp(l, key, n) && l[n] == '=') { _snprintf(to, size - 1, "%s", l + n + 1); to[size - 1] = 0; } }
static void number(const char *l, const char *key, int *to) { int n = (int)strlen(key); if (!strncmp(l, key, n) && l[n] == '=') *to = min(max(atoi(l + n + 1), 0), 99999); }
static int find(const char *id) { int i; for (i = 0; id && i < CHAPTERS; i++) if (!strcmp(g_chapter[i].id, id)) return i; return -1; }
static void onward(void) {                            /* to the chapter that follows, if this version of the game has it */
    int i = now(), k; const Chapter *c; if (!g.done || i < 0) return; c = &g_chapter[i]; k = find(!strcmp(g.way, "lost") ? c->to_lost : !strcmp(g.way, "false") ? c->to_false : !strcmp(g.way, "a") ? c->to_a : !strcmp(g.way, "b") ? c->to_b : !strcmp(g.way, "won") ? c->to_won : NULL); if (k < 0) return;
    strcpy(g.id, g_chapter[k].id); g.won = g.lost = g.done = g.sold = 0; LOG("story: by \"%s\" to chapter %s, %s", g.way, g.id, g_chapter[k].title); g.way[0] = 0; save();
}
void story_begin(int on) {
    char l[400]; FILE *f; g_on = on; g_over = 0; if (!on) return; memset(&g, 0, sizeof g); if ((f = file("r")) != NULL) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; field(l, "chapter", g.id, sizeof g.id); field(l, "how", g.how, sizeof g.how); field(l, "last", g.last, sizeof g.last); field(l, "deed", g.deed, sizeof g.deed); field(l, "way", g.way, sizeof g.way); number(l, "sold", &g.sold); number(l, "won", &g.won); number(l, "lost", &g.lost); number(l, "wars", &g.wars); number(l, "wins", &g.wins); number(l, "done", &g.done); } fclose(f); }
    if (!g.id[0]) { strcpy(g.id, g_on == 2 ? "oath" : g_on == 3 ? "flag" : g_on == 4 ? "ladder" : g_on == 5 ? "spark" : g_chapter[0].id); save(); } if (now() < 0) LOG("story: chapter \"%s\" comes from a newer version", g.id); onward(); LOG("story: chapter %s, %d won and %d lost in it, %d wars in all", g.id, g.won, g.lost, g.wars);
}
int story_cause(void) { int i = now(); return !g_on || g.done || i < 0 ? -1 : g_chapter[i].cause; }
void story_deed(const char *s) { if (!g_on) return; _snprintf(g.deed, sizeof g.deed - 1, "%s", s); g.deed[sizeof g.deed - 1] = 0; }     /* something of this war to be remembered; saved with its end */
void story_sold(void) { if (g_on) g.sold++; }         /* an ally was betrayed */
void story_end(int won, const char *war) {            /* once at the end of a war */
    int i = now(), p, n = 0, m = (int)M32(0x4585b4); if (g_netwar || !g_on || g_over++) return; g.wars++; g.wins += won; if (won) g.won++; else g.lost++;
    _snprintf(g.last, sizeof g.last - 1, "%s: you have %s against ", war[0] ? war : "The last war", won ? "won" : "lost"); for (p = 0; p < 4; p++) if (p != m && M16(0x477288 + p * 0x8e + 0x8c) && !(M16(0x477288 + m * 0x8e + 0x8a) >> p & 1) && strlen(g.last) < 200) { if (n++) strcat(g.last, ", "); strcat(g.last, army_name(p)); } if (!n) _snprintf(g.last, sizeof g.last - 1, "%s: your alliance has won", war[0] ? war : "The last war"); strcat(g.last, ".");
    if (i >= 0 && !g.done && (g.won >= g_chapter[i].wars || g.lost >= 2)) { const Chapter *c = &g_chapter[i]; int w = g.won >= c->wars; g.done = 1; strcpy(g.way, g.sold && c->to_false ? "false" : !w ? "lost" : c->ask ? "ask" : "won"); _snprintf(g.how, sizeof g.how - 1, "%s", g.won >= g_chapter[i].wars ? g_chapter[i].won : g_chapter[i].lost); g.how[sizeof g.how - 1] = 0; }
    LOG("story: %s %s", g.last, g.done ? "The chapter is over" : "The chapter goes on"); save();
}
int story_page(int x, int y, int click) {             /* 0: stay, 1: next page, 2: straight to war */
    int i = now(), r = 0, w = 520, h = 262, ask; const Chapter *c; char b[200]; const char *s; if (i < 0) return 1; c = &g_chapter[i]; ask = g.done && !strcmp(g.way, "ask") && c->ask;
    ui_begin(x, y, w, h); ui_text(x + 28, y + 16, 1, c->title); sprintf(b, "%d %s, %d won", g.wars, g.wars == 1 ? "war" : "wars", g.wins); if (g.wars) ui_text(x + 492 - ui_width(b), y + 16, 4, b);
    if (ask) {                                        /* the player's choice: the story goes on with it at once */
        int k = 0; ui_flow(x + 28, y + 38, 464, g.how); ui_flow(x + 28, y + 92, 464, c->ask); if (ui_button(x + 28, y + 150, ui_width(c->a) + 20, c->a) && click) k = 1; if (ui_button(x + 28, y + 182, ui_width(c->b) + 20, c->b) && click) k = 2; ui_end(); if (k) { strcpy(g.way, k == 1 ? "a" : "b"); _snprintf(g.deed, sizeof g.deed - 1, "Your choice: %s.", k == 1 ? c->a : c->b); g.how[0] = g.last[0] = 0; save(); onward(); } return 0;
    }
    ui_flow(x + 28, y + 38, 464, g.done ? "This part of the story is told, and the next one has not been written yet. Until then the wars in the valley go on." : c->text); if (g.how[0]) ui_flow(x + 28, y + 110, 464, g.how); if (g.last[0]) ui_flow(x + 28, y + 150, 464, g.last); if (g.deed[0]) ui_flow(x + 28, y + 184, 464, g.deed);
    s = "Next"; if (ui_button(x + 28, y + h - 36, ui_width(s) + 20, s) && click) r = 1; s = "To war"; if (ui_button(x + 108, y + h - 36, ui_width(s) + 20, s) && click) r = 2; ui_end(); return r;
}
