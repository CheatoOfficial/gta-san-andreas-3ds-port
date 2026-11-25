/* Synthetic regressions for cache pin retirement and near-plane cancellation. */
#include <assert.h>
#include <stdio.h>
#include "w3d_citro3d_adapter.c"
#include "w3d_citro3d_backend.h"
int w3d_opt_cull = 1;
void hle_3ds_texture_frame_reset(void) {}
int main(void) {
    W3dC3dVertex v[3] = {0};
    const float row[4] = {1, 1, 1, -22771.400390625f};
    for (int i = 0; i < 3; ++i) {
        v[i].clip[0] = -33113.6796875f + (i == 1);
        v[i].clip[1] = 18844.6953125f + (i == 2);
        v[i].clip[2] = 37040.3828125f;
    }
    LitCacheEntry e = {0}; e.data = v; e.written = 3;
    lc_bounds(&e);
    screen_behind = 0; lc_screen(row, &e);
    assert(screen_behind); /* old constant-first box sum incorrectly passes */
    const float front[4] = {0, 0, 1, 0};
    screen_behind = 0; lc_screen(front, &e); assert(!screen_behind);
    w3d_citro3d_cache_pin_frames = 2;
    e.pin = lc_frame;
    w3d_citro3d_cache_new_frame(); /* completion before submission of this entry */
    for (int i = 0; i < 100; ++i) w3d_citro3d_frame_reset(); /* empty flips never fence the GPU */
    assert(lc_pinned(&e));
    w3d_citro3d_cache_new_frame(); /* next actual completion retires previous submission */
    assert(!lc_pinned(&e));
    puts("cache cancellation and 100 empty resets passed");
    return 0;
}
