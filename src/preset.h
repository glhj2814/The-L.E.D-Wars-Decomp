/* Graphics presets, shared by the game and the launcher. */
enum { P_AUTO, P_LOW, P_MEDIUM, P_HIGH, P_ULTRA, P_CUSTOM };
int preset_changed(int id);                         /* after g_set[id] changed: sets what the preset wants, or turns it to Custom. Bits: 1 art style, 2 frame rate, 4 smooth movement were changed. S_PRESET at the start */
void preset_why(char *o, int room);                 /* what Automatic picks on this PC and why */
const char *preset_help(void);                      /* the line below the setting */
const char *pc_specs(void);                         /* lines with the processor and the graphics cards, asked once and kept */
void hdr_look(int opengl);                          /* sets g_hdr_no; looks at the screen at most every two seconds */
int preset_hd(void);                                /* the program's own: has the HD art been made? */
