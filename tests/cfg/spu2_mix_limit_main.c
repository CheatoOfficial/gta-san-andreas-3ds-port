/* spu2_lite mix_limit (the 3DS audio_voices key, the PSP's voice limit): with N or fewer sounding voices the mix is
 * bit-identical to mixing every voice; with more, every IOP-visible voice state (ENVX, NAX, ENDX) stays identical and
 * the output differs only by the quietest voices. Synthetic looping ADPCM, no game data. Also prints the mix time. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "spu2_lite.h"

#define BLOCKS_PER_VOICE 64u
#define REGION 0x10000u

static uint32_t rng = 12345u;
static uint32_t rnd(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

static void fill_ram(uint8_t *ram)
{
    for (unsigned v = 0; v < SPU2_VOICES; ++v) {
        uint8_t *b = ram + REGION + v * BLOCKS_PER_VOICE * 16u;
        for (unsigned k = 0; k < BLOCKS_PER_VOICE; ++k, b += 16) {
            b[0] = (uint8_t)((rnd() % 5u) << 4 | (rnd() % 10u));        /* filter 0-4, shift 0-9 */
            b[1] = k == 0 ? 4u : k == BLOCKS_PER_VOICE - 1u ? 3u : 0u;   /* loop start / loop end + repeat */
            for (int i = 2; i < 16; ++i) b[i] = (uint8_t)rnd();
        }
    }
}

static void start(Spu2 *s, uint8_t *ram, unsigned voices, unsigned loud, uint32_t limit)
{
    spu2_init(s, ram);
    s->mix_limit = limit;
    for (unsigned v = 0; v < voices; ++v) {
        const uint16_t vol = v < loud ? 0x3FFFu : 0x0040u;
        spu2_set_param(s, v, 0, vol);
        spu2_set_param(s, v, 1, vol);
        spu2_set_param(s, v, 2, (uint16_t)(0x0800u + (v * 0x97u) % 0x1800u));
        spu2_set_param(s, v, 3, 0x000Fu);          /* fast attack, sustain level max */
        spu2_set_param(s, v, 4, 0x1FC0u);          /* slow sustain */
        spu2_set_addr(s, v, 0, REGION + v * BLOCKS_PER_VOICE * 16u);
    }
    uint32_t m0 = 0, m1 = 0;
    for (unsigned v = 0; v < voices; ++v) { if (v < 24u) m0 |= 1u << v; else m1 |= 1u << (v - 24u); }
    if (m0) spu2_key_on(s, 0, m0);
    if (m1) spu2_key_on(s, 1, m1);
}

static double run(unsigned voices, unsigned loud, uint32_t limit, int expect_identical, uint8_t *ram)
{
    static Spu2 a, b;
    start(&a, ram, voices, loud, 0);
    start(&b, ram, voices, loud, limit);
    static int16_t oa[SPU2_BLOCK_FRAMES * 2], ob[SPU2_BLOCK_FRAMES * 2];
    double ea = 0, ed = 0;
    for (unsigned blk = 0; blk < 48000u / SPU2_BLOCK_FRAMES * 2u; ++blk) {
        spu2_render48(&a, oa, SPU2_BLOCK_FRAMES);
        spu2_render48(&b, ob, SPU2_BLOCK_FRAMES);
        for (unsigned v = 0; v < SPU2_VOICES; ++v) {
            assert(spu2_get_envx(&a, v) == spu2_get_envx(&b, v));
            assert(spu2_get_nax(&a, v) == spu2_get_nax(&b, v));
        }
        assert(a.endx == b.endx);
        for (unsigned i = 0; i < SPU2_BLOCK_FRAMES * 2u; ++i) {
            if (expect_identical) assert(oa[i] == ob[i]);
            ea += (double)oa[i] * oa[i];
            ed += (double)(oa[i] - ob[i]) * (oa[i] - ob[i]);
        }
    }
    assert(spu2_sounding(&a) == voices);
    /* timing: 10 s of audio per mixer, each on its own (clock() is coarse) */
    double t[2];
    for (int k = 0; k < 2; ++k) {
        start(&a, ram, voices, loud, k ? limit : 0);
        const clock_t c0 = clock();
        for (unsigned blk = 0; blk < 480000u / SPU2_BLOCK_FRAMES; ++blk) spu2_render48(&a, oa, SPU2_BLOCK_FRAMES);
        t[k] = (double)(clock() - c0);
    }
    printf("%u voices (%u loud), limit %u: error/signal energy %.6f, mix time %.0f%% of mixing every voice\n", voices,
           loud, limit, ea > 0 ? ed / ea : 0.0, t[0] > 0 ? 100.0 * t[1] / t[0] : 100.0);
    return ea > 0 ? ed / ea : 0.0;
}

int main(void)
{
    uint8_t *ram = calloc(1, SPU2_RAM_SIZE);
    assert(ram);
    fill_ram(ram);
    run(20, 20, 24, 1, ram);                       /* under the limit: bit-identical */
    run(24, 24, 24, 1, ram);                       /* at the limit: bit-identical */
    const double err = run(40, 24, 24, 0, ram);    /* 16 quiet voices beyond the limit: state identical, tiny error */
    assert(err < 0.01);
    run(48, 48, 24, 0, ram);                       /* every voice loud: state identical (output may differ) */
    free(ram);
    puts("spu2 mix_limit: voice state identical, output identical under the limit");
    return 0;
}
