#pragma once
#define LED_SIZE 394752
#define LED_PARTS 752
#define LED_LIMIT 40            /* with more parts changed it is another version or a damaged file */
/* d holds LED_SIZE bytes. How many of the LED_PARTS parts differ from version 1.15b, -1 if the file is laid out differently */
int led_changed(const unsigned char *d);
