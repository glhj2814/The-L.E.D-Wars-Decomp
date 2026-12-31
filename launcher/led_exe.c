/* Is this LED.exe version 1.15b, as far as the build needs it? The same rules as tools/led_exe.py, which says more about them. */
#include "led_exe.h"
#include "led_parts.h"
#include <string.h>
typedef char all_parts_are_there[sizeof g_led_parts / 4 == LED_PARTS + 1 ? 1 : -1];
#define HEAD 0x400
static unsigned crc(unsigned c, const unsigned char *p, int n) { int k; c = ~c; while (n--) { c ^= *p++; for (k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1))); } return ~c; }
static unsigned layout(const unsigned char *d) {
    static const unsigned char zero[4]; unsigned c, pe = d[60] | d[61] << 8 | d[62] << 16 | (unsigned)d[63] << 24;
    if (d[0] != 'M' || d[1] != 'Z' || pe < 64 || pe > HEAD - 300 || memcmp(d + pe, "PE\0\0", 4)) return 0;
    c = crc(0, d + pe + 6, 2); c = crc(c, d + pe + 20, 2); c = crc(c, d + pe + 24, 64); c = crc(c, zero, 4); return crc(c, d + pe + 92, HEAD - pe - 92);
}
int led_changed(const unsigned char *d, int *code) {
    int i, n = 0; *code = 0; if (layout(d) != g_led_parts[0]) return -1;
    for (i = 0; i < LED_PARTS; i++) {
        int at = HEAD + 512 * i; unsigned c = crc(0, d + at, 512);
        if (c == g_led_parts[i + 1] || at == 0x24000 && c == 0xd16a1f8au) continue;      /* the second is the official patch's */
        n++; *code += at < 0x52200 || at >= 0x57c00;
    }
    return n;
}
