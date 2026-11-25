/* Independent, synthetic regression for the public PS-ADPCM block decoder. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "spu2_lite.h"

static uint32_t state = 0xc7358d21u;
static uint32_t random32(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

/* Floor division describes the arithmetic right shifts used by the decoder,
 * without relying on the oracle's compiler to shift negative integers. */
static int32_t floor_div(int64_t value, int32_t divisor)
{
    return (int32_t)(value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor));
}

static void reference(const uint8_t *src, int16_t *dst, int32_t *h1, int32_t *h2)
{
    static const int16_t coeff[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    unsigned shift = src[0] & 15u, filter = src[0] >> 4;
    int32_t old = *h1, older = *h2;
    if (shift > 12) shift = 9;
    if (filter > 4) filter = 0;
    for (unsigned i = 0; i < 28; ++i) {
        unsigned nibble = (src[2 + i / 2] >> (4 * (i % 2))) & 15u;
        int32_t signed_nibble = nibble < 8 ? (int32_t)nibble : (int32_t)nibble - 16;
        int32_t sample = floor_div((int64_t)signed_nibble * 4096, 1 << shift);
        sample += floor_div((int64_t)old * coeff[filter][0] +
                            (int64_t)older * coeff[filter][1] + 32, 64);
        if (sample > 32767) sample = 32767;
        if (sample < -32768) sample = -32768;
        dst[i] = (int16_t)sample;
        older = old;
        old = sample;
    }
    *h1 = old;
    *h2 = older;
}

static void check_disjoint(const uint8_t block[16], int32_t h1, int32_t h2)
{
    uint8_t before[16];
    int16_t expected[28], actual[28];
    int32_t a = h1, b = h2;
    memcpy(before, block, sizeof before);
    reference(block, expected, &h1, &h2);
    spu2_adpcm_block(block, actual, &a, &b);
    assert(memcmp(expected, actual, sizeof expected) == 0);
    assert(h1 == a && h2 == b);
    assert(memcmp(block, before, sizeof before) == 0);
}

static void check_overlap(unsigned header, unsigned src_offset, unsigned dst_offset)
{
    /* int16_t storage ensures destination alignment; byte access may alias it. */
    int16_t expected[64], actual[64];
    uint8_t *e = (uint8_t *)expected, *a = (uint8_t *)actual;
    int32_t eh1 = 17345, eh2 = -23456, ah1 = eh1, ah2 = eh2;
    for (unsigned i = 0; i < sizeof expected; ++i) e[i] = (uint8_t)random32();
    e[src_offset] = (uint8_t)header;
    memcpy(actual, expected, sizeof expected);
    reference(e + src_offset, (int16_t *)(e + dst_offset), &eh1, &eh2);
    spu2_adpcm_block(a + src_offset, (int16_t *)(a + dst_offset), &ah1, &ah2);
    assert(memcmp(expected, actual, sizeof expected) == 0);
    assert(eh1 == ah1 && eh2 == ah2);
}

static void check_history_alias(unsigned header, int shared, int source_alias)
{
    /* The histories are real int32_t objects; source may inspect their bytes. */
    int32_t expected_src[4], actual_src[4];
    uint8_t *e = (uint8_t *)expected_src, *a = (uint8_t *)actual_src;
    int16_t expected[28], actual[28];
    int32_t eh1 = 17345, eh2 = -23456, ah1 = eh1, ah2 = eh2;
    for (unsigned i = 0; i < sizeof expected_src; ++i) e[i] = (uint8_t)random32();
    expected_src[1] = eh1;
    expected_src[2] = eh2;
    e[0] = (uint8_t)header;
    memcpy(actual_src, expected_src, sizeof expected_src);
    int32_t *ep = source_alias ? &expected_src[1] : &eh1;
    int32_t *ap = source_alias ? &actual_src[1] : &ah1;
    int32_t *eq = shared ? ep : (source_alias ? &expected_src[2] : &eh2);
    int32_t *aq = shared ? ap : (source_alias ? &actual_src[2] : &ah2);
    reference(e, expected, ep, eq);
    spu2_adpcm_block(a, actual, ap, aq);
    assert(memcmp(expected, actual, sizeof expected) == 0);
    assert(memcmp(expected_src, actual_src, sizeof expected_src) == 0);
    assert(eh1 == ah1 && eh2 == ah2);
}

int main(void)
{
    static const int32_t histories[] = {0, 1, -1, 32767, -32768, 32766, -32767,
                                         65536, -65536, 1000000, -1000000};
    /* Both overlap directions, exact overlap, disjoint and just-touching ranges. */
    static const unsigned offsets[][2] = {{64, 8}, {64, 10}, {64, 64}, {40, 32},
                                           {16, 30}, {16, 32}, {16, 34}, {0, 64}};
    uint8_t block[16];
    for (unsigned header = 0; header < 256; ++header) {
        block[0] = (uint8_t)header;
        for (unsigned i = 1; i < sizeof block; ++i) block[i] = (uint8_t)random32();
        for (unsigned i = 0; i < sizeof histories / sizeof histories[0]; ++i)
            for (unsigned j = 0; j < sizeof histories / sizeof histories[0]; ++j)
                check_disjoint(block, histories[i], histories[j]);
        for (unsigned i = 0; i < sizeof offsets / sizeof offsets[0]; ++i)
            check_overlap(header, offsets[i][0], offsets[i][1]);
        for (int shared = 0; shared <= 1; ++shared)
            for (int source_alias = 0; source_alias <= 1; ++source_alias)
                check_history_alias(header, shared, source_alias);
    }
    for (unsigned trial = 0; trial < 100000; ++trial) {
        for (unsigned i = 0; i < sizeof block; ++i) block[i] = (uint8_t)random32();
        int32_t h1 = (int32_t)(random32() & 65535u) - 32768;
        int32_t h2 = (int32_t)(random32() & 65535u) - 32768;
        check_disjoint(block, h1, h2);
    }
    puts("ADPCM: 130976 disjoint cases, 2048 overlap cases, 1024 history alias cases");
    return 0;
}
