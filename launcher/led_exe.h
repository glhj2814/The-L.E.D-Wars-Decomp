#pragma once
#define LED_SIZE 394752
#define LED_OLD 392704          /* the game as sold, and 1.14b */
#define LED_PARTS 752
#define LED_LIMIT 40            /* with more parts changed it is another version or a damaged file */
#define LED_KEPT L"ledwars-original.dat"       /* the copy the game was built from (tools/build_game.py) */
/* d holds LED_SIZE bytes. How many of the LED_PARTS parts differ from version 1.15b, -1 if the file is laid out differently.
   *code: how many of them are not just texts and numbers; that is what LED_LIMIT is for */
int led_changed(const unsigned char *d, int *code);
