/* Independent rank oracle for voice selection: equal scores keep the lower
   voice index, stopped voices are excluded, and zero-envelope attacks count. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "spu2_lite.c"

static uint32_t rng = 0x6d285bf1u;
static uint32_t next(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint32_t score(const Spu2Voice *v)
{
    const int32_t l = v->vl.value, r = v->vr.value;
    return (uint32_t)v->env * (uint32_t)((l < 0 ? -l : l) + (r < 0 ? -r : r));
}
int main(void)
{
    Spu2 s;
    uint8_t quiet[SPU2_VOICES];
    for (unsigned trial = 0; trial < 1024; ++trial) {
        memset(&s, 0, sizeof s);
        for (unsigned i = 0; i < SPU2_VOICES; ++i) {
            s.v[i].phase = next() % 5;
            s.v[i].env = trial & 1u ? (int32_t)(next() & 0x7fffu) : 0;
            s.v[i].vl.value = (int16_t)next();
            s.v[i].vr.value = (int16_t)next();
        }
        for (unsigned limit = 0; limit <= SPU2_VOICES; ++limit) {
            s.mix_limit = limit;
            memset(quiet, 0xcc, sizeof quiet);
            select_quiet(&s, quiet);
            for (unsigned i = 0; i < SPU2_VOICES; ++i) {
                unsigned rank = 0;
                if (s.v[i].phase >= SPU2_ENV_STOPPED) { assert(!quiet[i]); continue; }
                for (unsigned j = 0; j < SPU2_VOICES; ++j)
                    if (s.v[j].phase < SPU2_ENV_STOPPED &&
                        (score(&s.v[j]) > score(&s.v[i]) || (score(&s.v[j]) == score(&s.v[i]) && j < i))) ++rank;
                assert(quiet[i] == (rank >= limit));
            }
        }
    }
    puts("voice selection matches independent rank oracle, including zero envelopes and tied scores");
    return 0;
}
