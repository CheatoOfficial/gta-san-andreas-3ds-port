/* ported from RESA-3DS (hle/3ds, Epic0522, PS2RC License v1.2) - touch L3/R3 and camera pad on the bottom screen. */
#ifndef SA_TOUCH_H
#define SA_TOUCH_H
#include <stdint.h>
uint16_t sa_touch_update(int held, int x, int y, uint64_t ms, uint8_t sticks[4]);
int sa_touch_visible(void);
#endif
