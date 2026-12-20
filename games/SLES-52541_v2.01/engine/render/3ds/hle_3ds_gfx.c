/* Minimal live Citro3D frame path for PS2RC's world mesh adapter. */
#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include "hle.h"
#include "hle_fast.h"
#include "hle_3ds_gfx.h"
#include "hle_3ds_homogeneous.h"
#include "hle_3ds_world_clip.h"
#include "hle_3ds_fog.h"
#include "hle_3ds_texture.h"
#include "hle_render.h"
#include "hle_hud.h"
#include "w3d_citro3d_backend.h"
#include "vshader_shbin.h"
#include "sa_touch.h"
#include "sa_touch_art.h"
#if HLE_3DS_FLAT_SHADER && HLE_3DS_GPU_LIGHT
#error "Flat shader requires CPU lighting/skinning (HLE_3DS_GPU_LIGHT=0)"
#endif

/* These switches are local renderer probes; normal rendering leaves them disabled. */
#ifndef HLE_3DS_TEXTURE_COLOR_DEBUG
#define HLE_3DS_TEXTURE_COLOR_DEBUG 0
#endif
#ifndef HLE_3DS_DISABLE_DEPTH_DEBUG
#define HLE_3DS_DISABLE_DEPTH_DEBUG 0
#endif
#ifndef HLE_3DS_CULL_DIAG
#define HLE_3DS_CULL_DIAG 0
#endif
#ifndef HLE_3DS_DISABLE_CULL_DEBUG
#define HLE_3DS_DISABLE_CULL_DEBUG 0
#endif
#ifndef HLE_3DS_RENDER_DIAG
#define HLE_3DS_RENDER_DIAG 0
#endif
#ifndef HLE_3DS_SKY_PASS
#define HLE_3DS_SKY_PASS 1
#endif
#ifndef HLE_3DS_CAPTURE_START_FRAME
#define HLE_3DS_CAPTURE_START_FRAME 0
#endif
#ifndef HLE_3DS_CAPTURE_MAX
#define HLE_3DS_CAPTURE_MAX 3u
#endif
#ifndef HLE_3DS_CAPTURE_INTERVAL
#define HLE_3DS_CAPTURE_INTERVAL 120u
#endif
/* Prototype: let PICA near-clip raw GE clip coordinates instead of clipping and scaling them on the CPU. */
#ifndef HLE_3DS_GPU_LIGHT
#define HLE_3DS_GPU_LIGHT 0
#endif
#ifndef HLE_3DS_GPU_CLIP
#define HLE_3DS_GPU_CLIP 0
#endif
#ifndef HLE_3DS_CMDBUF_SIZE
#define HLE_3DS_CMDBUF_SIZE (C3D_DEFAULT_CMDBUF_SIZE * 4u)
#endif

/* C3D_RenderTargetClear takes 0xRRGGBBAA for an RGBA8 target (the memory fill writes the word as-is and the PICA
   stores RGBA8 as A, B, G, R bytes). The previous r-in-the-low-byte order cleared black to red. */
#define HLE_3DS_RGBA8(r, g, b, a) ((uint32_t)(r) << 24 | (uint32_t)(g) << 16 | (uint32_t)(b) << 8 | (uint32_t)(a))
#define CLEAR_COLOR HLE_3DS_RGBA8(0x10, 0x18, 0x20, 0xFF)
#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

/* view_z feeds the shader's per-batch fog (fog_uniform); UVs are scaled by uv_scale_uniform. World vertices are
   therefore a plain copy of W3dC3dVertex, whose layout this must keep. */
typedef struct { float position[4]; float color[4]; float uv[2]; float view_z; } Hle3dsVertex;
_Static_assert(sizeof(Hle3dsVertex) == sizeof(W3dC3dVertex), "GPU vertex must match converted vertex");
_Static_assert(offsetof(Hle3dsVertex, color) == offsetof(W3dC3dVertex, color), "colour offset");
_Static_assert(offsetof(Hle3dsVertex, uv) == offsetof(W3dC3dVertex, uv), "UV offset");
_Static_assert(offsetof(Hle3dsVertex, view_z) == offsetof(W3dC3dVertex, view_z), "view z offset");

typedef struct { unsigned first, count; const void *ext; } Hle3dsBatchRange;   /* ext: drawn from a cache entry */
/* screen: 0 top, 1 bottom (the dual-screen HUD layout, hle_hud.h) */
typedef struct { unsigned first, count; RndState state; uint8_t lines, screen, radar; } Hle3ds2dBatch;

static C3D_RenderTarget *top, *bottom;
static C3D_Mtx bottom_projection;
static int bottom_active;
static C3D_Tex fog_ramp;
static int fog_ramp_ready;
/* what an untextured batch binds on texture unit 1: citro3d 1.7.1's C3D_TexBind(unit > 0, NULL) reads the texture's
   type through the NULL pointer (a data abort at address 0xC on real hardware; Azahar reads 0 and carries on), so
   unit 1 always gets a real texture - this 8x8 white one, never sampled by the untextured combiner set-up */
static C3D_Tex blank_tex;
static int blank_tex_ready;
static DVLB_s *shader_dvlb;
static shaderProgram_s shader_program;
static C3D_Mtx display_projection;
#if HLE_3DS_GPU_CLIP
static C3D_Mtx world_projection;
#endif
static int projection_uniform = -1, fog_uniform = -1, uv_scale_uniform = -1;
/* GPU lighting (HLE_3DS_GPU_LIGHT): the shader's lit-batch uniforms */
static int lit_bool = -1, viewz_uniform = -1, nrow_uniform = -1, ldir_uniform = -1, lcol_uniform = -1;
static int material_uniform = -1, base_uniform = -1, options_uniform = -1, postmul_uniform = -1, postadd_uniform = -1;
static int bones_uniform = -1, skin_bool = -1, obj_bool = -1;
static uint64_t submit_draw_ticks;           /* world draw-call loop, summed for the 120-frame timing line */
static Hle3dsVertex *vertex_buffer;
static Hle3dsVertex *overlay_vertex_buffer;
static Hle3dsVertex *sky_vertex_buffer;
static Hle3dsBatchRange *batch_ranges;
static RndVtx *overlay_source;
static Hle3ds2dBatch *overlay_batches;
static RndVtx sky_source[HLE_3DS_SKY_VERTEX_CAPACITY];
static Hle3ds2dBatch sky_batches[HLE_3DS_SKY_BATCH_CAPACITY];
static unsigned overlay_vertex_count, overlay_batch_count, overlay_dropped_vertices;
static unsigned overlay_texture_omissions, overlay_feedback_skipped;
static unsigned sky_vertex_count, sky_batch_count, sky_dropped_vertices;
static int overlay_screen_width = 640, overlay_screen_height = 448;
static unsigned present_count, input_triangles, drawn_triangles, dropped_w;
static unsigned near_clipped_triangles, near_rejected_triangles, capacity_dropped_triangles;
static unsigned capture_count;
static int overlay_diag_logged;
static u8 *capture_rgb;
static int gfx_ready, c3d_initialized;
static uint32_t current_clear_color = CLEAR_COLOR;
static int presented_content;                 /* any frame with draws presented yet */
static unsigned empty_presents_skipped, bottom_empty_presents;
static unsigned bottom_hud_gap, bottom_hud_held;
static unsigned radar_had, radar_lost_presents;   /* radar present in the last drawn bottom / frames that lost it */
/* Presented frames the bottom screen may keep its previous image when a frame draws no bottom HUD element. The game
   skips the radar on isolated frames while it draws a text box (hardware: the minimap flicker seen with the "Follow
   the 'CJ' icon" suggestion); the PS2 keeps the previous framebuffer. Two frames is invisible at 22-25 fps and still
   turns a really HUD-less screen (cutscene, menu) black. */
#define HLE_3DS_BOTTOM_HUD_HOLD 2u
/* Set from the APT hooks (HOME Menu, lid, power): the disc reader and the hang watchdog stand down while the app is
   suspended, so neither touches the FS service or the log while the system has the app parked. */
volatile int hle_3ds_suspended;
static aptHookCookie suspend_hook_cookie;
static void suspend_hook(APT_HookType hook, void *param);

unsigned hle_3ds_gfx_frame_for_draw(void) { return present_count + 1u; }

static GPU_CULLMODE batch_cull_mode(const W3dState *state)
{
#if HLE_3DS_DISABLE_CULL_DEBUG
    (void)state;
    return GPU_CULL_NONE;
#else
    if (!w3d_opt_cull || !state->cull) return GPU_CULL_NONE;
    int cull_front = state->cull == 2;
    if (w3d_opt_front) cull_front = !cull_front;
    return cull_front ? GPU_CULL_FRONT_CCW : GPU_CULL_BACK_CCW;
#endif
}

#if HLE_3DS_TEXTURE_COLOR_DEBUG
static int uv_probe_logged;
#endif

/* x_shots=N (ps2rc.cfg): playtest screenshots of both screens every N presents into a per-session folder,
   sdmc:/3ds/ps2rc-sa/shots/<date-time>/. Read at the first drawn frame: the cfg file loads after gfx init. */
static int shots_interval = -1;
static char capture_dir[64] = "sdmc:/3ds/ps2rc-sa";
static void shots_init(void)
{
    shots_interval = hle_x_opt("shots", 0);
    if (shots_interval <= 0) { shots_interval = 0; return; }
    if (!capture_rgb) capture_rgb = linearAlloc(240u * 400u * 3u);
    if (!capture_rgb) { LOG("shots: no linear memory for the capture buffer\n"); shots_interval = 0; return; }
    time_t now = time(NULL);
    struct tm *t = gmtime(&now);
    mkdir("sdmc:/3ds/ps2rc-sa/shots", 0777);
    snprintf(capture_dir, sizeof(capture_dir), "sdmc:/3ds/ps2rc-sa/shots/%04d%02d%02d-%02d%02d%02d",
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    mkdir(capture_dir, 0777);
    LOG("shots: every %d presents into %s\n", shots_interval, capture_dir);
}

static void save_target(C3D_RenderTarget *target, unsigned height, const char *kind, unsigned frame);
static void save_debug_frame(unsigned frame)
{
    save_target(top, 400u, "frame", frame);
    if (bottom_active) save_target(bottom, 320u, "bottom", frame);
    ++capture_count;
    if (shots_interval > 0) { hle_plat_log_flush(); return; }
    LOG("Citro3D capture: frame %u (%u of %u)%s\n", frame, capture_count, (unsigned)HLE_3DS_CAPTURE_MAX,
        bottom_active ? " with the bottom screen" : "");
    hle_plat_log_flush();
}

static void save_target(C3D_RenderTarget *target, unsigned height, const char *kind, unsigned frame)
{
    if (!target || !target->frameBuf.colorBuf || !capture_rgb) return;
    C3D_FrameSync();
    const u32 flags = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
                      GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |
                      GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
    C3D_SyncDisplayTransfer((u32 *)target->frameBuf.colorBuf, GX_BUFFER_DIM(240, height),
                            (u32 *)capture_rgb, GX_BUFFER_DIM(240, height), flags);
    GSPGPU_InvalidateDataCache(capture_rgb, 240u * height * 3u);
    char path[96];
    snprintf(path, sizeof(path), "%s/gpu-%s-%06u.ppm", capture_dir, kind, frame);
    FILE *file = fopen(path, "wb");
    if (!file) {
        LOG("Citro3D capture: fopen failed for %s\n", path);
        hle_plat_log_flush();
        return;
    }
    /* 64 KiB: with newlib's 1 KiB buffer the row writes became ~280 SD writes per file, a 2-4 s freeze per x_shots
       capture on hardware (b116) */
    setvbuf(file, NULL, _IOFBF, 64u * 1024u);
    fprintf(file, "P6\n240 %u\n255\n", height);
    /* RGB8 transfer memory is BGR; P6 files require RGB byte order. Keep the
       GPU destination read-only so a later transfer cannot race dirty lines. */
    u8 rgb_row[240u * 3u];
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < 240u; ++x) {
            const u8 *bgr = capture_rgb + (y * 240u + x) * 3u;
            rgb_row[x * 3u] = bgr[2];
            rgb_row[x * 3u + 1u] = bgr[1];
            rgb_row[x * 3u + 2u] = bgr[0];
        }
        fwrite(rgb_row, 1, sizeof(rgb_row), file);
    }
    fclose(file);
}

static unsigned fog_morton8(unsigned x, unsigned y)
{
    unsigned r = 0;
    for (unsigned b = 0; b < 3; ++b) { r |= ((x >> b) & 1u) << (2*b); r |= ((y >> b) & 1u) << (2*b+1); }
    return r;
}

static void fog_environment(int enabled, uint32_t color)
{
#if HLE_3DS_FLAT_SHADER == 2
    /* Diagnostic only: simple shader has no projective fog coordinates. */
    enabled = 0;
#endif
    C3D_TexEnv *env = C3D_GetTexEnv(1);
    C3D_TexEnvInit(env);
    C3D_TexBind(0, enabled ? &fog_ramp : NULL);
    if (enabled) {
        C3D_TexEnvSrc(env, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_TEXTURE0);
        C3D_TexEnvOpRgb(env, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
        C3D_TexEnvFunc(env, C3D_RGB, GPU_INTERPOLATE);
        C3D_TexEnvColor(env, color);
    }
    C3D_DirtyTexEnv(env);
}


/* Hang watchdog (profile builds): a thread of higher priority than the game on the same core wakes every second; when
   neither the presented frame count nor the virtual time has moved for 10 s it logs where the main thread is - the
   present stage below (0 = game / HLE code outside the present), the frame, the virtual time and the guest's last
   loop back-edge - and flushes the log, every 10 s while the hang lasts. Real-hardware diagnosis: a hang inside a
   GPU wait never reaches the main-loop stall watchdog (hle_main.c). */
extern volatile unsigned hle_3ds_stage;       /* (defined in hle_3ds_texture.c) 1 FrameBegin (GPU wait), 2 copy / clip, 3 world draws, 4 overlay,
                                                 5 flush + FrameEnd, 10 texture decode; 0 elsewhere */
#if HLE_3DS_PROF
static volatile unsigned wd_frames;
static void watchdog_main(void *arg)
{
    (void)arg;
    uint64_t last_v = hle_vtime;
    unsigned last_f = wd_frames, still = 0;
    for (;;) {
        svcSleepThread(1000000000LL);
        /* Completed runs wait for START with both progress counters stopped. */
        if (hle_exit_reason()[0]) return;
        /* Suspended by the HOME Menu: neither progress counter moves by design. */
        if (__atomic_load_n(&hle_3ds_suspended, __ATOMIC_ACQUIRE)) {
            last_v = hle_vtime; last_f = wd_frames; still = 0;
            continue;
        }
        const uint64_t v = hle_vtime;
        const unsigned f = wd_frames;
        if (v != last_v || f != last_f) { last_v = v; last_f = f; still = 0; continue; }
        if (++still % 10u) continue;
        char line[192];
        const int n = snprintf(line, sizeof line, "HANG: no frame and no virtual time for %u s: stage %u, frame %u, vtime "
                               "%.3f s, guest back-edge %08x\n", still, hle_3ds_stage, f, (double)v / EE_HZ,
                               (unsigned)hle_where);
        if (n > 0) {
            hle_plat_log_write(line, (size_t)n);
            hle_plat_log_flush();
            if (!hle_3ds_gfx_bottom_owned()) printf("%s", line);   /* on the console too, in case the log is lost */
        }
    }
}
static void watchdog_start(void)
{
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    Thread t = threadCreate(watchdog_main, NULL, 8u * 1024u, prio > 0x19 ? prio - 1 : 0x18, -2, true);
    LOG("hang watchdog: %s (priority %ld)\n", t ? "on" : "FAILED to start", (long)(prio > 0x19 ? prio - 1 : 0x18));
}
#endif

int hle_3ds_gfx_init(void)
{
    /* x_preset=performance|balanced|quality (hle_settings.c): fill in the settings the player left at their default
       before anything reads a tune value. A key the player set always wins. */
    {
        int hle_preset_apply(void) __attribute__((weak));
        if (hle_preset_apply) hle_preset_apply();
    }
    if (!w3d_citro3d_init() || !hle_3ds_texture_init()) goto fail;
    batch_ranges=calloc(W3D_C3D_BATCH_CAPACITY,sizeof(*batch_ranges));
    overlay_source=calloc(HLE_3DS_2D_VERTEX_CAPACITY,sizeof(*overlay_source));
    overlay_batches=calloc(HLE_3DS_2D_BATCH_CAPACITY,sizeof(*overlay_batches));
    if (!batch_ranges || !overlay_source || !overlay_batches) goto fail;
    if (!C3D_Init(HLE_3DS_CMDBUF_SIZE)) goto fail;
    c3d_initialized=1;
    aptHook(&suspend_hook_cookie, suspend_hook, NULL);
    LOG("Citro3D command buffer: %u bytes\n", (unsigned)HLE_3DS_CMDBUF_SIZE);
    top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (!top) goto fail;
    C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    shader_dvlb = DVLB_ParseFile((u32 *)vshader_shbin, vshader_shbin_size);
    if (!shader_dvlb) goto fail;
    shaderProgramInit(&shader_program);
    shaderProgramSetVsh(&shader_program, &shader_dvlb->DVLE[0]);
    C3D_BindProgram(&shader_program);
    projection_uniform = shaderInstanceGetUniformLocation(shader_program.vertexShader, "projection");
    fog_uniform = shaderInstanceGetUniformLocation(shader_program.vertexShader, "fogparams");
    uv_scale_uniform = shaderInstanceGetUniformLocation(shader_program.vertexShader, "uvscale");
#if !HLE_3DS_FLAT_SHADER
    {
        shaderInstance_s *vs = shader_program.vertexShader;
        lit_bool = shaderInstanceGetUniformLocation(vs, "litmode");
        viewz_uniform = shaderInstanceGetUniformLocation(vs, "viewz");
        nrow_uniform = shaderInstanceGetUniformLocation(vs, "nrow");
        ldir_uniform = shaderInstanceGetUniformLocation(vs, "ldir");
        lcol_uniform = shaderInstanceGetUniformLocation(vs, "lcol");
        material_uniform = shaderInstanceGetUniformLocation(vs, "material");
        base_uniform = shaderInstanceGetUniformLocation(vs, "base");
        options_uniform = shaderInstanceGetUniformLocation(vs, "options");
        postmul_uniform = shaderInstanceGetUniformLocation(vs, "postmul");
        postadd_uniform = shaderInstanceGetUniformLocation(vs, "postadd");
        bones_uniform = shaderInstanceGetUniformLocation(vs, "bones");
        skin_bool = shaderInstanceGetUniformLocation(vs, "skinmode");
        obj_bool = shaderInstanceGetUniformLocation(vs, "objmode");
        if (lit_bool < 0 || viewz_uniform < 0 || nrow_uniform < 0 || ldir_uniform < 0 || lcol_uniform < 0 ||
            material_uniform < 0 || base_uniform < 0 || options_uniform < 0 || postmul_uniform < 0 ||
            postadd_uniform < 0 || bones_uniform < 0 || skin_bool < 0 || obj_bool < 0) goto fail;
        C3D_BoolUnifSet(GPU_VERTEX_SHADER, lit_bool, false);
        C3D_BoolUnifSet(GPU_VERTEX_SHADER, skin_bool, false);
        C3D_BoolUnifSet(GPU_VERTEX_SHADER, obj_bool, false);
    }
#endif
    if (projection_uniform < 0 || fog_uniform < 0 || uv_scale_uniform < 0) goto fail;
    C3D_AttrInfo *attributes = C3D_GetAttrInfo();
    AttrInfo_Init(attributes);
    AttrInfo_AddLoader(attributes, 0, GPU_FLOAT, 4);
    AttrInfo_AddLoader(attributes, 1, GPU_FLOAT, 4);
    AttrInfo_AddLoader(attributes, 2, GPU_FLOAT, 2);
    AttrInfo_AddLoader(attributes, 3, GPU_FLOAT, 1);
    if (!C3D_TexInitWithParams(&fog_ramp, NULL, (C3D_TexInitParams){256, 8, 0, GPU_RGBA8, GPU_TEX_PROJECTION, false})) goto fail;
    fog_ramp_ready = 1;
    u8 *ramp = C3D_Tex2DGetImagePtr(&fog_ramp, 0, NULL);
    for (unsigned y = 0; y < 8; ++y) for (unsigned x = 0; x < 256; ++x) {
        unsigned o = 4u * ((x / 8u) * 64u + fog_morton8(x % 8u, y));
        ramp[o] = (u8)x; ramp[o+1] = ramp[o+2] = ramp[o+3] = 255;
    }
    C3D_TexSetFilter(&fog_ramp, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&fog_ramp, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    C3D_TexFlush(&fog_ramp);
    if (!C3D_TexInit(&blank_tex, 8, 8, GPU_RGBA8)) goto fail;
    blank_tex_ready = 1;
    memset(blank_tex.data, 0xFF, 8u * 8u * 4u);
    C3D_TexFlush(&blank_tex);
    vertex_buffer = linearAlloc(sizeof(Hle3dsVertex) * W3D_C3D_FRAME_VERTEX_CAPACITY);
    overlay_vertex_buffer = linearAlloc(sizeof(Hle3dsVertex) * HLE_3DS_2D_VERTEX_CAPACITY);
    sky_vertex_buffer = linearAlloc(sizeof(Hle3dsVertex) * HLE_3DS_SKY_VERTEX_CAPACITY);
    if (!vertex_buffer || !overlay_vertex_buffer || !sky_vertex_buffer) goto fail;
#if HLE_3DS_CAPTURE_MAX > 0
    capture_rgb = linearAlloc(240u * 400u * 3u);
#endif
    C3D_BufInfo *buffers = C3D_GetBufInfo();
    BufInfo_Init(buffers);
    BufInfo_Add(buffers, vertex_buffer, sizeof(Hle3dsVertex), 4, 0x3210);
    C3D_TexEnv *environment = C3D_GetTexEnv(0);
    C3D_TexEnvInit(environment);
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
    Mtx_OrthoTilt(&display_projection, 0.0f, 400.0f, 0.0f, 240.0f, 0.0f, 1.0f, true);
#if HLE_3DS_GPU_CLIP
    {
        float rows[4][4];
        C3D_Mtx clip_to_screen;
        hle_3ds_gpu_clip_rows(rows);
        Mtx_Zeros(&clip_to_screen);
        for (int r = 0; r < 4; ++r) {
            clip_to_screen.r[r].x = rows[r][0];
            clip_to_screen.r[r].y = rows[r][1];
            clip_to_screen.r[r].z = rows[r][2];
            clip_to_screen.r[r].w = rows[r][3];
        }
        Mtx_Multiply(&world_projection, &display_projection, &clip_to_screen);
        LOG("Citro3D GPU clip prototype enabled\n");
    }
#endif
    gfx_ready = 1;
#if HLE_3DS_PROF
    watchdog_start();
#endif
    w3d_citro3d_frame_reset();
    return 1;

fail:
    hle_3ds_gfx_shutdown();
    return 0;
}

int hle_3ds_gfx_ready(void) { return gfx_ready; }

/* The dual-screen HUD takes the bottom screen from the text console on its first bottom-screen element (so startup
   messages stay readable until the game draws its HUD); hle_3ds_gfx_release_bottom hands it back for exit text. */
static int enable_bottom(void)
{
    if (bottom_active) return 1;
    if (!gfx_ready) return 0;
    if (!bottom) {
        bottom = C3D_RenderTargetCreate(240, 320, GPU_RB_RGBA8, -1);
        if (!bottom) { LOG("Citro3D bottom HUD: render target allocation failed; HUD stays on the top screen\n"); return 0; }
    }
    gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    C3D_RenderTargetSetOutput(bottom, GFX_BOTTOM, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    Mtx_OrthoTilt(&bottom_projection, 0.0f, 320.0f, 0.0f, 240.0f, 0.0f, 1.0f, true);
    bottom_active = 1;
    LOG("Citro3D bottom HUD: bottom screen taken from the console (frame %u)\n", present_count);
    return 1;
}

int hle_3ds_gfx_bottom_owned(void) { return bottom_active; }

void hle_3ds_gfx_release_bottom(void)
{
    if (!bottom_active) return;
    bottom_active = 0;
    C3D_FrameSync();
    if (bottom) C3D_RenderTargetSetOutput(NULL, GFX_BOTTOM, GFX_LEFT, 0);
    consoleInit(GFX_BOTTOM, NULL);                         /* RGB565, single-buffered text console again */
}

void hle_3ds_gfx_clear(const uint8_t rgba[4], int mode)
{
    if (!rgba || !(mode & 1)) return;
    current_clear_color = HLE_3DS_RGBA8(rgba[0], rgba[1], rgba[2], rgba[3]);
}

void hle_3ds_gfx_2d_set_screen(int width, int height)
{
    if (width > 0 && width <= 4096) overlay_screen_width = width;
    if (height > 0 && height <= 4096) overlay_screen_height = height;
}

static void queue_2d(const RndVtx *vertices, int count, const RndState *state, int lines)
{
    if (!gfx_ready || !vertices || !state || count <= 0) return;
    if (overlay_batch_count >= HLE_3DS_2D_BATCH_CAPACITY) {
        overlay_dropped_vertices += (unsigned)count;
        return;
    }
    const unsigned capacity = HLE_3DS_2D_VERTEX_CAPACITY - overlay_vertex_count;
    Hle3ds2dBatch *batch = &overlay_batches[overlay_batch_count++];
    batch->first = overlay_vertex_count;
    batch->state = *state;
    batch->lines = 0;
    if (hle_hud_screen && !bottom_active) enable_bottom();   /* (normally taken at the game's first frame) */
    batch->screen = (uint8_t)(bottom_active && hle_hud_screen);
    batch->radar = (uint8_t)(batch->screen && hle_hud_group == HLE_HUD_GROUP_RADAR);   /* clipped to its panel */
    if (hle_hud_group >= 0) {                                   /* per-group guest bounds (layout diagnostics) */
        float x0 = vertices[0].x, x1 = x0, y0 = vertices[0].y, y1 = y0;
        for (int i = 1; i < count; ++i) {
            if (vertices[i].x < x0) x0 = vertices[i].x;
            if (vertices[i].x > x1) x1 = vertices[i].x;
            if (vertices[i].y < y0) y0 = vertices[i].y;
            if (vertices[i].y > y1) y1 = vertices[i].y;
        }
        hle_hud_note_bounds(x0, y0, x1, y1);
    }
    if (!lines) {
        unsigned n = (unsigned)count - (unsigned)count % 3u;
        if (n > capacity) n = capacity / 3u * 3u;
        if (!n) {
            --overlay_batch_count;
            overlay_dropped_vertices += (unsigned)count;
            return;
        }
        batch->count = n;
        memcpy(overlay_source + overlay_vertex_count, vertices, (size_t)n * sizeof(*vertices));
        overlay_vertex_count += n;
        overlay_dropped_vertices += (unsigned)count - n;
        return;
    }

    /* PICA200/Citro3D has no line-list primitive. Expand each source segment
       into a one-pixel screen-space quad so all overlay draws use triangles. */
    const unsigned requested_segments = (unsigned)count / 2u;
    unsigned segments = capacity / 6u;
    if (segments > requested_segments) segments = requested_segments;
    if (!segments) {
        --overlay_batch_count;
        overlay_dropped_vertices += (unsigned)count;
        return;
    }
    for (unsigned i = 0; i < segments; ++i) {
        const RndVtx *a = &vertices[i * 2u], *b = &vertices[i * 2u + 1u];
        const float screen_w = batch->screen ? 320.0f : 400.0f;
        const float dx = (b->x - a->x) * screen_w / (float)overlay_screen_width;
        const float dy = (b->y - a->y) * 240.0f / (float)overlay_screen_height;
        const float length = sqrtf(dx * dx + dy * dy);
        const float half_width = 0.5f;
        const float ox = length > 1.0e-5f ? -dy * (half_width / length) * overlay_screen_width / screen_w : 0.0f;
        const float oy = length > 1.0e-5f ?  dx * (half_width / length) * overlay_screen_height / 240.0f : 0.5f;
        RndVtx q[4] = {
            {a->x + ox, a->y + oy, a->u, a->v, a->r, a->g, a->b, a->a},
            {b->x + ox, b->y + oy, b->u, b->v, b->r, b->g, b->b, b->a},
            {b->x - ox, b->y - oy, b->u, b->v, b->r, b->g, b->b, b->a},
            {a->x - ox, a->y - oy, a->u, a->v, a->r, a->g, a->b, a->a}
        };
        static const unsigned tri[6] = {0, 1, 2, 0, 2, 3};
        for (unsigned j = 0; j < 6; ++j)
            overlay_source[overlay_vertex_count++] = q[tri[j]];
    }
    batch->count = segments * 6u;
    overlay_dropped_vertices += (unsigned)count - segments * 2u;
}

void hle_3ds_gfx_2d_tris(const RndVtx *vertices, int count, const RndState *state)
{
    queue_2d(vertices, count, state, 0);
}

void hle_3ds_gfx_2d_lines(const RndVtx *vertices, int count, const RndState *state)
{
    queue_2d(vertices, count, state, 1);
}

void hle_3ds_gfx_sky_tris(const RndVtx *vertices, int count, const RndState *state)
{
    if (!gfx_ready || !vertices || !state || count <= 0) return;
    if (sky_batch_count >= HLE_3DS_SKY_BATCH_CAPACITY) {
        sky_dropped_vertices += (unsigned)count;
        return;
    }
    const unsigned capacity = HLE_3DS_SKY_VERTEX_CAPACITY - sky_vertex_count;
    unsigned n = (unsigned)count - (unsigned)count % 3u;
    if (n > capacity) n = capacity / 3u * 3u;
    if (!n) {
        sky_dropped_vertices += (unsigned)count;
        return;
    }
    Hle3ds2dBatch *batch = &sky_batches[sky_batch_count++];
    batch->first = sky_vertex_count;
    batch->count = n;
    batch->state = *state;
    batch->lines = 0;
    memcpy(sky_source + sky_vertex_count, vertices, (size_t)n * sizeof(*vertices));
    sky_vertex_count += n;
    sky_dropped_vertices += (unsigned)count - n;
}

static float colour_255(float value)
{
    return fminf(1.0f, fmaxf(0.0f, value * (1.0f / 255.0f)));
}

/* Exact equivalent of isfinite() on every attribute and near distance of a triangle: x - x is 0 for finite x
   and NaN for an infinity or NaN, and NaN survives the sum. Needs IEEE semantics (the 3DS build uses
   -fno-fast-math), and is much cheaper than 36 classification calls per triangle. */
static int triangle_finite(const W3dC3dVertex v[3])
{
    float zero = 0.0f;
    for (int j = 0; j < 3; ++j) {
        const float near = near_plane_distance(&v[j]);
        zero += (v[j].clip[0] - v[j].clip[0]) + (v[j].clip[1] - v[j].clip[1]) +
                (v[j].clip[2] - v[j].clip[2]) + (v[j].clip[3] - v[j].clip[3]) +
                (v[j].color[0] - v[j].color[0]) + (v[j].color[1] - v[j].color[1]) +
                (v[j].color[2] - v[j].color[2]) + (v[j].color[3] - v[j].color[3]) +
                (v[j].uv[0] - v[j].uv[0]) + (v[j].uv[1] - v[j].uv[1]) +
                (v[j].view_z - v[j].view_z) + (near - near);
    }
    return zero == 0.0f;
}

/* The shader applies the batch's UV scale and fog, so a world vertex is the converted vertex as is,
   with the position replaced where the CPU projected or clipped it. */
static inline void write_world_vertex(Hle3dsVertex *o, const float position[4], const W3dC3dVertex *v)
{
    memcpy(o, v, sizeof(*o));
    if (position != v->clip) memcpy(o->position, position, sizeof(o->position));
}

#if HLE_3DS_GPU_LIGHT
/* A GPU-lit batch: projection = screen x camera x world, plus the lighting of w3d_citro3d_convert_lit_range_gpu. */
static int lit_uniforms_active;
/* Per-world-pass shader flags. Citro3D marks its boolean block dirty even
   when writing the same value, so repeat batches can retain the GPU state. */
static int lit_shader_flags = -1;
static void set_lit_flags(unsigned flags)
{
    if (lit_shader_flags == (int)flags) return;
    C3D_BoolUnifSet(GPU_VERTEX_SHADER, lit_bool, (flags & 1u) != 0);
    C3D_BoolUnifSet(GPU_VERTEX_SHADER, skin_bool, (flags & 2u) != 0);
    C3D_BoolUnifSet(GPU_VERTEX_SHADER, obj_bool, (flags & 4u) != 0);
    lit_shader_flags = (int)flags;
}
/* Adjacent chunks/material passes often share the same transform. Reuse only
   the CPU matrix result; every GPU uniform write below is still issued. The
   cache is reset before each world's draw loop, where world_projection is fixed. */
static struct {
    int valid;
    float world[12], proj[16];
    C3D_Mtx combined;
} lit_transform_cache;
static void set_lit_uniforms(const W3dGpuLight *g)
{
    const float *w = g->world, *m = g->proj;
    /* world rows (model to view): row j = (w[j], w[3 + j], w[6 + j], w[9 + j]) */
    float wr[3][4];
    for (int j = 0; j < 3; ++j) { wr[j][0] = w[j]; wr[j][1] = w[3 + j]; wr[j][2] = w[6 + j]; wr[j][3] = w[9 + j]; }
    if (!lit_transform_cache.valid || memcmp(lit_transform_cache.world, w, sizeof g->world) ||
        memcmp(lit_transform_cache.proj, m, sizeof g->proj)) {
        C3D_Mtx camera_world;
        for (int i = 0; i < 4; ++i) {
            float r[4];
            for (int c = 0; c < 4; ++c)
                r[c] = m[i] * wr[0][c] + m[4 + i] * wr[1][c] + m[8 + i] * wr[2][c] + (c == 3 ? m[12 + i] : 0.0f);
            camera_world.r[i].x = r[0]; camera_world.r[i].y = r[1]; camera_world.r[i].z = r[2]; camera_world.r[i].w = r[3];
        }
        Mtx_Multiply(&lit_transform_cache.combined, &world_projection, &camera_world);
        memcpy(lit_transform_cache.world, w, sizeof g->world);
        memcpy(lit_transform_cache.proj, m, sizeof g->proj);
        lit_transform_cache.valid = 1;
    }
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_uniform, &lit_transform_cache.combined);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, viewz_uniform, wr[2][0], wr[2][1], wr[2][2], wr[2][3]);
    if (g->mode == 1) {                         /* GPU static: vertex colour + the material step only */
        C3D_FVUnifSet(GPU_VERTEX_SHADER, postmul_uniform, g->post_mul[0], g->post_mul[1], g->post_mul[2], g->post_mul[3]);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, postadd_uniform, g->post_add[0], g->post_add[1], g->post_add[2], 0.0f);
        set_lit_flags(4u);
        lit_uniforms_active = 1;
        return;
    }
    for (int j = 0; j < 3; ++j)
        C3D_FVUnifSet(GPU_VERTEX_SHADER, nrow_uniform + j, wr[j][0], wr[j][1], wr[j][2], 0.0f);
    for (int l = 0; l < 4; ++l) {
        C3D_FVUnifSet(GPU_VERTEX_SHADER, ldir_uniform + l, g->dir[l][0], g->dir[l][1], g->dir[l][2], 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, lcol_uniform + l, g->col[l][0], g->col[l][1], g->col[l][2], 0.0f);
    }
    C3D_FVUnifSet(GPU_VERTEX_SHADER, material_uniform, g->material[0], g->material[1], g->material[2], 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, base_uniform, g->base[0], g->base[1], g->base[2], 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, options_uniform, g->diffuse, g->alpha, 0.0f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, postmul_uniform, g->post_mul[0], g->post_mul[1], g->post_mul[2], g->post_mul[3]);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, postadd_uniform, g->post_add[0], g->post_add[1], g->post_add[2], 0.0f);
    if (g->skin) {
        /* 8 bones x 3 rows; a whole write is one 24-vector upload */
        C3D_FVec *rows = C3D_FVUnifWritePtr(GPU_VERTEX_SHADER, bones_uniform, 24);
        for (int r = 0; r < 24; ++r) {
            rows[r].x = g->bones[r][0]; rows[r].y = g->bones[r][1];
            rows[r].z = g->bones[r][2]; rows[r].w = g->bones[r][3];
        }
    }
    set_lit_flags(g->skin ? 3u : 1u);
    lit_uniforms_active = 1;
}
static void clear_lit_uniforms(void)
{
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_uniform, &world_projection);
    set_lit_flags(0u);
    lit_uniforms_active = 0;
}
#endif

static void set_batch_uniforms(float fog_a, float fog_b, float scale_u, float scale_v)
{
    C3D_FVUnifSet(GPU_VERTEX_SHADER, fog_uniform, fog_a, fog_b, 0.0f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uv_scale_uniform, scale_u, scale_v, 1.0f, 1.0f);
}

/* 2D state carries blend factors independently of vertex_alpha. */
static void apply_2d_blend(const RndState *state)
{
    static const GPU_BLENDFACTOR factors[12] = {
        GPU_ZERO, GPU_ZERO, GPU_ONE, GPU_SRC_COLOR, GPU_ONE_MINUS_SRC_COLOR, GPU_SRC_ALPHA,
        GPU_ONE_MINUS_SRC_ALPHA, GPU_DST_ALPHA, GPU_ONE_MINUS_DST_ALPHA, GPU_DST_COLOR,
        GPU_ONE_MINUS_DST_COLOR, GPU_SRC_ALPHA_SATURATE
    };
    const int src = state->src_blend >= 1 && state->src_blend <= 11 ? state->src_blend : 5;
    const int dst = state->dst_blend >= 1 && state->dst_blend <= 11 ? state->dst_blend : 6;
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, factors[src], factors[dst], factors[src], factors[dst]);
}

/* One screen's 2D overlay batches (screen 0 top, 1 bottom), in submission order. */
static void draw_overlay_batches(C3D_TexEnv *environment, unsigned screen)
{
    for (unsigned b = 0; b < overlay_batch_count; ++b) {
        const Hle3ds2dBatch *batch = &overlay_batches[b];
        if (batch->screen != screen) continue;
        const Hle3dsTexture *texture = NULL;
        if (batch->state.raster) {
            if (batch->state.raster >= hle_ram_end || hle_ram_end - batch->state.raster < 0x28u) {
                ++overlay_texture_omissions;
                continue;
            }
            /* Framebuffer feedback rasters have no sampleable PS2 pixels here.
               Omit them like the host renderer until feedback is implemented. */
            if (!gw(batch->state.raster + 0x04u)) {
                ++overlay_feedback_skipped;
                continue;
            }
            if (!hle_3ds_texture_prepare_2d(batch->state.raster)) {
                ++overlay_texture_omissions;
                continue;
            }
            texture = hle_3ds_texture_get_2d(batch->state.raster);
            if (!texture) {
                ++overlay_texture_omissions;
                continue;
            }
        }
        if (texture) {
            C3D_TexSetFilter((C3D_Tex *)&texture->tex,
                             (batch->state.filter == 2 || batch->state.filter == 4 || batch->state.filter == 6)
                                 ? GPU_LINEAR : GPU_NEAREST,
                             (batch->state.filter == 2 || batch->state.filter == 4 || batch->state.filter == 6)
                                 ? GPU_LINEAR : GPU_NEAREST);
            const GPU_TEXTURE_WRAP_PARAM wrap_u = batch->state.addr_u == 2 ? GPU_MIRRORED_REPEAT :
                batch->state.addr_u == 3 || batch->state.addr_u == 4 ? GPU_CLAMP_TO_EDGE : GPU_REPEAT;
            const GPU_TEXTURE_WRAP_PARAM wrap_v = batch->state.addr_v == 2 ? GPU_MIRRORED_REPEAT :
                batch->state.addr_v == 3 || batch->state.addr_v == 4 ? GPU_CLAMP_TO_EDGE : GPU_REPEAT;
            C3D_TexSetWrap((C3D_Tex *)&texture->tex, wrap_u, wrap_v);
            C3D_TexBind(1, (C3D_Tex *)&texture->tex);
            C3D_TexEnvSrc(environment, C3D_Both, GPU_TEXTURE1, GPU_PRIMARY_COLOR, 0);
            C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
            for (unsigned i = batch->first; i < batch->first + batch->count; ++i) {
                Hle3dsVertex *v = &overlay_vertex_buffer[i];
                v->uv[0] *= texture->uv_scale_u;
                v->uv[1] *= texture->uv_scale_v;
            }
        } else {
            C3D_TexBind(1, &blank_tex);
            C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
            C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
        }
        apply_2d_blend(&batch->state);
        C3D_DirtyTexEnv(environment);
        /* The bottom radar panel is the left 240x240 px; the framebuffer is portrait (240 x 320), so screen x is
           framebuffer y counted from the right edge (fb y = 320 - screen x). */
        if (batch->radar) C3D_SetScissor(GPU_SCISSOR_NORMAL, 0, 80, 240, 320);
        C3D_DrawArrays(GPU_TRIANGLES, (int)batch->first, (int)batch->count);
        if (batch->radar) C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    }
}


/* ---- touch controls overlay (ported from RESA-3DS): the three bottom-screen buttons while the touch pad is shown.
   The art is the shared GTA control PNG, cooked per part by hle/3ds/sa_touch_art.h (RGBA8, top-left origin). */
static C3D_Tex touch_art_tex[4];
static int touch_art_state;                 /* 0 = not tried, 1 = ready, -1 = unavailable */

static int touch_art_init(void)
{
    if (touch_art_state) return touch_art_state > 0;
    touch_art_state = -1;
    static const uint8_t morton_x[8] = {0x00, 0x01, 0x04, 0x05, 0x10, 0x11, 0x14, 0x15};
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned w = (unsigned)sa_touch_parts[i].w, h = (unsigned)sa_touch_parts[i].h;
        unsigned pw = 8, ph = 8;
        while (pw < w) pw <<= 1;
        while (ph < h) ph <<= 1;
        if (!C3D_TexInit(&touch_art_tex[i], (u16)pw, (u16)ph, GPU_RGBA8)) {
            LOG("touch overlay: texture %u init failed\n", i);
            return 0;
        }
        /* C3D_TexLoadImage only memcpys: PICA textures are tiled (8x8 Morton) and bottom-up, and the RGBA8 texel
           bytes are written as in hle_3ds_texture.c (the compacted A,B,G,R order, little-endian). */
        uint32_t *dst = (uint32_t *)C3D_Tex2DGetImagePtr(&touch_art_tex[i], 0, NULL);
        if (!dst) return 0;
        memset(dst, 0, (size_t)pw * ph * 4u);
        const uint8_t *src = sa_touch_parts[i].rgba;
        const unsigned tiles_x = pw >> 3;
        for (unsigned y = 0; y < h; ++y) {
            const uint32_t dy = ph - 1u - y;
            const uint32_t row_tile = (dy >> 3) * tiles_x;
            const uint32_t morton_y = (uint32_t)morton_x[dy & 7u] << 1;
            for (unsigned x = 0; x < w; ++x) {
                const uint8_t *c = src + ((size_t)y * w + x) * 4u;
                const uint32_t value = (uint32_t)c[3] | (uint32_t)c[2] << 8 | (uint32_t)c[1] << 16 | (uint32_t)c[0] << 24;
                const uint32_t index = (row_tile + (x >> 3)) * 64u + ((uint32_t)morton_x[x & 7u] | morton_y);
                dst[index] = value;
            }
        }
        C3D_TexFlush(&touch_art_tex[i]);
        C3D_TexSetFilter(&touch_art_tex[i], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&touch_art_tex[i], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    touch_art_state = 1;
    return 1;
}
static void draw_touch_overlay(C3D_TexEnv *environment)
{
    if (!bottom_active || !sa_touch_visible()) return;
    if (!touch_art_init()) return;
    const unsigned base = overlay_vertex_count;
    if (base + 24u > HLE_3DS_2D_VERTEX_CAPACITY) return;
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    static const float quad[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (unsigned i = 0; i < 4; ++i) {
        const float x0 = (float)sa_touch_parts[i].x, y0 = (float)sa_touch_parts[i].y;
        const float w = (float)sa_touch_parts[i].w, h = (float)sa_touch_parts[i].h;
        unsigned pw = 8, ph = 8;
        while (pw < (unsigned)w) pw <<= 1;
        while (ph < (unsigned)h) ph <<= 1;
        const float u1 = w / (float)pw, v1 = h / (float)ph;
        for (int k = 0; k < 6; ++k) {
            const int c = order[k];
            Hle3dsVertex *v = &overlay_vertex_buffer[base + i * 6u + (unsigned)k];
            const float px = x0 + quad[c][0] * w, py = y0 + quad[c][1] * h;   /* bottom-screen pixels, top-down */
            /* the bottom target matches the HUD only rotated 180 degrees (see hle_3ds_screen_position's bottom scale) */
            v->position[0] = 320.0f - px;
            v->position[1] = py;
            v->position[2] = 0.5f;
            v->position[3] = 1.0f;
            v->color[0] = v->color[1] = v->color[2] = v->color[3] = 1.0f;
            v->uv[0] = quad[c][0] * u1;
            v->uv[1] = quad[c][1] * v1;   /* PICA sampling: u runs right-to-left over these tiles, v top-down */
            v->view_z = 0.0f;
        }
    }
    overlay_vertex_count = base + 24u;                     /* the frame-end cache flush covers these too */
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C3D_TexEnvSrc(environment, C3D_Both, GPU_TEXTURE1, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    for (unsigned i = 0; i < 4; ++i) {
        C3D_TexBind(1, &touch_art_tex[i]);
        C3D_DirtyTexEnv(environment);
        C3D_DrawArrays(GPU_TRIANGLES, (int)(base + i * 6u), 6);
    }
}
void hle_cdasync_shutdown(void) __attribute__((weak));

extern volatile int hle_3ds_suspended;          /* set by the APT hooks while the HOME Menu has the app parked */

/* APT hooks: the system parks the app on HOME, lid close and the power button. The main thread blocks inside
   aptMainLoop while that lasts, but the reader thread on core 2 and the hang watchdog do not, and they touch the FS
   service and the log - the two things that must be left alone while the app is suspended (hardware: ErrDisp on the
   HOME button). The hooks only flip a flag; the threads themselves stand down. */
static void suspend_hook(APT_HookType hook, void *param)
{
    (void)param;
    switch (hook) {
    case APTHOOK_ONSUSPEND:
    case APTHOOK_ONSLEEP:
        __atomic_store_n(&hle_3ds_suspended, 1, __ATOMIC_RELEASE);
        LOG("3DS APT: %s - the disc reader and the hang watchdog stand down\n",
            hook == APTHOOK_ONSLEEP ? "sleep" : "suspend");
        hle_plat_log_flush();
        break;
    case APTHOOK_ONRESTORE:
    case APTHOOK_ONWAKEUP:
        __atomic_store_n(&hle_3ds_suspended, 0, __ATOMIC_RELEASE);
        LOG("3DS APT: %s - resumed\n", hook == APTHOOK_ONWAKEUP ? "wakeup" : "restore");
        break;
    case APTHOOK_ONEXIT:
        LOG("3DS APT: close requested from the HOME Menu\n");
        hle_plat_log_flush();
        break;
    default:
        break;
    }
}

/* Closing from the HOME Menu. b116 hardware froze then crashed here when exit(0) ran with the disc reader still on
   core 2, so the reader is stopped first. b190 also parked the reader and the hang watchdog during APT suspend and the
   crash survived, which moves the suspect to the rest of the teardown: ndspExit and C3D_Fini/gfxExit run while the
   system still has the app suspended. b191 stops here instead - statistics, log flush, aptExit, and the process ends
   without touching the GPU or the DSP. The statistics are printed first so nothing is lost. */
static void quit_to_home(void)
{
    LOG("HOME Menu close request: stopping the disc reader, then exiting without GPU/DSP teardown\n");
    hle_plat_log_flush();
    if (hle_cdasync_shutdown) {
        hle_cdasync_shutdown();
        LOG("HOME Menu close: the disc reader has stopped\n");
    }
    hle_disc_report();                     /* statistics while the disc service is still alive */
    hle_plat_log_flush();
    aptExit();                             /* give the APT session back, as libctru does at the end of main() */
    svcExitProcess();                      /* no atexit handlers, no NDSP/C3D shutdown on a suspended app */
}

/* Frame-time histogram (x_framehist=1): the tail is what a player feels, and the 120-frame timing lines average it away.
   Buckets are 1 ms wide up to 255 ms; the report gives the percentiles and the share of frames over the 25 Hz budget. */
static uint64_t hist_last_tick;
static uint32_t hist_bucket[256];
static uint32_t hist_frames, hist_worst;
static int hist_on = -1;

static void hist_report(void)
{
    uint32_t cum = 0, p50 = 0, p90 = 0, p99 = 0, p999 = 0, over = 0;
    for (unsigned d = 0; d < 256; ++d) {
        const uint32_t n = hist_bucket[d];
        if (!n) continue;
        const uint32_t before = cum;
        cum += n;
        if (!p50 && cum * 2 >= hist_frames) p50 = d;
        if (!p90 && cum * 10 >= hist_frames * 9u) p90 = d;
        if (!p99 && cum * 100 >= hist_frames * 99u) p99 = d;
        if (!p999 && cum * 1000 >= hist_frames * 999u) p999 = d;
        if (d > 40) over += n;
        (void)before;
    }
    LOG("frame hist: %u frames, p50 %u ms p90 %u p99 %u p99.9 %u worst %u | over 40 ms: %u (%.2f%%)\n",
        hist_frames, p50, p90, p99, p999, hist_worst, over, hist_frames ? 100.0 * over / hist_frames : 0.0);
    memset(hist_bucket, 0, sizeof hist_bucket);
    hist_frames = 0;
    hist_worst = 0;
}

static void hist_tick(void)
{
    if (hist_on < 0) hist_on = hle_x_opt("framehist", 0);
    if (!hist_on) return;
    const uint64_t t = svcGetSystemTick();
    if (hist_last_tick) {
        uint32_t dt = (uint32_t)((t - hist_last_tick) / (SYSCLOCK_ARM11 / 1000u));
        if (dt > 255) dt = 255;
        if (dt > hist_worst) hist_worst = dt;
        hist_bucket[dt]++;
        if (++hist_frames >= 600) hist_report();
    }
    hist_last_tick = t;
}

void hle_3ds_gfx_present(void)
{
    if (!gfx_ready) return;
    hist_tick();
    /* HOME Menu, power button and lid close are only handled inside aptMainLoop (it blocks while the game is suspended);
       without it the HOME button did nothing on hardware. false = the user closed the game from the HOME Menu. */
    if (!aptMainLoop()) quit_to_home();
    /* GTA SA flips without drawing anything when it skips a render (about 1 main-loop iteration in 4 on hardware).
       The PS2 keeps showing the last picture; presenting here would show only the clear colour for a frame and blank
       the bottom-screen HUD (the radar flicker). Keep the previous frame on both screens instead. A colour clear alone
       does not count as drawing: the skipped iterations still clear. */
    if (presented_content && !overlay_batch_count && !sky_batch_count &&
        w3d_citro3d_frame_batch_count() <= 0 && w3d_citro3d_frame_vertex_count() <= 0) {
        ++empty_presents_skipped;
#if HLE_3DS_PROF
        ++wd_frames;
#endif
        overlay_vertex_count = overlay_dropped_vertices = overlay_texture_omissions = overlay_feedback_skipped = 0;
        sky_vertex_count = sky_dropped_vertices = 0;
        w3d_citro3d_frame_reset();
        return;
    }
    /* Wait for the previous frame's GPU work BEFORE the CPU rewrites the shared vertex buffers below. Without
       C3D_FRAME_NONBLOCK, C3D_FrameBegin always waits for the GPU; C3D_FRAME_SYNCDRAW would add C3D_FrameSync, the
       60 Hz frame-rate wait, which only costs time (~half a vblank per frame) while frames take far longer than
       16.7 ms. */
    const uint64_t tick_pre = svcGetSystemTick();
    hle_3ds_stage = 1;
    C3D_FrameBegin(0);
    hle_3ds_stage = 2;
    const uint64_t tick_begin = svcGetSystemTick();
    hle_3ds_texture_gpu_synced();
    /* The previous present's GPU work is done: vertex-cache entries pinned two frames ago (drawn in place by it) may
       be evicted from now on. Counting frames here, not in the empty-flip path, keeps the pin tied to this wait. */
    w3d_citro3d_cache_new_frame();
    const W3dC3dVertex *source = w3d_citro3d_frame_vertices();
    const int source_count = w3d_citro3d_frame_vertex_count();
    const W3dC3dBatch *batches = w3d_citro3d_frame_batches();
    const int batch_count = w3d_citro3d_frame_batch_count();
#if HLE_3DS_CULL_DIAG
    unsigned cull_none_batches = 0, cull_back_batches = 0, cull_front_batches = 0, cull_other_batches = 0;
    unsigned cull_triangles = 0;
    for (int b = 0; b < batch_count; ++b) {
        const W3dC3dBatch *batch = &batches[b];
        if (!batch->vertex_count) continue;
        if (batch->state.cull == 0) ++cull_none_batches;
        else if (batch->state.cull == 1) ++cull_back_batches;
        else if (batch->state.cull == 2) ++cull_front_batches;
        else ++cull_other_batches;
        if (batch->state.cull) cull_triangles += batch->vertex_count / 3u;
    }
#endif
    input_triangles = source_count > 0 ? (unsigned)source_count / 3u : 0;
    for (int b = 0; b < batch_count; ++b)             /* vertex-cache batches are not in the frame buffer */
        if (batches[b].src) input_triangles += batches[b].vertex_count / 3u;
    drawn_triangles = dropped_w = 0;
    near_clipped_triangles = near_rejected_triangles = capacity_dropped_triangles = 0;
#if HLE_3DS_TEXTURE_COLOR_DEBUG
    if (input_triangles && !uv_probe_logged) {
        const int probe_batches = batch_count < 8 ? batch_count : 8;
        for (int b = 0; b < probe_batches; ++b) {
            const W3dC3dBatch *batch = &batches[b];
            if (batch->src) continue;                    /* a vertex-cache batch: not in source[] */
            unsigned end = batch->first_vertex + batch->vertex_count;
            if (end > (unsigned)source_count) end = (unsigned)source_count;
            float umin = 1.0e30f, umax = -1.0e30f, vmin = 1.0e30f, vmax = -1.0e30f;
            unsigned rmin = 255, rmax = 0, gmin = 255, gmax = 0, bmin = 255, bmax = 0;
            for (unsigned i = batch->first_vertex; i < end; ++i) {
                if (source[i].uv[0] < umin) umin = source[i].uv[0];
                if (source[i].uv[0] > umax) umax = source[i].uv[0];
                if (source[i].uv[1] < vmin) vmin = source[i].uv[1];
                if (source[i].uv[1] > vmax) vmax = source[i].uv[1];
                const unsigned r = (unsigned)(fminf(1.0f, fmaxf(0.0f, source[i].color[0])) * 255.0f + 0.5f);
                const unsigned g = (unsigned)(fminf(1.0f, fmaxf(0.0f, source[i].color[1])) * 255.0f + 0.5f);
                const unsigned bl = (unsigned)(fminf(1.0f, fmaxf(0.0f, source[i].color[2])) * 255.0f + 0.5f);
                if (r < rmin) rmin = r;
                if (r > rmax) rmax = r;
                if (g < gmin) gmin = g;
                if (g > gmax) gmax = g;
                if (bl < bmin) bmin = bl;
                if (bl > bmax) bmax = bl;
            }
            const Hle3dsTexture *texture = batch->raster ? hle_3ds_texture_get(batch->raster) : NULL;
            LOG("Citro3D UV probe %d: raster=%08x n=%u uv=[%.5f..%.5f, %.5f..%.5f] "
                "vcol=%u-%u/%u-%u/%u-%u tex=%ux%u uvscale=%.3f/%.3f\n",
                b, batch->raster, end - batch->first_vertex, umin, umax, vmin, vmax,
                rmin, rmax, gmin, gmax, bmin, bmax,
                texture ? texture->image_width : 0u, texture ? texture->image_height : 0u,
                texture ? texture->uv_scale_u : 0.0f, texture ? texture->uv_scale_v : 0.0f);
        }
        uv_probe_logged = 1;
        hle_plat_log_flush();
    }
#endif
    int output_count = 0;
    for (int b = 0; b < batch_count; ++b) {
        const W3dC3dBatch *batch = &batches[b];
        unsigned source_end = batch->first_vertex + batch->vertex_count;
        if (!batch->src && source_end > (unsigned)source_count) source_end = (unsigned)source_count;
        const unsigned output_first = (unsigned)output_count;
        batch_ranges[b].ext = NULL;
#if HLE_3DS_GPU_CLIP
#if HLE_3DS_GPU_LIGHT && HLE_3DS_ZERO_COPY
        /* a vertex-cache hit that would be copied as is: draw it from the entry (linear memory, flushed when stored,
           pinned until the GPU is past this frame) */
        if (batch->src && gpu_batch_copies_as_is(batch->screen, batch->state.fog) && batch->vertex_count >= 3u) {
            const unsigned n = batch->vertex_count / 3u * 3u;
            drawn_triangles += n / 3u;
            batch_ranges[b].first = 0;
            batch_ranges[b].count = n;
            batch_ranges[b].ext = batch->src;
            continue;
        }
#endif
        /* A batch whose conversion saw only finite values, and no vertex behind the near plane when fogged, would
           take the copy-as-is branch below for every triangle: copy it in one block instead. */
        if (gpu_batch_copies_as_is(batch->screen, batch->state.fog) && source_end > batch->first_vertex) {
            const unsigned n = (source_end - batch->first_vertex) / 3u * 3u;
            if (n <= W3D_C3D_FRAME_VERTEX_CAPACITY - (unsigned)output_count) {
                memcpy(&vertex_buffer[output_count], batch->src ? batch->src : &source[batch->first_vertex],
                       (size_t)n * sizeof(*vertex_buffer));   /* src: a vertex-cache entry, pinned for this frame */
                output_count += (int)n;
                drawn_triangles += n / 3u;
                batch_ranges[b].first = output_first;
                batch_ranges[b].count = n;
                continue;
            }
        }
        if (batch->gpu_light >= 0) {                     /* no room: GPU-lit vertices are not clip coordinates */
            capacity_dropped_triangles += batch->vertex_count / 3u;
            batch_ranges[b].first = output_first;
            batch_ranges[b].count = 0;
            continue;
        }
#endif
        for (unsigned i = batch->first_vertex; i + 2u < source_end; i += 3u) {
            const W3dC3dVertex *in = &source[i];
            if (!triangle_finite(in)) { ++dropped_w; continue; }
#if HLE_3DS_GPU_CLIP
            /* Fog is a projective texture coordinate built from fog(view_z)*W in the shader.
               GPU-generated near intersections cannot recompute it. Preserve CPU fog there. */
            if (!gpu_fog_needs_cpu_clip(batch->state.fog, near_plane_distance(&in[0]),
                                       near_plane_distance(&in[1]), near_plane_distance(&in[2]))) {
                if (output_count + 3 > W3D_C3D_FRAME_VERTEX_CAPACITY) { ++capacity_dropped_triangles; continue; }
                for (int j = 0; j < 3; ++j)
                    write_world_vertex(&vertex_buffer[output_count++], in[j].clip, &in[j]);
                ++drawn_triangles;
                continue;
            }
#else
            if (near_plane_distance(&in[0]) >= 0.0f && near_plane_distance(&in[1]) >= 0.0f &&
                near_plane_distance(&in[2]) >= 0.0f) {
                /* Common case: wholly in front of the near plane. */
                if (output_count + 3 > W3D_C3D_FRAME_VERTEX_CAPACITY) { ++capacity_dropped_triangles; continue; }
                float positions[3][4];
                if (!hle_3ds_homogeneous_position(in[0].clip, positions[0]) ||
                    !hle_3ds_homogeneous_position(in[1].clip, positions[1]) ||
                    !hle_3ds_homogeneous_position(in[2].clip, positions[2])) { ++dropped_w; continue; }
                for (int j = 0; j < 3; ++j)
                    write_world_vertex(&vertex_buffer[output_count++], positions[j], &in[j]);
                ++drawn_triangles;
                continue;
            }
#endif
            W3dC3dVertex triangle[3] = {in[0], in[1], in[2]};
            W3dC3dVertex clipped[4];
            int crossed = 0;
            const unsigned clipped_count = clip_triangle_near(triangle, clipped, &crossed);
            if (!clipped_count) {
                ++near_rejected_triangles;
                continue;
            }
            if (crossed) ++near_clipped_triangles;
            for (unsigned fan = 1; fan + 1u < clipped_count; ++fan) {
                const W3dC3dVertex *fan_vertices[3] = {&clipped[0], &clipped[fan], &clipped[fan + 1u]};
                if (output_count + 3 > W3D_C3D_FRAME_VERTEX_CAPACITY) {
                    ++capacity_dropped_triangles;
                    continue;
                }
                int valid = 1;
                float positions[3][4];
                for (int j = 0; j < 3; ++j)
                    if (!hle_3ds_homogeneous_position(fan_vertices[j]->clip, positions[j])) valid = 0;
                if (!valid) {
                    ++dropped_w;
                    continue;
                }
                for (int j = 0; j < 3; ++j) {
#if HLE_3DS_GPU_CLIP
                    const float *position = fan_vertices[j]->clip;
#else
                    const float *position = positions[j];
#endif
                    write_world_vertex(&vertex_buffer[output_count++], position, fan_vertices[j]);
                }
                ++drawn_triangles;
            }
        }
        batch_ranges[b].first = output_first;
        batch_ranges[b].count = (unsigned)output_count - output_first;
    }

    for (unsigned i = 0; i < sky_vertex_count; ++i) {
        const RndVtx *source_2d = &sky_source[i];
        Hle3dsVertex *target = &sky_vertex_buffer[i];
        /* OrthoTilt and DepthMap map input one to far window depth zero. */
        hle_3ds_screen_position(source_2d->x, source_2d->y, (float)overlay_screen_width,
                                (float)overlay_screen_height, 1.0f, target->position);
        target->color[0] = colour_255(source_2d->r);
        target->color[1] = colour_255(source_2d->g);
        target->color[2] = colour_255(source_2d->b);
        target->color[3] = colour_255(source_2d->a);
        target->uv[0] = source_2d->u;
        target->uv[1] = source_2d->v;
        target->view_z = 0.0f;
    }
    for (unsigned b = 0; b < overlay_batch_count; ++b)
    for (unsigned i = overlay_batches[b].first; i < overlay_batches[b].first + overlay_batches[b].count; ++i) {
        const RndVtx *source_2d = &overlay_source[i];
        Hle3dsVertex *target = &overlay_vertex_buffer[i];
        hle_3ds_screen_position(source_2d->x, source_2d->y, (float)overlay_screen_width,
                                (float)overlay_screen_height, 0.5f, target->position);
        if (overlay_batches[b].screen) target->position[0] *= 320.0f / 400.0f;   /* bottom screen: 320 px wide */
        target->color[0] = colour_255(source_2d->r);
        target->color[1] = colour_255(source_2d->g);
        target->color[2] = colour_255(source_2d->b);
        target->color[3] = colour_255(source_2d->a);
        target->uv[0] = source_2d->u;
        target->uv[1] = source_2d->v;
        target->view_z = 0.0f;
    }

    C3D_RenderTargetClear(top, C3D_CLEAR_ALL, current_clear_color, 0);
    C3D_FrameDrawOn(top);
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    fog_environment(0, 0);
    C3D_BufInfo *buffers = C3D_GetBufInfo();
    C3D_CullFace(GPU_CULL_NONE);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_uniform, &display_projection);
    set_batch_uniforms(0.0f, 1.0f, 1.0f, 1.0f);              /* 2D passes: no fog, UVs as given */
    C3D_TexEnv *environment = C3D_GetTexEnv(0);
    if (sky_vertex_count && HLE_3DS_SKY_PASS) {
        BufInfo_Init(buffers);
        BufInfo_Add(buffers, sky_vertex_buffer, sizeof(Hle3dsVertex), 4, 0x3210);
        C3D_SetBufInfo(buffers);
        C3D_CullFace(GPU_CULL_NONE);
        /* Let the gradient fill only untouched far-depth pixels; this remains correct if Citro3D
           submits this queued pass after opaque world batches. */
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_COLOR);
        C3D_AlphaTest(false, GPU_GREATER, 0);
        C3D_TexBind(1, &blank_tex);
        C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
        C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
        for (unsigned b = 0; b < sky_batch_count; ++b) {
            const Hle3ds2dBatch *batch = &sky_batches[b];
            apply_2d_blend(&batch->state);
            C3D_DirtyTexEnv(environment);
            C3D_DrawArrays(GPU_TRIANGLES, (int)batch->first, (int)batch->count);
        }
    }
    hle_3ds_stage = 3;
    const uint64_t tick_draw0 = svcGetSystemTick();   /* split of the submit time: world draw calls vs the rest */
    BufInfo_Init(buffers);
    BufInfo_Add(buffers, vertex_buffer, sizeof(Hle3dsVertex), 4, 0x3210);
    /* Init/Add mutate the descriptor; Set marks the new binding dirty after
       the preceding draw consumed GetBufInfo's original dirty flag. */
    C3D_SetBufInfo(buffers);
    const void *bound_buffer = vertex_buffer;
#if HLE_3DS_GPU_CLIP
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_uniform, &world_projection);
    C3D_DepthMap(true, 1.0f, 1.0f);
#endif
    /* Fixed-function state equal to the previous batch's is not set again: every Citro3D setter marks its block dirty
       and the next draw re-emits it (the fog stage even re-inits a tex env and rebinds the ramp). Reset here, so the
       first batch sets everything after the sky / 2D setup above. Uniforms are not cached (measured no gain). */
#if HLE_3DS_GPU_LIGHT
    lit_transform_cache.valid = 0;
    lit_shader_flags = -1;
#endif
    struct {
        int valid;
        GPU_CULLMODE cull;
        int depth_on, depth_func, depth_write;
        int atest;
        int blend, src, dst;
        const void *tex, *tex_data;              /* the C3D_Tex and what TexBind sent of it: a slot re-decoded */
        u32 tex_dim;                             /* during this pass is a new image in the same object */
        int tex_fmt;
        int linear, wrap_u, wrap_v;
        int fog;
        uint32_t fog_color;
    } last = {0};
    for (int b = 0; b < batch_count; ++b) {
        const W3dC3dBatch *batch = &batches[b];
        const Hle3dsBatchRange range = batch_ranges[b];
        if (!range.count) continue;
        const void *want_buffer = range.ext ? range.ext : (const void *)vertex_buffer;
        if (want_buffer != bound_buffer) {             /* a cache entry drawn in place, or back to the frame buffer */
            BufInfo_Init(buffers);
            BufInfo_Add(buffers, want_buffer, sizeof(Hle3dsVertex), 4, 0x3210);
            C3D_SetBufInfo(buffers);
            bound_buffer = want_buffer;
        }

        const GPU_CULLMODE cull = batch_cull_mode(&batch->state);
        if (!last.valid || cull != last.cull) { C3D_CullFace(cull); last.cull = cull; }
        const HleDepthState depth = hle_3ds_depth_state(batch->state.ztest, batch->state.zwrite);
        const GPU_TESTFUNC depth_func = depth.func == HLE_DEPTH_GREATER ? GPU_GREATER :
            depth.func == HLE_DEPTH_GEQUAL ? GPU_GEQUAL : GPU_ALWAYS;
        if (!last.valid || depth.enabled != last.depth_on || (int)depth_func != last.depth_func ||
            depth.write != last.depth_write) {
            C3D_DepthTest(depth.enabled, depth_func, depth.write ? GPU_WRITE_ALL : GPU_WRITE_COLOR);
            last.depth_on = depth.enabled; last.depth_func = (int)depth_func; last.depth_write = depth.write;
        }
        if (!last.valid || batch->state.atest != last.atest) {
            C3D_AlphaTest(batch->state.atest != 0,
                          batch->state.atest == 2 ? GPU_GEQUAL : batch->state.atest == 3 ? GPU_LESS : GPU_GREATER,
                          batch->state.atest == 2 ? 128 : batch->state.atest == 3 ? 128 : 0);
            last.atest = batch->state.atest;
        }
        {
            const int blend = batch->state.blend != 0;
            const int src = !blend ? 0 : batch->state.src_blend >= 1 && batch->state.src_blend <= 11 ? batch->state.src_blend : 5;
            const int dst = !blend ? 0 : batch->state.dst_blend >= 1 && batch->state.dst_blend <= 11 ? batch->state.dst_blend : 6;
            if (!last.valid || blend != last.blend || src != last.src || dst != last.dst) {
                static const GPU_BLENDFACTOR factor_map[12] = {
                    GPU_ZERO, GPU_ZERO, GPU_ONE, GPU_SRC_COLOR, GPU_ONE_MINUS_SRC_COLOR, GPU_SRC_ALPHA,
                    GPU_ONE_MINUS_SRC_ALPHA, GPU_DST_ALPHA, GPU_ONE_MINUS_DST_ALPHA, GPU_DST_COLOR,
                    GPU_ONE_MINUS_DST_COLOR, GPU_SRC_ALPHA_SATURATE
                };
                if (blend)
                    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, factor_map[src], factor_map[dst],
                                   factor_map[src], factor_map[dst]);
                else
                    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
                last.blend = blend; last.src = src; last.dst = dst;
            }
        }
#if HLE_3DS_TEXTURE_COLOR_DEBUG
        /* Diagnostic capture mode: isolate decoded texture sampling from PS2 vertex/material colour. */
        C3D_AlphaTest(false, GPU_GREATER, 0);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
#endif
#if HLE_3DS_DISABLE_DEPTH_DEBUG
        /* Diagnostic capture mode: keep hidden source triangles visible while checking the GPU texture path. */
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
#endif

        const Hle3dsTexture *texture = batch->raster ? hle_3ds_texture_get(batch->raster) : NULL;
        const void *bound_tex = texture ? (const void *)&texture->tex : (const void *)&blank_tex;
        const int linear = batch->filter == 2 || batch->filter == 4 || batch->filter == 6;
        const GPU_TEXTURE_WRAP_PARAM wrap_u = batch->address_u == 2 ? GPU_MIRRORED_REPEAT :
            batch->address_u == 3 || batch->address_u == 4 ? GPU_CLAMP_TO_EDGE : GPU_REPEAT;
        const GPU_TEXTURE_WRAP_PARAM wrap_v = batch->address_v == 2 ? GPU_MIRRORED_REPEAT :
            batch->address_v == 3 || batch->address_v == 4 ? GPU_CLAMP_TO_EDGE : GPU_REPEAT;
        if (!last.valid || bound_tex != last.tex ||
            (texture && (linear != last.linear || (int)wrap_u != last.wrap_u || (int)wrap_v != last.wrap_v ||
                         texture->tex.data != last.tex_data || texture->tex.dim != last.tex_dim ||
                         (int)texture->tex.fmt != last.tex_fmt))) {
            const int was_textured = last.valid && last.tex != (const void *)&blank_tex;
            if (texture) {
                C3D_TexSetFilter((C3D_Tex *)&texture->tex, linear ? GPU_LINEAR : GPU_NEAREST, linear ? GPU_LINEAR : GPU_NEAREST);
                C3D_TexSetWrap((C3D_Tex *)&texture->tex, wrap_u, wrap_v);
                /* C3D_TexBind takes unit index 0..2; GPU_TEXUNIT0 is a bit mask (1). */
                C3D_TexBind(1, (C3D_Tex *)&texture->tex);
            } else {
                C3D_TexBind(1, &blank_tex);
            }
            /* the combiner stage only changes between textured and untextured batches */
            if (!last.valid || was_textured != (texture != NULL)) {
                if (texture) {
#if HLE_3DS_TEXTURE_COLOR_DEBUG
                    C3D_TexEnvSrc(environment, C3D_Both, GPU_TEXTURE1, 0, 0);
                    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
#else
                    C3D_TexEnvSrc(environment, C3D_Both, GPU_TEXTURE1, GPU_PRIMARY_COLOR, 0);
                    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
#endif
                } else {
                    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
                    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
                }
                /* GetTexEnv marks it dirty once; subsequent direct edits need to invalidate the stage again. */
                C3D_DirtyTexEnv(environment);
            }
            last.tex = bound_tex; last.linear = linear; last.wrap_u = (int)wrap_u; last.wrap_v = (int)wrap_v;
            last.tex_data = texture ? texture->tex.data : NULL;
            last.tex_dim = texture ? texture->tex.dim : 0;
            last.tex_fmt = texture ? (int)texture->tex.fmt : -1;
        }
#if HLE_3DS_TEXTURE_COLOR_DEBUG
        const int fog_on = 0;
        const uint32_t fog_color = 0;
#else
        const int fog_on = batch->state.fog != 0;
        const uint32_t fog_color = fog_on ? batch->state.fog_color : 0;
#endif
        if (!last.valid || fog_on != last.fog || fog_color != last.fog_color) {
            fog_environment(fog_on, fog_color);
            last.fog = fog_on; last.fog_color = fog_color;
        }
        last.valid = 1;
#if HLE_3DS_TEXTURE_COLOR_DEBUG || HLE_3DS_DISABLE_DEPTH_DEBUG
        last.valid = 0;                                     /* the diagnostic overrides above set state behind the cache */
#endif
        float fog_a, fog_b;
        hle_3ds_fog_linear(batch->state.fog, batch->far_z, batch->fog_z, &fog_a, &fog_b);
        set_batch_uniforms(fog_a, fog_b, texture ? texture->uv_scale_u : 1.0f, texture ? texture->uv_scale_v : 1.0f);
#if HLE_3DS_GPU_LIGHT
        const W3dGpuLight *light = w3d_citro3d_frame_gpu_light(batch->gpu_light);
        if (light) set_lit_uniforms(light);
        else if (lit_uniforms_active) clear_lit_uniforms();
#endif
        C3D_DrawArrays(GPU_TRIANGLES, (int)range.first, (int)range.count);
    }
#if HLE_3DS_GPU_LIGHT
    if (lit_uniforms_active) clear_lit_uniforms();
#endif
    submit_draw_ticks += svcGetSystemTick() - tick_draw0;

    fog_environment(0, 0);
    set_batch_uniforms(0.0f, 1.0f, 1.0f, 1.0f);
#if HLE_3DS_GPU_CLIP
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_uniform, &display_projection);
    C3D_DepthMap(true, -1.0f, 0.0f);
#endif
    C3D_CullFace(GPU_CULL_NONE);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(false, GPU_GREATER, 0);
    /* Keep 2D array indices small. A busy PS2 frame can already use over 65K
       world vertices, beyond the practical index range used by PICA draws. */
    BufInfo_Init(buffers);
    BufInfo_Add(buffers, overlay_vertex_buffer, sizeof(Hle3dsVertex), 4, 0x3210);
    C3D_SetBufInfo(buffers);
    draw_overlay_batches(environment, 0);
    /* Read-and-clear: the HUD draw sets this when the help/tip box is drawn, and the present consumes it. */
    const int help_up = hle_hud_help_frame;
    hle_hud_help_frame = 0;
    if (bottom_active) {
        unsigned bottom_batches = 0, radar_batches = 0;
        for (unsigned b = 0; b < overlay_batch_count; ++b) {
            bottom_batches += overlay_batches[b].screen;
            radar_batches += overlay_batches[b].radar;
        }
        if (!bottom_batches) ++bottom_empty_presents;
        /* The game occasionally leaves the radar out of a frame's HUD (hardware: the minimap flicker reported with
           the "Follow the 'CJ' icon" suggestion). The PS2 keeps the previous framebuffer, so the bottom target is
           left alone - always while a tip is on the screen, otherwise for a couple of presents; a screen that really
           has no radar (cutscene, menu) still goes black once the hold expires. */
        int hold = 0;
        if (radar_batches) {
            bottom_hud_gap = 0;
        } else {
            if (radar_had) ++radar_lost_presents;
            if (radar_had && (help_up || bottom_hud_gap < HLE_3DS_BOTTOM_HUD_HOLD)) {
                ++bottom_hud_gap;
                ++bottom_hud_held;
                hold = 1;
            }
        }
        if (!hold) {
            /* This target has no depth allocation. Citro3D 1.7.1 does not mask
               C3D_CLEAR_DEPTH for a NULL depth buffer before queuing a GX fill. */
            C3D_RenderTargetClear(bottom, C3D_CLEAR_COLOR, HLE_3DS_RGBA8(0, 0, 0, 0xFF), 0);
            C3D_FrameDrawOn(bottom);
            C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_uniform, &bottom_projection);
            draw_overlay_batches(environment, 1);
            draw_touch_overlay(environment);
            radar_had = radar_batches ? 1u : 0u;
        }
    }
    if (!overlay_diag_logged && present_count >= (HLE_3DS_CAPTURE_START_FRAME ? HLE_3DS_CAPTURE_START_FRAME : 1680u)) {
        const unsigned limit = overlay_batch_count < 12u ? overlay_batch_count : 12u;
        for (unsigned b = 0; b < limit; ++b) {
            const Hle3ds2dBatch *batch = &overlay_batches[b];
            if (!batch->count) continue;
            const RndVtx *v = &overlay_source[batch->first];
            LOG("Citro3D 2D probe batch %u/%u: n=%u raster=%08x blend=%u/%u alpha=%u filter=%u "
                "first=(%.2f,%.2f uv %.3f,%.3f rgba %.1f,%.1f,%.1f,%.1f)\n",
                b, overlay_batch_count, batch->count, batch->state.raster, batch->state.src_blend,
                batch->state.dst_blend, batch->state.vertex_alpha, batch->state.filter,
                v->x, v->y, v->u, v->v, v->r, v->g, v->b, v->a);
        }
        overlay_diag_logged = 1;
    }
    if (present_count >= 1678u && present_count <= 1682u) {
        const float cmd_usage = C3D_GetCmdBufUsage();
        const unsigned cmd_usage_milli = cmd_usage > 0.0f ? (unsigned)(cmd_usage * 1000.0f) : 0u;
        LOG("Citro3D boundary frame %u pre-end: cmd=%u/1000 world=%d batches=%d overlay=%u/%u\n",
            present_count, cmd_usage_milli, source_count, batch_count, overlay_vertex_count, overlay_batch_count);
        hle_plat_log_flush();
    }
    /* The GPU reads the vertex buffers from memory, not through the CPU's data cache: write the frame's vertices back
       before the command list runs (Azahar has no cache model, so a missing flush never showed there). */
    hle_3ds_stage = 5;
    if (output_count > 0) GSPGPU_FlushDataCache(vertex_buffer, (u32)output_count * sizeof(*vertex_buffer));
    if (sky_vertex_count) GSPGPU_FlushDataCache(sky_vertex_buffer, (u32)sky_vertex_count * sizeof(*sky_vertex_buffer));
    if (overlay_vertex_count)
        GSPGPU_FlushDataCache(overlay_vertex_buffer, (u32)overlay_vertex_count * sizeof(*overlay_vertex_buffer));
    const uint64_t tick_submit = svcGetSystemTick();
    C3D_FrameEnd(0);
    hle_3ds_stage = 0;
#if HLE_3DS_PROF
    ++wd_frames;
#endif
    {
        static uint64_t acc_wait, acc_submit, acc_end, acc_gap, last_end; static unsigned acc_n;
        const uint64_t tick_end = svcGetSystemTick();
        acc_wait += tick_begin - tick_pre; acc_submit += tick_submit - tick_begin; acc_end += tick_end - tick_submit;
        if (last_end) acc_gap += tick_pre - last_end;
        last_end = tick_end;
        if (++acc_n == 120u) {
            const double ms = 1000.0 / (double)SYSCLOCK_ARM11 / 120.0;
            LOG("Citro3D timing (120 frames, ms/frame): between-presents %.1f FrameBegin-wait %.1f submit %.1f (world draw "
                "calls %.1f) FrameEnd %.1f\n", (double)acc_gap * ms, (double)acc_wait * ms, (double)acc_submit * ms,
                (double)submit_draw_ticks * ms, (double)acc_end * ms);
            submit_draw_ticks = 0;
            uint64_t ct[2], cv[2], cc[2];
            w3d_citro3d_take_conv_stats(ct, cv, cc);
            LOG("Citro3D convert (120 frames, per frame): static %.1f ms %llu verts %llu calls | lit %.1f ms %llu verts %llu calls\n",
                (double)ct[0] * ms, (unsigned long long)(cv[0] / 120u), (unsigned long long)(cc[0] / 120u),
                (double)ct[1] * ms, (unsigned long long)(cv[1] / 120u), (unsigned long long)(cc[1] / 120u));
#if HLE_3DS_PROF
            {
                extern void w3d_citro3d_lit_prof(uint64_t ticks[4], uint64_t calls[4]);
                uint64_t lt[4], lcalls[4];
                w3d_citro3d_lit_prof(lt, lcalls);
                LOG("Citro3D lit split (120 frames, per frame): hash %.2f ms (%llu) | hit screen %.2f ms (%llu) | "
                    "convert %.2f ms (%llu) | rest of the lit time %.2f ms\n", (double)lt[0] * ms,
                    (unsigned long long)(lcalls[0] / 120u), (double)lt[1] * ms, (unsigned long long)(lcalls[1] / 120u),
                    (double)lt[2] * ms, (unsigned long long)(lcalls[2] / 120u),
                    (double)(ct[1] > lt[0] + lt[1] + lt[2] ? ct[1] - lt[0] - lt[1] - lt[2] : 0) * ms);
                extern void w3d_citro3d_static_prof(uint64_t ticks[3], uint64_t calls[3]);
                uint64_t st[3], scalls[3];
                w3d_citro3d_static_prof(st, scalls);
                LOG("Citro3D static split (120 frames, per frame): hash %.2f ms (%llu) | hit screen %.2f ms (%llu) | "
                    "convert %.2f ms (%llu) | rest of the static time %.2f ms\n", (double)st[0] * ms,
                    (unsigned long long)(scalls[0] / 120u), (double)st[1] * ms, (unsigned long long)(scalls[1] / 120u),
                    (double)st[2] * ms, (unsigned long long)(scalls[2] / 120u),
                    (double)(ct[0] > st[0] + st[1] + st[2] ? ct[0] - st[0] - st[1] - st[2] : 0) * ms);
            }
#endif
            LOG("Citro3D budget skips (120 frames, per frame): %u static meshes\n", w3d_citro3d_budget_skipped() / 120u);
            w3d_citro3d_log_static_cut(120u);
            {
                extern void hle_3ds_io_log_window(void);   /* hle_3ds_platform.c: SD time behind this window */
                hle_3ds_io_log_window();
            }
#if HLE_3DS_GPU_LIGHT
            {
                uint64_t lc[7];
                size_t lc_bytes = 0;
                w3d_citro3d_lit_cache_stats(lc, &lc_bytes);
                LOG("Citro3D lit cache (120 frames, per frame): %llu hits %llu verts | %llu misses %llu verts | skinned %llu verts | "
                    "evicted %llu, no memory %llu, %u KiB held\n", (unsigned long long)(lc[0] / 120u),
                    (unsigned long long)(lc[2] / 120u), (unsigned long long)(lc[1] / 120u), (unsigned long long)(lc[3] / 120u),
                    (unsigned long long)(lc[4] / 120u), (unsigned long long)lc[5], (unsigned long long)lc[6],
                    (unsigned)(lc_bytes / 1024u));
            }
#endif
            hle_plat_log_flush();
            acc_wait = acc_submit = acc_end = acc_gap = 0; acc_n = 0;
        }
    }
    if (present_count >= 1678u && present_count <= 1682u) {
        const float cmd_usage = C3D_GetCmdBufUsage();
        const unsigned cmd_usage_milli = cmd_usage > 0.0f ? (unsigned)(cmd_usage * 1000.0f) : 0u;
        LOG("Citro3D boundary frame %u post-end: cmd=%u/1000\n", present_count, cmd_usage_milli);
        hle_plat_log_flush();
    }

    ++present_count;
    const int error = w3d_citro3d_frame_error();
    if (present_count <= 12 || present_count % 120 == 0 || present_count == HLE_3DS_CAPTURE_START_FRAME) {
        LOG("Citro3D sky frame %u: %u batches, %u vertices, dropped=%u clear=%08x\n",
            present_count, sky_batch_count, sky_vertex_count, sky_dropped_vertices, current_clear_color);
        hle_plat_log_flush();
    }
    if (present_count <= 12 || present_count % 120 == 0 || error) {
        LOG("Citro3D frame %u: %u/%u triangles, batches=%d, near-clipped=%u, near-rejected=%u, W-dropped=%u, "
            "capacity-dropped=%u, texture omissions=%u, state simplifications=%u, "
            "PSP segments=%u, meshes skipped=%u, adapter error=%d\n",
            present_count, drawn_triangles, input_triangles, batch_count, near_clipped_triangles,
            near_rejected_triangles, dropped_w, capacity_dropped_triangles,
            w3d_citro3d_frame_textures_skipped(), w3d_citro3d_frame_states_simplified(),
            w3d_citro3d_frame_segments_skipped(), w3d_citro3d_frame_meshes_skipped(), error);
        hle_plat_log_flush();
    }
#if HLE_3DS_CULL_DIAG
    if (present_count <= 12 || present_count % 120 == 0) {
        LOG("Citro3D cull frame %u: forced-off=%d options=%d/%d batches none/back/front/other=%u/%u/%u/%u culled-state triangles=%u\n",
            present_count, HLE_3DS_DISABLE_CULL_DEBUG, w3d_opt_cull, w3d_opt_front, cull_none_batches, cull_back_batches,
            cull_front_batches, cull_other_batches, cull_triangles);
        hle_plat_log_flush();
    }
#endif
    if (present_count % 120 == 0) hle_3ds_texture_report(present_count);
    if (present_count % 120 == 0) hle_hud_log_bounds(present_count);
    if (present_count <= 12 || present_count % 120 == 0 || overlay_dropped_vertices) {
        LOG("Citro3D 2D overlay frame %u: %u batches, %u vertices, dropped=%u, texture omissions=%u, feedback skipped=%u (%dx%d source), "
            "empty flips kept %u, bottom-empty presents %u, radar lost %u (held %u)\n",
            present_count, overlay_batch_count, overlay_vertex_count, overlay_dropped_vertices,
            overlay_texture_omissions, overlay_feedback_skipped, overlay_screen_width, overlay_screen_height,
            empty_presents_skipped, bottom_empty_presents, radar_lost_presents, bottom_hud_held);
    }
    if (input_triangles || overlay_batch_count) presented_content = 1;
    /* The dual-screen layout takes the bottom screen once the game draws (boot messages stay readable until then),
       so intro movies and cutscenes leave it black like the showcase rather than showing the console. */
    if (!bottom_active && (input_triangles || overlay_batch_count) && hle_hud_bottom_layout()) enable_bottom();
    const int capture_due = HLE_3DS_CAPTURE_START_FRAME
        ? (present_count >= HLE_3DS_CAPTURE_START_FRAME &&
           (present_count - HLE_3DS_CAPTURE_START_FRAME) % HLE_3DS_CAPTURE_INTERVAL == 0)
        : (capture_count == 0 || present_count % HLE_3DS_CAPTURE_INTERVAL == 0);
    if ((input_triangles || overlay_batch_count) && shots_interval < 0) shots_init();
    if ((input_triangles || overlay_batch_count) && capture_count < HLE_3DS_CAPTURE_MAX && capture_due) {
        save_debug_frame(present_count);
    } else if (shots_interval > 0 && present_count % (unsigned)shots_interval == 0 && capture_count < 20000u) {
        save_debug_frame(present_count);
    }
    overlay_vertex_count = overlay_batch_count = overlay_dropped_vertices = overlay_texture_omissions = overlay_feedback_skipped = 0;
    sky_vertex_count = sky_batch_count = sky_dropped_vertices = 0;
    w3d_citro3d_frame_reset();
}

void hle_3ds_gfx_shutdown(void)
{
    gfx_ready = 0;
    /* Fini waits for queued work and destroys render targets before GPU-backed images/buffers are freed. */
    if (c3d_initialized) { C3D_Fini(); c3d_initialized=0; top=NULL; bottom=NULL; bottom_active=0; }
    hle_3ds_texture_shutdown();
    w3d_citro3d_shutdown();
    free(batch_ranges); batch_ranges=NULL;
    free(overlay_source); overlay_source=NULL;
    free(overlay_batches); overlay_batches=NULL;
    if (fog_ramp_ready) { C3D_TexDelete(&fog_ramp); fog_ramp_ready = 0; }
    if (blank_tex_ready) { C3D_TexDelete(&blank_tex); blank_tex_ready = 0; }
    if (capture_rgb) { linearFree(capture_rgb); capture_rgb = NULL; }
    if (vertex_buffer) { linearFree(vertex_buffer); vertex_buffer = NULL; }
    if (overlay_vertex_buffer) { linearFree(overlay_vertex_buffer); overlay_vertex_buffer = NULL; }
    if (sky_vertex_buffer) { linearFree(sky_vertex_buffer); sky_vertex_buffer = NULL; }
    if (shader_dvlb) { shaderProgramFree(&shader_program); DVLB_Free(shader_dvlb); shader_dvlb = NULL; }
    top=NULL;
}

/* The host-only CPU 2D raster is intentionally not built here. Keep its hooks inert while the GPU 3D path is brought
   up; PS2RC's translated driver functions still execute so diagnostics can identify the rest of the frame path. */
int hle_raster_open(const char *dir, int every, int max_frames) { (void)dir; (void)every; (void)max_frames; return 0; }
void hle_raster_set_screen(int w, int h) { (void)w; (void)h; }
void hle_raster_clear(const uint8_t rgba[4], int mode) { (void)rgba; (void)mode; }
void hle_raster_tris(const RndVtx *v, int nverts, const RndState *st) { (void)v; (void)nverts; (void)st; }
void hle_raster_lines(const RndVtx *v, int nverts, const RndState *st) { (void)v; (void)nverts; (void)st; }
void hle_raster_tris3d(const Rnd3Vtx *v, int nverts, const Rnd3State *st) { (void)v; (void)nverts; (void)st; }
int hle_raster_frame_end(uint64_t flip, const char *tag) { (void)flip; (void)tag; return 0; }
int hle_raster_is_open(void) { return 0; }
int hle_raster_alpha_class(uint32_t raster) { (void)raster; return -1; }
void hle_raster_forget(uint32_t raster) { hle_3ds_texture_forget(raster); }
void hle_raster_texture_name(uint32_t raster, const char *name) { (void)raster; (void)name; }
void hle_raster_close(void) {}
int hle_raster_postfx_mul(const float k[3]) { (void)k; return 0; }
int hle_raster_postfx_radiosity(int limit, int filter_passes, int render_passes, int intensity)
{ (void)limit; (void)filter_passes; (void)render_passes; (void)intensity; return 0; }
