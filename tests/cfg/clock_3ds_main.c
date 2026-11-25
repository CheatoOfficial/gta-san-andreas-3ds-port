/* Full-range exactness, second/microsecond boundaries, and 32-bit timer wrap. */
#include <assert.h>
#include <stdio.h>
#include "hle_3ds_clock.h"

static void check(uint64_t ticks)
{
    const uint64_t ref = (ticks / HLE_3DS_CLOCK_HZ) * 1000000u +
        (ticks % HLE_3DS_CLOCK_HZ) * 1000000u / HLE_3DS_CLOCK_HZ;
    assert(hle_3ds_ticks_to_us(ticks) == ref);
}

int main(void)
{
    for (uint64_t t = 0; t < 1000000u; ++t) check(t);
    for (unsigned bit = 0; bit < 64; ++bit) {
        const uint64_t t = UINT64_C(1) << bit;
        check(t - 1); check(t); check(t + 1);
        check(UINT64_MAX - t); check(UINT64_MAX - t + 1);
    }
    uint64_t rng = UINT64_C(0xc781b94af30d265e);
    for (unsigned i = 0; i < 1000000u; ++i) {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        check(rng);
        const uint64_t sec = (rng / HLE_3DS_CLOCK_HZ) * HLE_3DS_CLOCK_HZ;
        check(sec); if (sec) check(sec - 1); check(sec + 1);
    }
    for (uint64_t us = UINT64_C(0xffffffff) - 1024; us < UINT64_C(0x100000000) + 1024; ++us) {
        const uint64_t t = us * HLE_3DS_CLOCK_HZ / 1000000u;
        check(t - 1); check(t); check(t + 1);
    }
    check(UINT64_MAX);
    puts("ARM11 clock exact across random full-range inputs and timer boundaries");
    return 0;
}
