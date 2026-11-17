/* CPU framebuffer only: accessory diagnostics independent of game/GPU startup. */
#include <3ds.h>
#include <stdio.h>
#include <unistd.h>
#include "hle_3ds_cpp.h"

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    bool is_new = true;
    Result model = APT_CheckNew3DS(&is_new);
    int ready = R_SUCCEEDED(model) && !is_new && hle_3ds_cpp_init();
    FILE *log = fopen("sdmc:/cpp-input.log", "w");
    if (log) { fprintf(log, "CPP probe: model_result=%08lx new=%d driver=%d\n", (unsigned long)model, is_new, ready); fflush(log); fsync(fileno(log)); }
    u64 last = 0;
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        if ((hidKeysDown() & KEY_X) && !is_new) {
            hle_3ds_cpp_exit();
            ready = hle_3ds_cpp_init();
        }
        u32 keys = 0;
        s16 x = 0, y = 0;
        int fresh = hle_3ds_cpp_read(&keys, &x, &y);
        printf("\x1b[1;1HCircle Pad Pro input probe\n"
               "Model: %s\nIR driver: %s\n"
               "Fresh calibrated input: %d\n"
               "Stick x=%6d y=%6d\nZL=%d ZR=%d R=%d\n\n"
               "Press accessory ZL/ZR to wake it.\n"
               "X retries; START exits.\n"
               "Log: /cpp-input.log\n",
               is_new ? "New (use built-in C-stick)" : "Old", ready ? "ready" : "unavailable",
               fresh, x, y, !!(keys & KEY_ZL), !!(keys & KEY_ZR), !!(keys & KEY_R));
        u64 now = svcGetSystemTick();
        if (log && now - last >= SYSCLOCK_ARM11) {
            fprintf(log, "fresh=%d x=%d y=%d keys=%08lx\n", fresh, x, y, (unsigned long)keys);
            fflush(log); fsync(fileno(log)); last = now;
        }
        gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    }
    hle_3ds_cpp_exit();
    if (log) fclose(log);
    gfxExit();
    return 0;
}
