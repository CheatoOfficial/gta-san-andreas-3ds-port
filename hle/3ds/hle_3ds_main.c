/* PS2RC 3DS application entry: load local ELF data and start the shared HLE scheduler. */
#include <3ds.h>
#include <limits.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hle.h"
#include "hle_cfg.h"
#include "hle_plat.h"
#include "hle_prof.h"
#include "hle_3ds_gfx.h"
#include "hle_3ds_profile.h"
#include "hle_3ds_cpp.h"

#if HLE_3DS_OLD_MODEL && !HLE_3DS_AUTO_MODEL
/* Leave the rest of the launcher's memory allowance to malloc (including 32 MiB guest RAM).
   libctru's automatic split can otherwise leave too little normal heap on Old 3DS. */
u32 __ctru_linear_heap_size = HLE_3DS_LINEAR_HEAP_BYTES;
#endif

#define HLE_3DS_ROOT "sdmc:/3ds/ps2rc-sa/"

static void log_heap(const char *stage)
{
    struct mallinfo m = mallinfo();
    LOG("3DS heap %s: arena_KiB=%lu used_KiB=%lu free_bins_KiB=%lu linear_free_KiB=%lu\n", stage,
        (unsigned long)((unsigned)m.arena / 1024u),
        (unsigned long)((unsigned)m.uordblks / 1024u),
        (unsigned long)((unsigned)m.fordblks / 1024u),
        (unsigned long)(linearSpaceFree() / 1024u));
}

static void wait_start(void)
{
    for (;;) {
        if (!aptMainLoop()) break;
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
}

static int load_elf_data(const char *path, uint32_t *entry)
{
    FILE *file = fopen(path, "rb");
    if (!file) { printf("Cannot open %s\n", path); return 0; }
    /* Unbuffered: newlib then reads each request straight into the destination in one FS call. Buffered, its 1 KiB
       FILE buffer split the 5.6 MiB segment into ~5,500 SD reads. */
    setvbuf(file, NULL, _IONBF, 0);
    uint8_t eh[52];
    if (fread(eh, 1, sizeof(eh), file) != sizeof(eh) || memcmp(eh, "\x7f" "ELF", 4) ||
        eh[4] != 1 || eh[5] != 1) {
        fclose(file);
        printf("Invalid ELF header: %s\n", path);
        return 0;
    }
    uint32_t e, phoff;
    uint16_t phentsize, phnum;
    memcpy(&e, eh + 24, sizeof(e));
    memcpy(&phoff, eh + 28, sizeof(phoff));
    memcpy(&phentsize, eh + 42, sizeof(phentsize));
    memcpy(&phnum, eh + 44, sizeof(phnum));
    if (phentsize < 32 || (uint64_t)phoff + (uint64_t)phentsize * phnum > LONG_MAX) {
        fclose(file);
        printf("Invalid ELF program-header table\n");
        return 0;
    }
    for (uint32_t i = 0; i < phnum; ++i) {
        uint32_t ph[8];
        const long where = (long)phoff + (long)i * phentsize;
        if (fseek(file, where, SEEK_SET) || fread(ph, sizeof(uint32_t), 8, file) != 8) {
            fclose(file);
            printf("ELF program-header read failed (%lu)\n", (unsigned long)i);
            return 0;
        }
        if (ph[0] != 1 || ph[4] == 0) continue;
        const uint64_t end = (uint64_t)ph[2] + ph[5];
        if (end > hle_ram_end || ph[2] > hle_ram_end || end < ph[2] || ph[4] > ph[5]) {
            fclose(file);
            printf("ELF segment outside guest RAM: %08lx + %08lx\n",
                   (unsigned long)ph[2], (unsigned long)ph[5]);
            return 0;
        }
        uint32_t skip = 0;
        if (ph[2] <= HLE_CODE_LO && (uint64_t)ph[2] + ph[4] > HLE_CODE_HI)
            skip = HLE_CODE_HI - ph[2]; /* translated code stays in ARM memory, not the guest RAM window */
        if (skip > ph[4] || (uint64_t)ph[1] + skip + (ph[4] - skip) > LONG_MAX ||
            fseek(file, (long)(ph[1] + skip), SEEK_SET) ||
            fread(hle_ram + ph[2] + skip, 1, ph[4] - skip, file) != ph[4] - skip) {
            fclose(file);
            printf("ELF segment load failed at %08lx\n", (unsigned long)ph[2]);
            return 0;
        }
        LOG("loaded ELF segment %08lx filesz %08lx memsz %08lx\n",
            (unsigned long)ph[2], (unsigned long)ph[4], (unsigned long)ph[5]);
    }
    fclose(file);
    *entry = e;
    return 1;
}

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);
    bool is_new = false;
    if (R_FAILED(APT_CheckNew3DS(&is_new))) {
        printf("FATAL: cannot identify the console model\n");
        wait_start();
        gfxExit();
        return 1;
    }
    hle_3ds_profile_select(is_new,envGetHeapSize(),envGetLinearHeapSize());
    printf("PS2RC 3DS runtime (%s profile)\n", HLE_3DS_PROFILE_NAME);
    if (!is_new && !HLE_3DS_OLD_MODEL && !HLE_3DS_AUTO_MODEL) {
        printf("This build needs New 3DS memory. Build with --model old3ds.\n");
        wait_start();
        gfxExit();
        return 1;
    }
    /* Never request New 3DS speedup on an Old 3DS. */
    if (is_new) osSetSpeedupEnable(true);
    LOG("3DS resources: old_profile=%u new_hardware=%u heap_KiB=%lu linear_KiB=%lu\n",
        (unsigned)HLE_3DS_COMPACT, (unsigned)is_new,
        (unsigned long)(envGetHeapSize() / 1024u), (unsigned long)(envGetLinearHeapSize() / 1024u));
    {
        /* What the launch granted. Luma PM sets the commit limit from the exheader's Old-3DS SystemMode only when the
           New-3DS mode is Legacy or the launcher forces it; b116 (New mode 124MB) inherited a 64 MiB limit on hardware. */
        Handle limit = 0;
        s64 total = 0;
        ResourceLimitType kind = RESLIMIT_COMMIT;
        if (R_SUCCEEDED(svcGetResourceLimit(&limit, CUR_PROCESS_HANDLE))) {
            svcGetResourceLimitLimitValues(&total, limit, &kind, 1);
            svcCloseHandle(limit);
        }
        LOG("3DS memory grant: commit_limit_KiB=%lu application_region_KiB=%lu APPMEMTYPE=%lu APPMEMALLOC_KiB=%lu\n",
            (unsigned long)(total / 1024), (unsigned long)(osGetMemRegionSize(MEMREGION_APPLICATION) / 1024u),
            (unsigned long)*(vu32 *)0x1FF80030, (unsigned long)(*(vu32 *)0x1FF80040 / 1024u));
    }
    if (envGetHeapSize() < hle_3ds_active_profile->min_heap) {
        printf("FATAL: insufficient normal heap for guest RAM and runtime\n");
        printf("Try a homebrew launch with a larger application memory allowance.\n");
        hle_plat_log_flush();
        wait_start();
        gfxExit();
        return 1;
    }
    printf("PS2RC translated ARM code; game data stays on SD\n\n");
    if (R_FAILED(fsInit())) {
        printf("FATAL: SD filesystem service unavailable\n");
        wait_start();
        gfxExit();
        return 1;
    }
    if (!hle_3ds_gfx_init()) {
        printf("FATAL: Citro3D startup failed\n");
        wait_start();
        fsExit();
        gfxExit();
        return 1;
    }
    log_heap("after graphics");
    hle_3ds_gfx_present();

    hle_ram = memalign(64, HLE_RAM_SIZE);
    if (!hle_ram) {
        printf("FATAL: could not reserve %u MiB guest RAM\n", HLE_RAM_SIZE >> 20);
        wait_start();
        hle_3ds_gfx_shutdown();
        fsExit();
        gfxExit();
        return 1;
    }
    log_heap("after guest RAM");
    memset(hle_ram, 0, HLE_RAM_SIZE);
    hle_ram_end = HLE_PACK_RAM_END_PSP;
    if (hle_ram_end > HLE_RAM_SIZE) hle_ram_end = HLE_RAM_SIZE;

    char elf_path[256], disc_dir[256], map_path[256], meta_path[256];
    /* The converter/stager installs the boot ELF beside discmap.txt, not inside the asset directory. */
    snprintf(elf_path, sizeof(elf_path), "%s%s", HLE_3DS_ROOT, HLE_PACK_BOOT_ELF);
    snprintf(disc_dir, sizeof(disc_dir), "%sdisc", HLE_3DS_ROOT);
    snprintf(map_path, sizeof(map_path), "%sdiscmap.txt", HLE_3DS_ROOT);
    snprintf(meta_path, sizeof(meta_path), "%siso_meta.bin", HLE_3DS_ROOT);
    uint32_t entry = 0;
    printf("Loading %s\n", HLE_PACK_BOOT_ELF);
    const u64 elf_t0 = svcGetSystemTick();
    const int elf_ok = load_elf_data(elf_path, &entry);
    LOG("boot ELF read from SD in %lu ms\n", (unsigned long)((svcGetSystemTick() - elf_t0) / (SYSCLOCK_ARM11 / 1000u)));
    if (!elf_ok) {
        printf("FATAL: game ELF load failed\n");
        hle_plat_log_flush();
        wait_start();
        free(hle_ram);
        hle_3ds_gfx_shutdown();
        fsExit();
        gfxExit();
        return 2;
    }
    hle_elf_path = HLE_PACK_BOOT_ELF;
    if (!hle_disc_init(disc_dir, map_path, meta_path)) {
        printf("FATAL: disc map unavailable: %s\n", map_path);
        hle_plat_log_flush();
        wait_start();
        free(hle_ram);
        hle_3ds_gfx_shutdown();
        fsExit();
        gfxExit();
        return 3;
    }

    printf("ELF entry %08lx; guest RAM %lu MiB\n", (unsigned long)entry,
           (unsigned long)(hle_ram_end >> 20));
    printf("Starting PS2RC HLE kernel and scheduler...\n");
    hle_set_vcallms_mode(VCALLMS_HLE);
#ifdef HLE_3DS_PROF
    hle_pz_opt_on = 1; hle_pz_opt_summary_s = 20;
#endif
    hle_pz_init();
    log_heap("before boot init");
    hle_boot_init(entry);
    log_heap("before scheduler");
    if (!is_new) {
        int cpp_ready = hle_3ds_cpp_init();
        LOG("Circle Pad Pro: optional IR driver %s; physical input unverified\n", cpp_ready ? "ready" : "unavailable (modifier controls retained)");
        if (cpp_ready) atexit(hle_3ds_cpp_exit);
    }
    hle_plat_log_flush();
    hle_sched_run();
    LOG("scheduler returned\n");
    hle_exit(0);
    return 0;
}
