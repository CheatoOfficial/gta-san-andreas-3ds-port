#include "w3d_citro3d_backend.h"
#include "hle_3ds_profile.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int w3d_opt_cull = 1;
void hle_3ds_texture_frame_reset(void) {}

static W3dVF vertices[3000];
static W3dMeshView mesh;
static W3dCam camera;
static W3dState state;
static const uint32_t large_prims[] = {0x04030000u | 3000u, 0x0B000000u};
static const uint32_t small_prims[] = {0x04030003u, 0x0B000000u};

static void start_frame(void)
{
    static const float world[12] = {1,0,0,0,1,0,0,0,1,0,0,200};
    w3d_citro3d_frame_reset();
    assert(w3d_be_begin(&camera));
    w3d_be_state(&state);
    w3d_be_world(world);
}

static void draw(const uint32_t *prims)
{
    w3d_be_range(&mesh, NULL, 0, prims, 2);
}

int main(void)
{
    hle_3ds_profile_select(1, 60884u * 1024u, 23552u * 1024u);
    assert(strcmp(hle_3ds_active_profile->name, "mid") == 0);
    assert(hle_3ds_active_profile->static_budget == 0);
    assert(hle_3ds_active_profile->frame_vertices == 98304);
    assert(hle_3ds_active_profile->batches == 4096);
    camera.proj[0] = camera.proj[5] = camera.proj[10] = camera.proj[15] = 1;
    camera.far_z = 450.0f;
    state.uscale = 1;
    for (unsigned i = 0; i < 3000; ++i) vertices[i].c = 0xFFFFFFFFu;
    mesh.verts = (const uint8_t *)vertices;
    mesh.nverts = 3000; mesh.nprims = 2; mesh.ntris = 1000;
    mesh.stride = sizeof(vertices[0]); mesh.fmt = W3D_FMT_UVF;

    /* The second frame uses the first frame's distance estimates. */
    for (int frame = 0; frame < 2; ++frame) {
        start_frame();
        for (int i = 0; i < 4; ++i) draw(large_prims);
        assert(w3d_citro3d_frame_vertex_count() == 12000);
        assert(w3d_citro3d_frame_batch_count() == 4);
        assert(w3d_citro3d_frame_meshes_skipped() == 0);
        assert(w3d_citro3d_budget_skipped() == 0);
    }

    start_frame();
    for (int i = 0; i < 32; ++i) draw(large_prims);
    assert(w3d_citro3d_frame_vertex_count() == 96000);
    assert(w3d_citro3d_frame_batch_count() == 32);
    draw(large_prims); /* 3000 cannot fit in the remaining 2304 vertices. */
    assert(w3d_citro3d_frame_vertex_count() == 96000);
    assert(w3d_citro3d_frame_batch_count() == 32);
    assert(w3d_citro3d_frame_meshes_skipped() == 1);
    const W3dVC direct[3] = {{0}};
    assert(w3d_be_tris(direct, 3) != NULL);
    assert(w3d_citro3d_frame_vertex_count() == 96003);
    assert(w3d_citro3d_frame_batch_count() == 33);

    start_frame();
    for (int i = 0; i < 4096; ++i) draw(small_prims);
    assert(w3d_citro3d_frame_batch_count() == 4096);
    assert(w3d_citro3d_frame_vertex_count() == 12288);
    draw(small_prims);
    assert(w3d_citro3d_frame_batch_count() == 4096);
    assert(w3d_citro3d_frame_vertex_count() <= 98304);
    assert(w3d_citro3d_frame_meshes_skipped() == 1);
    w3d_citro3d_shutdown();
    puts("3DS mid geometry submits beyond old budget and respects hard capacities");
    return 0;
}
