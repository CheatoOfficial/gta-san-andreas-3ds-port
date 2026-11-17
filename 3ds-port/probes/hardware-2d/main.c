/* Game-free staged hardware GPU-completion probe. No guest runtime or game
 * assets. */
#include "production_shbin.h"
#include "vshader_shbin.h"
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
      printf("GPU PROBE TIMEOUT\nAfter stage %d\nLog: /hardware-2d.log\n",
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
      C3D_BoolUnifSet(GPU_VERTEX_SHADER, u, false);
  }
  u = shaderInstanceGetUniformLocation(p->vertexShader, "fogparams");
  C3D_FVUnifSet(GPU_VERTEX_SHADER, u, 0, 1, 0, 0);
  u = shaderInstanceGetUniformLocation(p->vertexShader, "uvscale");
  C3D_FVUnifSet(GPU_VERTEX_SHADER, u, 1, 1, 1, 1);
}
int main(void) {
  gfxInitDefault();
  logfile = fopen("sdmc:/hardware-2d.log", "w");
  if (!logfile)
    return 1;
  checkpoint("START", -1);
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
  for (int stage = 0; stage < 9; stage++) {
    if (!begin(stage - 1))
      goto failed;
    checkpoint("SUBMIT", stage);
    if (stage == 7) {
      bottom = C3D_RenderTargetCreate(240, 320, GPU_RB_RGBA8, -1);
      if (!bottom)
        return 7;
      gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
      gfxSetDoubleBuffering(GFX_BOTTOM, true);
      C3D_RenderTargetSetOutput(bottom, GFX_BOTTOM, GFX_LEFT, FLAGS);
    }
    C3D_FrameDrawOn(top);
    C3D_RenderTargetClear(top, C3D_CLEAR_ALL, 0x101820ff, 0);
    uniforms(stage < 3 ? &simple : &full, &mt, stage >= 3);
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
    C3D_TexBind(0, stage == 8 ? NULL : &small);
    C3D_TexBind(1, stage >= 5 ? &large : &small);
    C3D_TexEnv *e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_Both,
                  stage == 2   ? GPU_TEXTURE0
                  : stage >= 4 ? GPU_TEXTURE1
                               : GPU_PRIMARY_COLOR,
                  GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(e, C3D_Both, stage >= 4 ? GPU_MODULATE : GPU_REPLACE);
    if (stage)
      C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
    if (stage >= 6) {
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
  if (!begin(8))
    goto failed;
  C3D_FrameEnd(0);
  checkpoint("PASS", 9);
  fclose(logfile);
  /* Wait only after all drawing stages have demonstrated completion. */
  C3D_FrameSync();
  C3D_TexDelete(&small);
  C3D_TexDelete(&large);
  linearFree(v);
  if (bottom)
    C3D_RenderTargetDelete(bottom);
  C3D_RenderTargetDelete(top);
  shaderProgramFree(&simple);
  shaderProgramFree(&full);
  DVLB_Free(ds);
  DVLB_Free(df);
  C3D_Fini();
  consoleInit(GFX_TOP, NULL);
  printf("GPU STAGE TEST: PASS\n9 stages completed\nLog: "
         "/hardware-2d.log\nSTART exits\n");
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
