/* Independent CPP wire decoder. Protocol references are in docs/3DS_CPP.md. */
#ifndef HLE_3DS_CPP_PROTOCOL_H
#define HLE_3DS_CPP_PROTOCOL_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
typedef struct { unsigned x, y; float sx, sy; } HleCppCalibration;
typedef struct { int16_t x, y; uint8_t buttons, battery; } HleCppInput;
static inline uint8_t hle_cpp_crc(const uint8_t *p, size_t n)
{
    uint8_t c = 0;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (unsigned b = 0; b < 8; ++b) c = (uint8_t)((c << 1) ^ ((c & 128) ? 7 : 0));
    }
    return c;
}
/* Copy one wrapped IR packet, checking its framing and CRC before exposing payload. */
static inline size_t hle_cpp_packet(const volatile uint8_t *ring, size_t cap,
                                   size_t off, size_t size, uint8_t *out, size_t limit)
{
    if (!ring || !out || cap < 4 || off >= cap || size < 4 || size > cap) return 0;
    uint8_t c = 0, h[4];
    for (size_t i = 0; i < size; ++i) {
        uint8_t v = ring[(off + i) % cap];
        if (i < 4) h[i] = v;
        c ^= v;
        for (unsigned b = 0; b < 8; ++b) c = (uint8_t)((c << 1) ^ ((c & 128) ? 7 : 0));
    }
    size_t header = (h[2] & 0x40) ? 4 : 3;
    size_t len = h[2] & 0x3f;
    if (header == 4) len = (len << 8) | h[3];
    if (h[0] != 0xa5 || c || len > limit || header + len + 1 != size) return 0;
    for (size_t i = 0; i < len; ++i) out[i] = ring[(off + header + i) % cap];
    return len;
}
static inline int hle_cpp_calibration(const uint8_t *p, size_t n, HleCppCalibration *out)
{
    if (!p || !out || n != 69 || p[0] != 0x11 || p[3] != 64 || p[4]) return 0;
    for (unsigned i = 5; i + 16 <= n; i += 16) {
        const uint8_t *r = p + i;
        if (hle_cpp_crc(r, 15) != r[15]) continue;
        HleCppCalibration t = {r[1] | ((r[2] & 15u) << 8), (r[2] >> 4) | (r[3] << 4), 0, 0};
        memcpy(&t.sx, r + 4, 4); memcpy(&t.sy, r + 8, 4);
        if (t.x < 256 || t.x > 3839 || t.y < 256 || t.y > 3839 ||
            !isfinite(t.sx) || !isfinite(t.sy) || t.sx < .1f || t.sy < .1f || t.sx > 16 || t.sy > 16) continue;
        *out = t;
        return 1;
    }
    return 0;
}
static inline int16_t hle_cpp_axis(int raw, unsigned center, float scale)
{
    float v = (raw - (int)center) * (scale / 8.0f);
    return (int16_t)(v < -156 ? -156 : v > 156 ? 156 : v);
}
static inline int hle_cpp_input(const uint8_t *p, size_t n, const HleCppCalibration *cal, HleCppInput *out)
{
    if (!p || !cal || !out || n != 6 || p[0] != 0x10) return 0;
    out->x = hle_cpp_axis(p[1] | ((p[2] & 15) << 8), cal->x, cal->sx);
    out->y = hle_cpp_axis((p[2] >> 4) | (p[3] << 4), cal->y, cal->sy);
    out->buttons = (uint8_t)(~p[4] & 0xe0); /* active-low ZL, ZR, R */
    out->battery = p[4] & 31;
    return 1;
}
#endif
