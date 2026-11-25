/* Exercise the real matrix getter against synthetic guest RAM, including the
   fallback needed for dirty hierarchies and invalid/out-of-range addresses. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "hle.h"
#include "hle_w3d.h"
#include "hle_w3d.c"

static uint8_t ram[0x8000], before[sizeof ram];
uint8_t *hle_ram = ram;
uint32_t hle_ram_end = sizeof ram;
static unsigned guest_calls;
static uint32_t expected_frame;
uint32_t w3d_frame_ltm(R5900Ctx *, uint32_t);

uint32_t hle_call(R5900Ctx *c, uint32_t addr, int nargs, ...)
{
    (void)c;
    va_list ap;
    va_start(ap, nargs);
    assert(addr == 0x0033fac0u && nargs == 1);
    assert(va_arg(ap, uint32_t) == expected_frame);
    va_end(ap);
    ++guest_calls;
    return 0xdeadbeefu;
}

static void fallback(R5900Ctx *c, uint32_t frame)
{
    expected_frame = frame;
    const unsigned n = guest_calls;
    assert(w3d_frame_ltm(c, frame) == 0xdeadbeefu);
    assert(guest_calls == n + 1);
}

int main(void)
{
    R5900Ctx c, saved;
    memset(&c, 0x5a, sizeof c);
    saved = c;
    const uint32_t frame = 0x2000u, root = 0x3000u;
    sw_(frame + 0xa0u, root);
    w3d_opt_bb = 0;
    fallback(&c, frame);
    w3d_opt_bb = W3D_BB_LTM;
    for (unsigned flag = 0; flag < 256; ++flag) {
        sb_(root + 3, (uint8_t)flag);
        if (flag & 1u) { fallback(&c, frame); continue; }
        memcpy(before, ram, sizeof ram);
        const unsigned n = guest_calls;
        assert(w3d_frame_ltm(&c, frame) == frame + 0x50u);
        assert(guest_calls == n);
        assert(memcmp(ram, before, sizeof ram) == 0);
        assert(memcmp(&c, &saved, sizeof c) == 0);
    }
    const uint32_t invalid[] = {0, 0xfff, sizeof ram - 0xa3u, sizeof ram, UINT32_MAX};
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) fallback(&c, invalid[i]);
    const uint32_t bad_roots[] = {0, 0xfff, sizeof ram - 3u, sizeof ram, UINT32_MAX};
    for (unsigned i = 0; i < sizeof bad_roots / sizeof bad_roots[0]; ++i) {
        sw_(frame + 0xa0u, bad_roots[i]);
        fallback(&c, frame);
    }
    /* Last complete frame and last complete root header are valid. */
    sw_(sizeof ram - 4u, sizeof ram - 4u);
    sw_(sizeof ram - 0xa4u + 0xa0u, sizeof ram - 4u);
    sb_(sizeof ram - 1u, 0);
    assert(w3d_frame_ltm(&c, sizeof ram - 0xa4u) == sizeof ram - 0x54u);
    puts("matrix getter preserves clean RAM/registers and falls back for dirty/invalid frames");
    return 0;
}
