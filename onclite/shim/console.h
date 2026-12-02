#pragma once
#include <stdint.h>

/*
 * Redmi 7 (onclite): LK's splash at 0x90001000, 720x1520. LK leaves it 24 bpp;
 * shim_main() switches MDP pipe RGB0 to a8r8g8b8 (onclite test4) before any drawing,
 * so from then on it is 32 bpp, 2880 bytes per line, as XNU's fbcon expects.
 */
#define FB_BASE		0x90001000UL
#define FB_W		720
#define FB_H		1520
#define FB_STRIDE	(FB_W * 4)

#define RED	0xffff0000U
#define BLUE	0xff0000a0U
#define WHITE	0xffffffffU
#define YELLOW	0xffffff00U
#define GREEN	0xff00ff00U
#define BLACK	0xff000000U

extern volatile uint32_t *con_fb;

void con_clear(uint32_t bg);
void con_skip(void);
void con_str(const char *label, const char *s);
void con_hex(const char *label, uint64_t v);
/* label, then "a=xxxxxxxx b=xxxxxxxx" style pairs of 32-bit values */
void con_hex2(const char *label, const char *a, uint32_t va, const char *b, uint32_t vb);
