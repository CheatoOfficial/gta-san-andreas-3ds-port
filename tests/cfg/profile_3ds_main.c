#include "hle_3ds_profile.h"
#include "w3d_citro3d_adapter.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_compact_budget(void)
{
    const Hle3dsProfile *p = hle_3ds_active_profile;
    /* These buffers come from the normal heap; the frame buffer is also
       allocated once in linear memory. Use production vertex layouts so a
       future layout increase is reflected in the resource budget. */
    const size_t frame_bytes = (size_t)p->frame_vertices * sizeof(W3dC3dVertex);
    const size_t temp_bytes = (size_t)p->temp_vertices * sizeof(W3dVC);
    const size_t cache_bytes = (size_t)p->world_cache_kb * 1024u;

    assert(p->compact);
    assert(p->frame_vertices >= 32768u); /* keep useful geometry capacity */
    assert(frame_bytes <= (hle_3ds_extra_controls ? 9u : 6u) * HLE_3DS_MIB / 4u);
    assert(p->world_cache_kb >= 128u && p->world_cache_kb <= 512u);
    assert(frame_bytes + temp_bytes + cache_bytes <= (hle_3ds_extra_controls ? 12u : 9u) * HLE_3DS_MIB / 4u);
}

int main(void)
{
    uint32_t app,gpu;
    const uint32_t budgets[]={0,4095,4096,7u*HLE_3DS_MIB,50u*HLE_3DS_MIB,88u*HLE_3DS_MIB-4096,
                              88u*HLE_3DS_MIB,112u*HLE_3DS_MIB,UINT32_MAX};
    for(unsigned i=0;i<sizeof(budgets)/sizeof(*budgets);i++) {
        hle_3ds_heap_plan(budgets[i],&app,&gpu);
        assert(!(app&4095u)&&!(gpu&4095u));
        assert((uint64_t)app+gpu<=budgets[i] && app<=96u*HLE_3DS_MIB);
    }
    hle_3ds_heap_plan(50u*HLE_3DS_MIB,&app,&gpu);
    assert(app==42u*HLE_3DS_MIB&&gpu==8u*HLE_3DS_MIB);
    hle_3ds_profile_select(0,app,gpu);
    assert(HLE_3DS_COMPACT && !hle_3ds_extra_controls);
    hle_3ds_heap_plan(88u*HLE_3DS_MIB,&app,&gpu);
    assert(app==56u*HLE_3DS_MIB&&gpu==32u*HLE_3DS_MIB);
    hle_3ds_profile_select(1,app,gpu);
    assert(!HLE_3DS_COMPACT&&hle_3ds_extra_controls&&W3D_C3D_FRAME_VERTEX_CAPACITY==196608);
    assert(hle_3ds_active_profile->world_cache_kb==4096u);
    hle_3ds_profile_select(0,app,gpu); /* generous emulator/dev allowance must not imply New hardware */
    assert(HLE_3DS_COMPACT&&!hle_3ds_extra_controls);
    check_compact_budget();
    /* Match the observed constrained CIA heap, with New hardware controls. */
    hle_3ds_profile_select(1,43544u*1024u,8192u*1024u);
    assert(HLE_3DS_COMPACT&&hle_3ds_extra_controls);
    assert(W3D_C3D_FRAME_VERTEX_CAPACITY==49152);
    check_compact_budget();
    hle_3ds_profile_select(1,40u*HLE_3DS_MIB,8u*HLE_3DS_MIB);
    assert(HLE_3DS_COMPACT&&hle_3ds_extra_controls);
    assert(W3D_C3D_FRAME_VERTEX_CAPACITY==32768);
    hle_3ds_profile_select(0,43544u*1024u,8192u*1024u);
    assert(W3D_C3D_FRAME_VERTEX_CAPACITY==32768 && !hle_3ds_extra_controls);
    hle_3ds_profile_select(1,56u*HLE_3DS_MIB-4096,32u*HLE_3DS_MIB);
    assert(HLE_3DS_COMPACT);
    hle_3ds_profile_select(1,80u*HLE_3DS_MIB,32u*HLE_3DS_MIB-4096);
    assert(HLE_3DS_COMPACT);
    /* HOME Menu launches with the exheader's Old-3DS mode: Dev1 96 MiB and Dev2 80 MiB, less ~12.3 MiB of code. */
    const struct { uint32_t available; const char *name; } launches[] = {
        {96u*HLE_3DS_MIB-12595u*1024u, "mid"}, {80u*HLE_3DS_MIB-12595u*1024u, "mid-lite"},
        {64u*HLE_3DS_MIB-12595u*1024u, "compact-new"}};
    for (unsigned i = 0; i < sizeof(launches)/sizeof(*launches); i++) {
        hle_3ds_heap_plan(launches[i].available,&app,&gpu);
        hle_3ds_profile_select(1,app,gpu);
        const Hle3dsProfile *p = hle_3ds_active_profile;
        assert(HLE_3DS_COMPACT && !strcmp(p->name, launches[i].name));
        /* ~2.6 MiB fixed linear buffers + frame/overlay vertices + texture budget + the lit cache (linear memory in
           GPU-light builds, HLE_3DS_ZERO_COPY), with 1 MiB to spare */
        const size_t linear_need = 2662u*1024u + (size_t)(p->frame_vertices + p->overlay_vertices) * sizeof(W3dC3dVertex)
                                 + p->texture_bytes + (size_t)p->lit_cache_kb * 1024u;
        assert(i == 2 || linear_need + HLE_3DS_MIB <= gpu); /* 64 MiB: hardware measured ~0.9 MiB spare */
        assert(app >= p->min_heap);
        /* 96 MiB New geometry must not inherit the compact whole-mesh drop policy. */
        assert(p->static_budget == (i == 0 ? 0u : 10000u));
    }
    puts("startup heap bounds, hardware identification and conservative New-model fallback passed");
}
