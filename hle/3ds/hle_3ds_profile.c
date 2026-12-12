/* Memory allowance chooses the heap split; hardware plus both heaps choose render quality. */
#include "hle_3ds_profile.h"
#ifdef HLE_3DS_PROF
#define NEW_STATIC_BUDGET 20000u
#else
#define NEW_STATIC_BUDGET 0u
#endif
/* The Old lane re-converted every mesh every frame. The conversion caches (lit ranges AND static ranges, see
   w3d_citro3d_adapter.c: both draw their budget from lit_cache_kb) were disabled on this profile because the field was
   omitted, so the budget was 0 and `bytes <= budget/8` could never pass: the Old lane's own split report showed
   `convert 10.60 ms (33)` for lit and `5.96 ms (38)` for static, against `convert 0.00 (0)` on the New lane, which
   runs the identical code with lit_cache_kb = 5120. The entries live in linear memory (w3d_citro3d_cache_alloc), of
   which the Old launch leaves 3499 KiB free, and a failed allocation is counted as lc_nomem and simply converts, so
   this budget cannot break the lane. 1536 KB holds a frame's worth of both splits (about 17k vertices x 44 B).
   The world cache stays at 512 KB: raising it to 1792 (b203, old-cache18) changed the conversion times by nothing,
   because the world cache is the draw arena, not the conversion cache. */
static const Hle3dsProfile compact_profile = {
    .name = "compact", .compact = 1,
    /* Normal heap must also hold 32 MiB guest RAM, IOP audio and guest-thread stacks.
       65536 vertices left a 64 MiB CIA launch unable to allocate thread 3. */
    .frame_vertices = 32768, .temp_vertices = 8192, .batches = 2048,
    /* Cutscene subtitles plus the HUD overflowed 4096 2D vertices on hardware (753 dropped per frame). */
    .overlay_vertices = 8192, .overlay_batches = 512,
    .texture_slots = 512, .texture_bytes = 2u * HLE_3DS_MIB,
    .decode_bytes = 256u * 256u * 4u + 4096u,     /* 256 px 2D textures (fonts); was 128 px */
    .static_budget = 10000, .min_heap = 40u * HLE_3DS_MIB, .world_cache_kb = 512, .lit_cache_kb = 1536
};
/* A constrained New 3DS still has enough heap for 50% more frame geometry
   after the compact cache reduction. Preserve the smaller Old-model budget. */
static Hle3dsProfile constrained_new_profile;
static const Hle3dsProfile full_profile = {
    .name = "full", .compact = 0,
    .frame_vertices = 196608, .temp_vertices = 32768, .batches = 4096,
    .overlay_vertices = 16384, .overlay_batches = 2048,
    .texture_slots = 384, .texture_bytes = 20u * HLE_3DS_MIB,
    .decode_bytes = 1024u * 1024u + 4096u,
    .static_budget = NEW_STATIC_BUDGET, .min_heap = 56u * HLE_3DS_MIB, .world_cache_kb = 4096, .lit_cache_kb = 5120
};
/* HOME Menu launches homebrew with PM's "force Old 3DS app memory" flag, so the exheader's Old-3DS system mode
   decides the allowance (Dev1 = 96 MiB, Dev2 = 80 MiB), not the 124 MiB New-3DS mode. These tiers spend that
   memory on what thrashed at 64 MiB on hardware: the 2 MiB texture cache and the frame geometry. Linear use is
   about 2.6 MiB of fixed buffers plus 44-byte frame vertices plus the texture budget, plus the lit cache in GPU-light
   builds (HLE_3DS_ZERO_COPY keeps its entries in linear memory). */
static const Hle3dsProfile mid_profile = {
    .name = "mid", .compact = 1,
    .frame_vertices = 98304, .temp_vertices = 16384, .batches = 4096,
    .overlay_vertices = 16384, .overlay_batches = 1024,
    .texture_slots = 512, .texture_bytes = 9u * HLE_3DS_MIB,
    .decode_bytes = 1024u * 1024u + 4096u,
    /* The 96 MiB New tier has room for the normal scene. A compact draw cap drops
       entire road/building meshes while their origins lie beyond the distance cut.
       Keep the existing vertex/batch capacity checks as the hard memory limit. */
    /* lit_cache_kb 3072 -> 5120 (b117): the b117 Azahar route kept the 3 MiB cache full (25-58 evictions and 15-67
       misses per frame) with >= 10 MiB linear free while the texture cache peaked at 2.7 of its 9 MiB. */
    .static_budget = 0, .min_heap = 52u * HLE_3DS_MIB, .world_cache_kb = 2048, .lit_cache_kb = 5120
};
static const Hle3dsProfile mid_lite_profile = {
    .name = "mid-lite", .compact = 1,
    .frame_vertices = 65536, .temp_vertices = 8192, .batches = 2048,
    .overlay_vertices = 8192, .overlay_batches = 512,
    .texture_slots = 512, .texture_bytes = 5u * HLE_3DS_MIB,
    .decode_bytes = 256u * 256u * 4u + 4096u,
    .static_budget = 10000, .min_heap = 48u * HLE_3DS_MIB, .world_cache_kb = 1024, .lit_cache_kb = 1024
};
#if HLE_3DS_OLD_MODEL || HLE_3DS_AUTO_MODEL
const Hle3dsProfile *hle_3ds_active_profile = &compact_profile;
#else
const Hle3dsProfile *hle_3ds_active_profile = &full_profile;
#endif
int hle_3ds_extra_controls;
void hle_3ds_profile_select(int new_hardware, size_t normal_heap, size_t linear_heap)
{
#if HLE_3DS_AUTO_MODEL
    hle_3ds_active_profile = new_hardware && normal_heap >= full_profile.min_heap && linear_heap >= 32u*HLE_3DS_MIB
        ? &full_profile : &compact_profile;
    if (new_hardware && hle_3ds_active_profile == &compact_profile) {
        if (normal_heap >= mid_profile.min_heap && linear_heap >= 23u*HLE_3DS_MIB) hle_3ds_active_profile = &mid_profile;
        else if (normal_heap >= mid_lite_profile.min_heap && linear_heap >= 15u*HLE_3DS_MIB)
            hle_3ds_active_profile = &mid_lite_profile;
    }
    if (new_hardware && hle_3ds_active_profile == &compact_profile &&
        normal_heap >= 42u*HLE_3DS_MIB && linear_heap >= 8u*HLE_3DS_MIB) {
        constrained_new_profile = compact_profile;
        constrained_new_profile.name = "compact-new";
        constrained_new_profile.frame_vertices = 49152;
        hle_3ds_active_profile = &constrained_new_profile;
    }
    hle_3ds_extra_controls = !!new_hardware;
#else
    (void)normal_heap; (void)linear_heap;
    hle_3ds_active_profile = HLE_3DS_OLD_MODEL ? &compact_profile : &full_profile;
    hle_3ds_extra_controls = new_hardware && !HLE_3DS_OLD_MODEL;
#endif
}
void hle_3ds_heap_plan(uint32_t available, uint32_t *normal, uint32_t *linear)
{
    available &= ~4095u;
    uint32_t gpu = available >= 88u*HLE_3DS_MIB ? 32u*HLE_3DS_MIB
                 : available >= 76u*HLE_3DS_MIB ? 23u*HLE_3DS_MIB    /* 96 MiB launch: mid profile */
                 : available >= 62u*HLE_3DS_MIB ? 15u*HLE_3DS_MIB    /* 80 MiB launch: mid-lite profile */
                 : 8u*HLE_3DS_MIB;
    if (gpu >= available) gpu = (available/4u) & ~4095u;
    uint32_t app = available-gpu;
    if (app > 96u*HLE_3DS_MIB) app = 96u*HLE_3DS_MIB;
    *normal=app; *linear=gpu;
}
