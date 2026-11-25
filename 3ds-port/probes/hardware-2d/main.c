/* Game-free staged hardware GPU-completion probe. No guest runtime or game
 * assets. */
#include "production_shbin.h"
#include "vshader_shbin.h"
#ifdef PROBE_SHADER_SPLIT
#include "layout_vector_shbin.h"
#include "layout_partial_shbin.h"
#include "math_ordinary_shbin.h"
#endif
#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define FLAGS                                                                  \
  (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) |                       \
   GX_TRANSFER_RAW_COPY(0) | GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |    \
   GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |                              \
   GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))
typedef struct {
  float p[4], c[4], uv[2], z;
} Vertex;
#ifdef PROBE_REAL_SHADER
#define PROBE_LOG "/hardware-real.log"         /* keeps the other probes' hardware-2d.log */
#else
#define PROBE_LOG "/hardware-2d.log"
#endif
static FILE *logfile;
static void checkpoint(const char *event, int stage) {
  fprintf(logfile, "%s stage=%d\n", event, stage);
  fflush(logfile);
  fsync(fileno(logfile));
}
static int begin(int previous) {
  u64 start = svcGetSystemTick();
  while (!C3D_FrameBegin(C3D_FRAME_NONBLOCK)) {
    if (svcGetSystemTick() - start > 5ull * SYSCLOCK_ARM11) {
      checkpoint("GPU_TIMEOUT_after", previous);
      /* No FrameSync or other GPU wait in the failure-report path. */
      consoleInit(GFX_TOP, NULL);
      printf("GPU PROBE TIMEOUT\nAfter stage %d\nLog: " PROBE_LOG "\n",
             previous);
      gfxFlushBuffers();
      gfxSwapBuffers();
      return 0;
    }
    svcSleepThread(1000000);
  }
  if (previous >= 0)
    checkpoint("GPU_COMPLETED", previous);
  return 1;
}
/* PROBE_REAL_SHADER: which of the game shader's procedures the next draw enables (bit 0 litmode, 1 skinmode,
   2 objmode); every other probe keeps them all off */
static unsigned probe_bools;
static void uniforms(shaderProgram_s *p, C3D_Mtx *m, int full) {
  C3D_BindProgram(p);
  int u = shaderInstanceGetUniformLocation(p->vertexShader, "projection");
  C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, u, m);
  if (!full)
    return;
  const char *names[] = {"litmode", "skinmode", "objmode"};
  for (unsigned i = 0; i < 3; i++) {
    u = shaderInstanceGetUniformLocation(p->vertexShader, names[i]);
    if (u >= 0)
      C3D_BoolUnifSet(GPU_VERTEX_SHADER, u, (probe_bools >> i) & 1u);
  }
  if (probe_bools) {
    /* lighting / skinning inputs: identity bone rows, one light, mid-grey material (values only need to be sane) */
    u = shaderInstanceGetUniformLocation(p->vertexShader, "bones");
    if (u >= 0)
      for (int r = 0; r < 24; r++)
        C3D_FVUnifSet(GPU_VERTEX_SHADER, u + r, r % 3 == 0, r % 3 == 1, r % 3 == 2, 0);
    u = shaderInstanceGetUniformLocation(p->vertexShader, "nrow");
    if (u >= 0)
      for (int r = 0; r < 3; r++) C3D_FVUnifSet(GPU_VERTEX_SHADER, u + r, r == 0, r == 1, r == 2, 0);
    const char *grey[] = {"material", "base", "postmul", "lcol"};
    for (unsigned i = 0; i < 4; i++) {
      u = shaderInstanceGetUniformLocation(p->vertexShader, grey[i]);
      if (u >= 0) C3D_FVUnifSet(GPU_VERTEX_SHADER, u, .5f, .5f, .5f, 1);
    }
    u = shaderInstanceGetUniformLocation(p->vertexShader, "ldir");
    if (u >= 0) C3D_FVUnifSet(GPU_VERTEX_SHADER, u, 0, 0, 1, 0);
    u = shaderInstanceGetUniformLocation(p->vertexShader, "options");
    if (u >= 0) C3D_FVUnifSet(GPU_VERTEX_SHADER, u, 1, 1, 0, 0);
  }
  u = shaderInstanceGetUniformLocation(p->vertexShader, "fogparams");
  if (u >= 0) C3D_FVUnifSet(GPU_VERTEX_SHADER, u, 0, 1, 0, 0);
  u = shaderInstanceGetUniformLocation(p->vertexShader, "uvscale");
  if (u >= 0) C3D_FVUnifSet(GPU_VERTEX_SHADER, u, 1, 1, 1, 1);
}
int main(void) {
  gfxInitDefault();
  logfile = fopen("sdmc:" PROBE_LOG, "w");
  if (!logfile)
    return 1;
  checkpoint("START", -1);
#ifdef PROBE_FLAT_FOG
  checkpoint("SHADER_FLAT_FOG", -1);
#endif
#ifdef PROBE_REAL_SHADER
  checkpoint("SHADER_REAL_GAME_SHADER_B112", -1);
#elif defined(PROBE_MATH_VECTOR)
  checkpoint("SHADER_FOG_MATH_VECTOR_V3", -1);
#elif defined(PROBE_SHADER_SPLIT)
  checkpoint("SHADER_SPLIT_VECTOR_FIX_V2", -1);
#endif
  if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4))
    return 2;
  C3D_RenderTarget *top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8,
                                                 GPU_RB_DEPTH24_STENCIL8),
                   *bottom = NULL;
  if (!top)
    return 3;
  C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, FLAGS);
  DVLB_s *ds = DVLB_ParseFile((u32 *)vshader_shbin, vshader_shbin_size),
         *df = DVLB_ParseFile((u32 *)production_shbin, production_shbin_size);
  if (!ds || !df)
    return 4;
  shaderProgram_s simple, full;
  shaderProgramInit(&simple);
  shaderProgramInit(&full);
  shaderProgramSetVsh(&simple, &ds->DVLE[0]);
  shaderProgramSetVsh(&full, &df->DVLE[0]);
#ifdef PROBE_SHADER_SPLIT
  DVLB_s *split_dvlb[3];
  shaderProgram_s split_program[3];
  const u8 *split_data[] = {layout_vector_shbin, layout_partial_shbin, math_ordinary_shbin};
  const size_t split_size[] = {layout_vector_shbin_size, layout_partial_shbin_size, math_ordinary_shbin_size};
  for (int i = 0; i < 3; ++i) {
    split_dvlb[i] = DVLB_ParseFile((u32 *)split_data[i], split_size[i]);
    if (!split_dvlb[i]) return 4;
    shaderProgramInit(&split_program[i]);
    shaderProgramSetVsh(&split_program[i], &split_dvlb[i]->DVLE[0]);
  }
#endif
  Vertex *v = linearAlloc(12 * sizeof(*v));
  if (!v)
    return 5;
  const float xy[6][2] = {{40, 40},  {280, 40},  {40, 190},
                          {280, 40}, {280, 190}, {40, 190}};
  for (int i = 0; i < 12; i++) {
    int j = i % 6;
    v[i] = (Vertex){{xy[j][0], xy[j][1], .5f, 1},
                    {i < 6 ? 1 : .1f, i < 6 ? .5f : .1f, .2f, 1},
                    {xy[j][0] / 320.f, xy[j][1] / 240.f},
                    0};
  }
  GSPGPU_FlushDataCache(v, 12 * sizeof(*v));
  C3D_Tex small, large;
  if (!C3D_TexInit(&small, 8, 8, GPU_RGB565) ||
      !C3D_TexInit(&large, 256, 256, GPU_RGB565))
    return 6;
  memset(small.data, 0xff, 8 * 8 * 2);
  memset(large.data, 0x7f, 256 * 256 * 2);
  C3D_TexFlush(&small);
  C3D_TexFlush(&large);
  C3D_TexSetFilter(&small, GPU_NEAREST, GPU_NEAREST);
  C3D_TexSetFilter(&large, GPU_NEAREST, GPU_NEAREST);
  C3D_Mtx mt, mb;
  Mtx_OrthoTilt(&mt, 0, 400, 0, 240, 0, 1, true);
  Mtx_OrthoTilt(&mb, 0, 320, 0, 240, 0, 1, true);
#ifdef PROBE_SHADER_SPLIT
  const int stages = 12;
#else
  const int stages = 9;
#endif
  for (int stage = 0; stage < stages; stage++) {
    int draw_stage = stage;
#ifdef PROBE_SHADER_SPLIT
    if (stage >= 3 && stage < 6) draw_stage = 3;
    else if (stage >= 6) draw_stage = stage - 3;
#endif
    if (!begin(stage - 1))
      goto failed;
    checkpoint("SUBMIT", stage);
    probe_bools = 0;
    if (draw_stage == 7) {
      bottom = C3D_RenderTargetCreate(240, 320, GPU_RB_RGBA8, -1);
      if (!bottom)
        return 7;
      gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
      gfxSetDoubleBuffering(GFX_BOTTOM, true);
      C3D_RenderTargetSetOutput(bottom, GFX_BOTTOM, GFX_LEFT, FLAGS);
    }
    C3D_FrameDrawOn(top);
    C3D_RenderTargetClear(top, C3D_CLEAR_ALL, 0x101820ff, 0);
    shaderProgram_s *active = draw_stage < 3 ? &simple : &full;
#ifdef PROBE_SHADER_SPLIT
    if (stage >= 3 && stage < 6) {
      active = &split_program[stage - 3];
#ifdef PROBE_REAL_SHADER
      /* the game's own vertex shader (PRODUCTION_SHADER) with its procedures enabled one at a time */
      active = &full;
      static const unsigned bools[] = {0u, 4u, 1u};
      probe_bools = bools[stage - 3];
      const char *names[] = {"REAL_SHADER_NO_BRANCH", "REAL_SHADER_OBJMODE_POST", "REAL_SHADER_LIGHT"};
#elif defined(PROBE_MATH_VECTOR)
      const char *names[] = {"LAYOUT_VECTOR_WRITE", "FOG_MATH_VECTOR_OUTPUT", "FOG_MATH_VECTOR_OUTPUT_AND_POSITION"};
#else
#ifndef PROBE_REPRODUCE_COMPONENT_HANG
      if (stage == 4) active = &split_program[0];
#endif
      const char *names[] = {"LAYOUT_VECTOR_WRITE", "LAYOUT_VECTOR_REPLACEMENT", "FOG_MATH_ORDINARY_OUTPUT"};
#endif
      checkpoint(names[stage - 3], stage);
    } else if (stage == 6) {
#ifdef PROBE_REAL_SHADER
      probe_bools = 3u;                  /* lighting + skinning: the light procedure and mova-indexed bone rows */
      checkpoint("REAL_SHADER_LIGHT_SKIN", stage);
#else
      checkpoint("SELECTED_PRODUCTION_SHADER", stage);
#endif
    }
#endif
    uniforms(active, &mt, draw_stage >= 3);
    C3D_AttrInfo *a = C3D_GetAttrInfo();
    AttrInfo_Init(a);
    AttrInfo_AddLoader(a, 0, GPU_FLOAT, 4);
    AttrInfo_AddLoader(a, 1, GPU_FLOAT, 4);
    AttrInfo_AddLoader(a, 2, GPU_FLOAT, 2);
    AttrInfo_AddLoader(a, 3, GPU_FLOAT, 1);
    C3D_BufInfo *b = C3D_GetBufInfo();
    BufInfo_Init(b);
    BufInfo_Add(b, v, sizeof(*v), 4, 0x3210);
    C3D_SetBufInfo(b);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE,
                   GPU_ZERO);
    C3D_TexBind(0, draw_stage == 8 ? NULL : &small);
    C3D_TexBind(1, draw_stage >= 5 ? &large : &small);
    C3D_TexEnv *e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_Both,
                  draw_stage == 2   ? GPU_TEXTURE0
                  : draw_stage >= 4 ? GPU_TEXTURE1
                               : GPU_PRIMARY_COLOR,
                  GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(e, C3D_Both, draw_stage >= 4 ? GPU_MODULATE : GPU_REPLACE);
    if (stage)
      C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
    if (draw_stage >= 6) {
      C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
      C3D_DirtyTexEnv(e);
      C3D_DrawArrays(GPU_TRIANGLES, 6, 6);
    }
    if (bottom) {
      C3D_FrameDrawOn(bottom);
      C3D_RenderTargetClear(bottom, C3D_CLEAR_COLOR, 0xff, 0);
      uniforms(&full, &mb, 1);
      C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
    }
    C3D_FrameEnd(0);
    checkpoint("QUEUED", stage);
  }
  if (!begin(stages - 1))
    goto failed;
  C3D_FrameEnd(0);
  checkpoint("PASS", stages);
  fclose(logfile);
  /* Wait only after all drawing stages have demonstrated completion. */
  C3D_FrameSync();
  C3D_TexDelete(&small);
  C3D_TexDelete(&large);
  linearFree(v);
  if (bottom)
    C3D_RenderTargetDelete(bottom);
  C3D_RenderTargetDelete(top);
#ifdef PROBE_SHADER_SPLIT
  for (int i = 0; i < 3; ++i) {
    shaderProgramFree(&split_program[i]);
    DVLB_Free(split_dvlb[i]);
  }
#endif
  shaderProgramFree(&simple);
  shaderProgramFree(&full);
  DVLB_Free(ds);
  DVLB_Free(df);
  C3D_Fini();
  consoleInit(GFX_TOP, NULL);
  printf("GPU STAGE TEST: PASS\n%d stages completed\nLog: "
         PROBE_LOG "\nSTART exits\n", stages);
  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START)
      break;
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
  }
  gfxExit();
  return 0;
failed:
  fclose(logfile);
  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START)
      break;
    svcSleepThread(100000000);
  }
  return 8;
}
