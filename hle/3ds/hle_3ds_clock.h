/* Exact ARM11 system-tick conversion without runtime 64-bit division. */
#ifndef HLE_3DS_CLOCK_H
#define HLE_3DS_CLOCK_H
#include <stdint.h>

#define HLE_3DS_CLOCK_HZ 268111856u

static inline uint64_t hle_3ds_mul_high(uint64_t a, uint64_t b)
{
    const uint64_t ll = (uint64_t)(uint32_t)a * (uint32_t)b;
    const uint64_t lh = (uint64_t)(uint32_t)a * (b >> 32);
    const uint64_t hl = (a >> 32) * (uint32_t)b;
    const uint64_t middle = (ll >> 32) + (uint32_t)lh + (uint32_t)hl;
    return (a >> 32) * (b >> 32) + (lh >> 32) + (hl >> 32) + (middle >> 32);
}

static inline uint64_t hle_3ds_ticks_to_us(uint64_t ticks)
{
    /* M = floor(2^64 * 1000000 / Hz), evaluated at compile time without
       requiring a 128-bit type on ARM11. The high product underestimates
       floor(ticks * 1000000 / Hz) by at most one for any uint64_t input.
       Its remainder is below 2*Hz (<2^32), so unsigned 32-bit arithmetic
       recovers it exactly even when either full product would overflow. */
    const uint64_t m = (UINT64_MAX / HLE_3DS_CLOCK_HZ) * 1000000u +
        ((UINT64_MAX % HLE_3DS_CLOCK_HZ + 1u) * 1000000u) / HLE_3DS_CLOCK_HZ;
    const uint64_t q = hle_3ds_mul_high(ticks, m);
    const uint32_t remainder = (uint32_t)ticks * 1000000u - (uint32_t)q * HLE_3DS_CLOCK_HZ;
    return q + (remainder >= HLE_3DS_CLOCK_HZ);
}
#endif
