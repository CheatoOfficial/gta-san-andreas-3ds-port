/* Exercise the real profiler's native clock, unit conversions and event
   attribution with a deterministic ARM11 clock, without SDK or game data. */
#include <assert.h>
#include "../../hle/core/hle_prof.c"

static uint64_t fake_ticks;
uint64_t svcGetSystemTick(void) { return fake_ticks; }

int main(void)
{
    const uint64_t hz = 268111856ull;
    assert(PZ_TPS == hz);
    fake_ticks = (1ull << 53) + 1234567;
    assert(pz_now() == fake_ticks); /* preserve low bits at long uptimes */
    fake_ticks = UINT64_MAX - 9;
    assert(pz_now() == fake_ticks);

    const uint64_t spans[] = {0, 1, 353, 353ull * 2001, hz / 2, hz, 5 * hz};
    const uint32_t counts[] = {1, 2, 1000, 2001};
    for (unsigned i = 0; i < sizeof spans / sizeof spans[0]; i++) {
        for (unsigned j = 0; j < sizeof counts / sizeof counts[0]; j++) {
            uint64_t want = (uint64_t)((__uint128_t)spans[i] * 1000000000ull / hz / counts[j]);
            assert(pz_cal_ns(spans[i], counts[j]) == (uint32_t)want);
        }
    }
    /* 3 * ticks would truncate the non-integral ns/tick ratio by ~20%. */
    assert(pz_cal_ns(353ull * 2001, 2001) == 1316);
    assert(pz_ms100(hz * 3, 3) == 100000);
    assert(pz_us10(hz * 3, 3) == 10000000);
    assert(pz_us100(hz * 3, 3) == 100000000);
    assert(pz_ms100(hz, 0) == 0);

    /* A switch changes the receiving thread/edge, without converting or
       resetting the system clock. Sub-microsecond intervals remain exact. */
    pz_slot = 2;
    pz_top = 7;
    pz_last = (1ull << 40);
    fake_ticks = pz_last + 17;
    pz_event();
    assert(pz_tc[2] == 17 && pz_edge[7].self == 17);
    pz_slot = 3;
    pz_top = 8;
    fake_ticks += 83;
    pz_event();
    assert(pz_tc[2] == 17 && pz_edge[7].self == 17);
    assert(pz_tc[3] == 83 && pz_edge[8].self == 83);
    fake_ticks += 11;
    assert(pz_thread_now() == 94);
    assert(pz_events == 2);
    return 0;
}
