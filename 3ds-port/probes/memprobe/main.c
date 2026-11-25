/* Memory-mode probe: one CIA per launch-metadata variant. Shows and logs the application memory the system
   granted, so HOME Menu / FBI launches can be compared on hardware without booting the game. */
#include <3ds.h>
#include <stdio.h>
#include <time.h>
#ifndef VARIANT
#define VARIANT "unnamed"
#endif
int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    Handle limit_handle = 0;
    s64 limit = -1, used = -1;
    ResourceLimitType category = RESLIMIT_COMMIT;
    if (R_SUCCEEDED(svcGetResourceLimit(&limit_handle, CUR_PROCESS_HANDLE))) {
        svcGetResourceLimitLimitValues(&limit, limit_handle, &category, 1);
        svcGetResourceLimitCurrentValues(&used, limit_handle, &category, 1);
        svcCloseHandle(limit_handle);
    }
    u64 program_id = 0;
    APT_GetProgramID(&program_id);
    bool new3ds = false;
    APT_CheckNew3DS(&new3ds);
    char line[256];
    snprintf(line, sizeof(line),
             "%s tid=%016llx new3ds=%d app_memtype=%u commit_limit_KiB=%lld used_KiB=%lld region_KiB=%lu region_free_KiB=%lu",
             VARIANT, (unsigned long long)program_id, new3ds, (unsigned)OS_KernelConfig->app_memtype,
             limit / 1024, used / 1024, (unsigned long)(osGetMemRegionSize(MEMREGION_APPLICATION) / 1024),
             (unsigned long)(osGetMemRegionFree(MEMREGION_APPLICATION) / 1024));
    printf("Memory probe\n\n%s\n\n", line);
    FILE *log = fopen("sdmc:/memprobe.log", "a");
    if (log) {
        time_t now = time(NULL);
        fprintf(log, "%lld %s\n", (long long)now, line);
        fclose(log);
        printf("Appended to sdmc:/memprobe.log\n");
    } else printf("Could not write sdmc:/memprobe.log\n");
    printf("\nPress START to exit.\n");
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    }
    gfxExit();
    return 0;
}
