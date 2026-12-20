/* New Nintendo 3DS libctru platform services for PS2RC. */
#include <3ds.h>
#include <errno.h>
#include <limits.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "hle.h"
#include "hle_plat.h"
#include "hle_fast.h"
#include "hle_hitch.h"
#include "hle_memcard.h"
#include "hle_3ds_padmap.h"
#include "hle_3ds_cpp.h"
#include "hle_3ds_profile.h"
#include "hle_3ds_clock.h"
#include "sa_touch.h"

_Static_assert(SYSCLOCK_ARM11 == HLE_3DS_CLOCK_HZ, "ARM11 clock conversion frequency mismatch");

int hle_3ds_gfx_bottom_owned(void);      /* hle_3ds_gfx.c: the dual-screen HUD owns the bottom screen */
void hle_3ds_gfx_release_bottom(void);

#define HLE_3DS_ROOT "sdmc:/3ds/ps2rc-sa/"
#define HLE_3DS_MAX_VFILES 512
/* LRU of open SD files; gameplay touches ~200 disc files and every miss is an SD open (b117 Azahar boot: 215 opens,
   17 ms each). If the FS service refuses an open, the oldest file is closed and the open retried. */
#define HLE_3DS_MAX_OPEN 64
#define HLE_3DS_PATH_MAX 384
#define HLE_3DS_STACK_PAINT 0x57AC57ACu

typedef struct {
    char path[HLE_3DS_PATH_MAX];
    FILE *fp;                           /* stdio fallback when the native archive is unavailable */
    Handle fh;                          /* native FS file, read with FSFILE_Read at the requested offset */
    int64_t size;
    int64_t pos;
    int64_t next;                       /* where the last read ended: a read starting here is sequential */
    uint32_t used;
    int valid;
} Hle3dsFile;

/* Disc files are read through a native FS handle with FSFILE_Read at the requested offset. b116 hardware spent about
   100 s on loading screens that Azahar shows in about 12 s: the stdio path (fseek, then fread through newlib's small
   FILE buffer) turns one guest read into several FS IPC round trips, cheap in the emulator and slow on the console.
   Game-thread reads smaller than a block go through a small LRU block cache (the game reads its data files in small
   pieces); larger reads and the disc-stream reader's reads go straight to their destination. Only reads under 4 KiB
   and reads continuing the previous one use the cache: caching every read under a block made random streaming reads
   fetch whole blocks (b117 Azahar route, synchronous streaming: io 5-6.5 -> 7-9.8 ms per iteration). */
#define IO_BLOCK (32u * 1024u)
#define IO_MAX_BLOCKS 16u
typedef struct { int file; uint32_t index, len, used; uint8_t *data; } IoBlock;
static IoBlock io_blocks[IO_MAX_BLOCKS];
static unsigned io_nblocks;
static int io_blocks_tried;
static uint32_t io_block_tick;
static FS_Archive sdmc_arch;
static int sdmc_arch_state;             /* 0 not tried, 1 open, -1 unavailable (stdio fallback) */
static u32 io_main_tid;
typedef struct { uint64_t reads, bytes, us, max_us, small, hits, misses, opens, open_us; } IoStats;
static IoStats io_total[2], io_win[2];  /* [0] the game thread, [1] other threads (the disc-stream reader) */

static Hle3dsFile vfiles[HLE_3DS_MAX_VFILES];
static unsigned vfile_count, vfile_open, vfile_tick;
static uint64_t pace_shift_us, clock_start_us;
static FILE *session_log;
static LightLock disc_lock;
static int disc_lock_ready;
static char data_root[HLE_3DS_PATH_MAX] = HLE_3DS_ROOT;
const char *hle_mc_host_dir; /* no memory card is mounted unless configured explicitly */

static uint64_t now_ticks(void) { return svcGetSystemTick(); }

static uint64_t ticks_to_us(uint64_t ticks)
{
    return hle_3ds_ticks_to_us(ticks);
}

uint32_t hle_3ds_platform_us(void) { return (uint32_t)ticks_to_us(now_ticks()); }

int posix_memalign(void **result, size_t alignment, size_t size)
{
    if (!result || alignment < sizeof(void *) || (alignment & (alignment - 1u)) || alignment % sizeof(void *))
        return EINVAL;
    void *p = memalign(alignment, size);
    if (!p) return ENOMEM;
    *result = p;
    return 0;
}

static int resolve_path(const char *input, char *output, size_t output_size)
{
    if (!input || !*input || !output || output_size == 0) return 0;
    if (strstr(input, ":/") || input[0] == '/') {
        if (snprintf(output, output_size, "%s", input) >= (int)output_size) return 0;
    } else if (snprintf(output, output_size, "%s%s", data_root, input) >= (int)output_size) {
        return 0;
    }
    for (char *p = output; *p; ++p) if (*p == '\\') *p = '/';
    return 1;
}

static int io_thread(void)              /* 0 = the game (main) thread, 1 = any other */
{
    u32 tid = 0;
    svcGetThreadId(&tid, CUR_THREAD_HANDLE);
    if (!io_main_tid) io_main_tid = tid;  /* the first disc access is hle_disc_init on the main thread */
    return tid != io_main_tid;
}

static int arch_ready(void)
{
    if (!sdmc_arch_state)
        sdmc_arch_state = R_SUCCEEDED(FSUSER_OpenArchive(&sdmc_arch, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""))) ? 1 : -1;
    return sdmc_arch_state > 0;
}

static int file_is_open(const Hle3dsFile *f) { return f->fh || f->fp; }

static void file_close(Hle3dsFile *f)
{
    if (f->fh) { FSFILE_Close(f->fh); f->fh = 0; }
    if (f->fp) { fclose(f->fp); f->fp = NULL; }
}

static int close_oldest(void)
{
    unsigned oldest = HLE_3DS_MAX_VFILES;
    uint32_t stamp = UINT32_MAX;
    for (unsigned i = 0; i < vfile_count; ++i)
        if (file_is_open(&vfiles[i]) && vfiles[i].used < stamp) { oldest = i; stamp = vfiles[i].used; }
    if (oldest == HLE_3DS_MAX_VFILES) return 0;
    file_close(&vfiles[oldest]);
    vfile_open--;
    return 1;
}

static unsigned open_retries;

static int file_open_slot(unsigned index)
{
    Hle3dsFile *f = &vfiles[index];
    if (file_is_open(f)) { f->used = ++vfile_tick; return 1; }
    if (vfile_open >= HLE_3DS_MAX_OPEN && !close_oldest()) return 0;
    const int t = io_thread();
    const uint64_t t0 = now_ticks();
    for (int attempt = 0; attempt < 4 && !file_is_open(f); ++attempt) {
        if (attempt) {                     /* refused: free a handle (a service-side limit) and try again */
            if (vfile_open < 16 || !close_oldest()) break;   /* 16 open files always worked (b109-b116) */
            open_retries++;
        }
        if (!strncmp(f->path, "sdmc:", 5) && arch_ready()) {
            Handle h = 0;
            if (R_SUCCEEDED(FSUSER_OpenFile(&h, sdmc_arch, fsMakePath(PATH_ASCII, f->path + 5), FS_OPEN_READ, 0)))
                f->fh = h;
        }
        if (!f->fh) f->fp = fopen(f->path, "rb");
    }
    const uint64_t us = ticks_to_us(now_ticks() - t0);
    io_total[t].opens++; io_win[t].opens++;
    io_total[t].open_us += us; io_win[t].open_us += us;
    if (!t) hle_hitch_us[HITCH_DISC] += us;
    if (!file_is_open(f)) return 0;
    f->used = ++vfile_tick;
    f->pos = -1;
    vfile_open++;
    return 1;
}

int hle_plat_open(const char *path)
{
    char resolved[HLE_3DS_PATH_MAX];
    if (!resolve_path(path, resolved, sizeof(resolved))) return -1;
    for (unsigned i = 0; i < vfile_count; ++i)
        if (!strcmp(vfiles[i].path, resolved)) return file_open_slot(i) ? (int)i : -1;
    if (vfile_count >= HLE_3DS_MAX_VFILES) return -1;
    unsigned i = vfile_count;
    Hle3dsFile *f = &vfiles[i];
    memset(f, 0, sizeof(*f));
    if (snprintf(f->path, sizeof(f->path), "%s", resolved) >= (int)sizeof(f->path)) return -1;
    f->size = -1;
    f->pos = -1;
    f->valid = 1;
    if (!file_open_slot(i)) { memset(f, 0, sizeof(*f)); return -1; }
    if (f->fh) {
        u64 size = 0;
        if (R_FAILED(FSFILE_GetSize(f->fh, &size)) || size > (u64)LONG_MAX) return -1;
        f->size = (int64_t)size;
    } else {
        if (fseek(f->fp, 0, SEEK_END) != 0) return -1;
        long size = ftell(f->fp);
        if (size < 0 || fseek(f->fp, 0, SEEK_SET) != 0) return -1;
        f->size = size;
    }
    f->pos = 0;
    vfile_count++;
    return (int)i;
}

static int64_t raw_read(Hle3dsFile *f, uint64_t offset, void *dst, uint32_t size)
{
    if (f->fh) {
        u32 got = 0;
        if (R_FAILED(FSFILE_Read(f->fh, &got, offset, dst, size))) return -1;
        return (int64_t)got;
    }
    if (f->pos != (int64_t)offset && fseek(f->fp, (long)offset, SEEK_SET) != 0) return -1;
    size_t got = fread(dst, 1, size, f->fp);
    if (ferror(f->fp)) { clearerr(f->fp); f->pos = -1; return -1; }
    f->pos = (int64_t)offset + (int64_t)got;
    return (int64_t)got;
}

static void io_blocks_alloc(void)
{
    io_blocks_tried = 1;
    /* 512 KiB with a 96 MiB launch (mid / full profiles, ~60 MiB normal heap), 128 KiB in the 64 MiB launch */
    const unsigned want = envGetHeapSize() >= 56u * HLE_3DS_MIB ? IO_MAX_BLOCKS : 4u;
    while (io_nblocks < want) {
        uint8_t *p = malloc(IO_BLOCK);
        if (!p) break;
        io_blocks[io_nblocks].data = p;
        io_blocks[io_nblocks].file = -1;
        io_nblocks++;
    }
    LOG("3DS disc reads: native FS %s, block cache %u x %u KiB\n", sdmc_arch_state > 0 ? "on" : "unavailable (stdio)",
        io_nblocks, IO_BLOCK / 1024u);
}

static int64_t cached_read(int handle, IoStats *s0, IoStats *s1, uint64_t offset, uint8_t *dst, uint32_t size)
{
    Hle3dsFile *f = &vfiles[handle];
    uint32_t done = 0;
    while (done < size) {
        const uint64_t at = offset + done;
        const uint32_t index = (uint32_t)(at / IO_BLOCK), in = (uint32_t)(at % IO_BLOCK);
        IoBlock *b = NULL, *victim = &io_blocks[0];
        for (unsigned i = 0; i < io_nblocks; ++i) {
            if (io_blocks[i].file == handle && io_blocks[i].index == index) { b = &io_blocks[i]; break; }
            if (io_blocks[i].used < victim->used) victim = &io_blocks[i];
        }
        if (b) { s0->hits++; s1->hits++; }
        else {
            s0->misses++; s1->misses++;
            b = victim;
            b->file = -1;
            const int64_t got = raw_read(f, (uint64_t)index * IO_BLOCK, b->data, IO_BLOCK);
            if (got < 0) return done ? (int64_t)done : -1;
            b->file = handle;
            b->index = index;
            b->len = (uint32_t)got;
        }
        b->used = ++io_block_tick;
        if (in >= b->len) break;                                   /* end of file */
        uint32_t n = b->len - in;
        if (n > size - done) n = size - done;
        memcpy(dst + done, b->data + in, n);
        done += n;
        if (b->len < IO_BLOCK) break;                              /* a short block is the file's last */
    }
    return (int64_t)done;
}

int64_t hle_plat_pread(int handle, uint64_t offset, void *dst, uint32_t size)
{
    if (handle < 0 || (unsigned)handle >= vfile_count || !dst || offset > (uint64_t)LONG_MAX) return -1;
    Hle3dsFile *f = &vfiles[handle];
    if (!f->valid || !file_open_slot((unsigned)handle)) return -1;
    const int t = io_thread();
    const uint64_t t0 = now_ticks();
    if (!t && !io_blocks_tried) io_blocks_alloc();
    int64_t r;
    const int cacheable = size < 4096u || (int64_t)offset == f->next;
    if (!t && size < IO_BLOCK && io_nblocks && cacheable)
        r = cached_read(handle, &io_total[t], &io_win[t], offset, dst, size);
    else r = raw_read(f, offset, dst, size);
    f->next = r > 0 ? (int64_t)offset + r : -1;
    const uint64_t us = ticks_to_us(now_ticks() - t0);
    IoStats *s[2] = {&io_total[t], &io_win[t]};
    for (int k = 0; k < 2; ++k) {
        s[k]->reads++;
        s[k]->us += us;
        if (us > s[k]->max_us) s[k]->max_us = us;
        if (r > 0) s[k]->bytes += (uint64_t)r;
        if (size < 4096u) s[k]->small++;
    }
    if (!t) hle_hitch_us[HITCH_DISC] += us;
    return r;
}

static void io_line(const char *label, const IoStats *s)
{
    if (!s->reads && !s->opens) return;
    LOG("%s: %llu reads (%llu under 4 KiB), %llu KiB, %llu.%llu ms reading (max %llu.%llu ms), block cache %llu hits / "
        "%llu misses, %llu opens %llu.%llu ms\n", label, (unsigned long long)s->reads, (unsigned long long)s->small,
        (unsigned long long)(s->bytes / 1024u), (unsigned long long)(s->us / 1000u),
        (unsigned long long)(s->us / 100u % 10u), (unsigned long long)(s->max_us / 1000u),
        (unsigned long long)(s->max_us / 100u % 10u), (unsigned long long)s->hits, (unsigned long long)s->misses,
        (unsigned long long)s->opens, (unsigned long long)(s->open_us / 1000u),
        (unsigned long long)(s->open_us / 100u % 10u));
}

/* the renderer's 120-frame timing window: the SD time behind it, then the totals since start-up */
void hle_3ds_io_log_window(void)
{
    io_line("3DS disc reads (window, game thread)", &io_win[0]);
    io_line("3DS disc reads (window, stream reader)", &io_win[1]);
    io_line("3DS disc reads (since start, game thread)", &io_total[0]);
    io_line("3DS disc reads (since start, stream reader)", &io_total[1]);
    if (open_retries) LOG("3DS disc files: %u open, %u opens retried after the FS service refused one\n", vfile_open,
                          open_retries);
    memset(io_win, 0, sizeof io_win);
}

int64_t hle_plat_size(int handle)
{
    if (handle < 0 || (unsigned)handle >= vfile_count) return -1;
    return vfiles[handle].valid ? vfiles[handle].size : -1;
}

const char *hle_plat_disc_root(void) { return data_root; }

void hle_plat_log_write(const char *text, size_t size)
{
    if (!session_log) {
        char path[HLE_3DS_PATH_MAX];
        if (resolve_path("session.log", path, sizeof(path))) {
            /* create, close (commits the directory entry to the card), then append: a session that ends by a forced
               power-off (a hang on real hardware) still leaves its log behind */
            FILE *created = fopen(path, "wb");
            if (created) fclose(created);
            session_log = fopen(path, "ab");
            /* 16 KiB: newlib's default 1 KiB buffer made a burst of log lines one SD write per KiB */
            if (session_log) setvbuf(session_log, NULL, _IOFBF, 16u * 1024u);
        }
    }
    if (session_log) fwrite(text, 1, size, session_log);
}

void hle_plat_log_flush(void)
{
    if (!session_log) return;
    const uint64_t t0 = svcGetSystemTick();
    fflush(session_log);
    /* FSFILE_Flush commits the log to the card (a hang ends in a forced power-off). Once a second until the main loop
       (the boot is where hangs happened), then every 10 s: each commit took 17-25 ms on the game thread in Azahar
       (b118 async route: in nearly every 30 s window's slowest iteration), more on an SD card. */
    static uint64_t last_sync;
    const uint64_t sync_every = hle_mainloop_iters ? 10u * (uint64_t)SYSCLOCK_ARM11 : (uint64_t)SYSCLOCK_ARM11;
    if (t0 - last_sync >= sync_every) { last_sync = t0; fsync(fileno(session_log)); }
    if (!io_thread()) hle_hitch_us[HITCH_LOG] += ticks_to_us(svcGetSystemTick() - t0);
}

void hle_plat_milestone(const char *line)
{
    hle_plat_log_write(line, strlen(line));
    hle_plat_log_write("\n", 1);
    hle_plat_log_flush();
    if (!hle_3ds_gfx_bottom_owned()) printf("%s\n", line);   /* the log keeps it while the HUD owns the screen */
}

void hle_plat_result_line(const char *line) { hle_plat_milestone(line); }

int hle_plat_shot(const char *tag, char *why, unsigned why_size)
{
    (void)tag;
    if (why && why_size) snprintf(why, why_size, "3DS screenshot capture is not wired yet");
    return -1;
}

void hle_cheats_request(void) __attribute__((weak));   /* hle/3ds/hle_cheats.c */
/* Touch controls (hle/3ds/sa_touch.c, from RESA-3DS): tap the bottom screen to reveal the L3 / R3 buttons and the
   camera pad; the camera pad drags the right stick. */
static uint16_t apply_touch_controls(u32 keys, uint16_t pad, uint8_t sticks[4])
{
    touchPosition touch = {0};
    const int held = (keys & KEY_TOUCH) != 0;
    if (held) hidTouchRead(&touch);
    return (uint16_t)(pad | sa_touch_update(held, touch.px, touch.py, osGetTime(), sticks));
}
uint16_t hle_plat_pad_read(uint8_t sticks[4])
{
    hidScanInput();
    u32 keys = hidKeysHeld();
    /* Cheat keyboard (hle_cheats.c): L + R + ZL + ZR opens the 3DS software keyboard; the chord itself is swallowed
       so the game never sees those four buttons pressed together. */
    {
        static int chord_prev;
        const int chord = (keys & (KEY_L | KEY_R | KEY_ZL | KEY_ZR)) == (KEY_L | KEY_R | KEY_ZL | KEY_ZR);
        if (chord && !chord_prev && hle_cheats_request) hle_cheats_request();
        chord_prev = chord;
        if (chord) {
            sticks[0] = sticks[1] = sticks[2] = sticks[3] = 128;
            return 0;
        }
    }
    circlePosition circle = {0, 0}, cstick = {0, 0};
    hidCircleRead(&circle);
    if (!hle_3ds_extra_controls) {
        uint32_t cpp_keys;
        int16_t cpp_x, cpp_y;
        if (hle_3ds_cpp_read(&cpp_keys, &cpp_x, &cpp_y))
            return apply_touch_controls(keys, hle_3ds_pad_map_cpp(keys | cpp_keys, circle.dx, circle.dy, cpp_x, cpp_y, sticks), sticks);
        return apply_touch_controls(keys, hle_3ds_pad_map_old(keys, circle.dx, circle.dy, sticks), sticks);
    }
    irrstCstickRead(&cstick);
    /* The C-stick is the PS2 right stick (the camera). Hardware play found its vertical axis inverted, so
       x_cstick_invert_y defaults to 1; x_cstick_invert_x is there for the other axis (ps2rc.cfg). */
    if (hle_x_opt("cstick_invert_y", 1)) cstick.dy = (s16)-cstick.dy;
    if (hle_x_opt("cstick_invert_x", 0)) cstick.dx = (s16)-cstick.dx;
    hle_3ds_pad_map_sticks(circle.dx, circle.dy, cstick.dx, cstick.dy, sticks);
    return apply_touch_controls(keys, hle_3ds_pad_map_buttons(keys), sticks);
}

void hle_plat_backtrace(void) {}
#if HLE_3DS_PROF
/* profile builds: which hardware registers the slow memory path serves (address histogram, the top 12 logged after
   every 2^21 accesses); the host build attributes accesses to generated functions instead */
static struct { uint32_t address; uint64_t count; } mmio_hist[256];
static uint64_t mmio_total, mmio_other;
static void mmio_report(void)
{
    unsigned order[256], n = 0;
    for (unsigned i = 0; i < 256; ++i) if (mmio_hist[i].count) order[n++] = i;
    for (unsigned i = 0; i < n; ++i)
        for (unsigned j = i + 1; j < n; ++j)
            if (mmio_hist[order[j]].count > mmio_hist[order[i]].count) { unsigned t = order[i]; order[i] = order[j]; order[j] = t; }
    LOG("MMIO slow path: %llu accesses (%llu not tracked); top registers:", (unsigned long long)mmio_total,
        (unsigned long long)mmio_other);
    for (unsigned i = 0; i < n && i < 12u; ++i)
        LOG(" %08x x%llu", mmio_hist[order[i]].address, (unsigned long long)mmio_hist[order[i]].count);
    LOG("\n");
}
void hle_plat_note_mmio(void *ra, uint32_t address)
{
    (void)ra;
    unsigned h = (address >> 2) * 2654435761u >> 24;
    for (unsigned k = 0; k < 8u; ++k, h = (h + 1u) & 255u) {
        if (mmio_hist[h].count && mmio_hist[h].address != address) continue;
        mmio_hist[h].address = address;
        ++mmio_hist[h].count;
        goto counted;
    }
    ++mmio_other;
counted:
    if ((++mmio_total & ((1u << 21) - 1u)) == 0) mmio_report();
}
#else
void hle_plat_note_mmio(void *ra, uint32_t address) { (void)ra; (void)address; }
#endif
const char *hle_plat_fn_name(void *pc) { (void)pc; return NULL; }
int hle_plat_hw_totals(uint64_t total[20], uint64_t *us) { (void)total; (void)us; return 0; }
int hle_plat_hw_door(uint32_t raw[20]) { (void)raw; return 0; }

void *hle_plat_prof_alloc(size_t size) { return memalign(64, (size + 63u) & ~(size_t)63u); }
void *hle_plat_big_alloc(size_t size)
{
    void *p = memalign(64, (size + 63u) & ~(size_t)63u);
    if (p) memset(p, 0, size);
    return p;
}
void *hle_plat_stack_alloc(size_t size)
{
    void *p = memalign(64, (size + 63u) & ~(size_t)63u);
    if (!p) {
        struct mallinfo m = mallinfo();
        LOG("3DS stack allocation failed: bytes=%lu normal_used_KiB=%lu normal_free_bins_KiB=%lu linear_free_KiB=%lu\n",
            (unsigned long)size, (unsigned long)((unsigned)m.uordblks / 1024u),
            (unsigned long)((unsigned)m.fordblks / 1024u), (unsigned long)(linearSpaceFree() / 1024u));
        return NULL;
    }
    uint32_t *w = p;
    for (size_t i = 0; i < size / sizeof(*w); ++i) w[i] = HLE_3DS_STACK_PAINT;
    return p;
}

double hle_host_seconds(void)
{
    uint64_t us = ticks_to_us(now_ticks());
    if (!clock_start_us) clock_start_us = us;
    return (double)(us - clock_start_us) / 1000000.0;
}

uint64_t hle_plat_pace_now_us(void)
{
    return ticks_to_us(now_ticks()) - pace_shift_us;
}

void hle_plat_pace_adjust(int64_t us)
{
    pace_shift_us = (uint64_t)((int64_t)pace_shift_us + us);
}

void hle_plat_pace(uint64_t virtual_time)
{
    uint64_t due_us = virtual_time / EE_HZ * 1000000u + virtual_time % EE_HZ * 1000000u / EE_HZ;
    for (;;) {
        uint64_t now = hle_plat_pace_now_us();
        if (now >= due_us) return;
        uint64_t wait_us = due_us - now;
        if (wait_us > 1000000u) wait_us = 1000000u;
        svcSleepThread((s64)(wait_us * 1000u));
    }
}

int hle_plat_write_file(const char *name, const void *data, size_t size)
{
    char path[HLE_3DS_PATH_MAX];
    if (!resolve_path(name, path, sizeof(path))) return -1;
    for (unsigned i = 0; i < vfile_count; ++i)                 /* drop cached blocks of a file being replaced */
        if (!strcmp(vfiles[i].path, path))
            for (unsigned b = 0; b < io_nblocks; ++b) if (io_blocks[b].file == (int)i) io_blocks[b].file = -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    const size_t wrote = fwrite(data, 1, size, f);
    const int close_ok = fclose(f) == 0;
    return wrote == size && close_ok ? 0 : -1;
}

void hle_plat_disc_lock_create(void)
{
    LightLock_Init(&disc_lock);
    disc_lock_ready = 1;
}
void hle_plat_disc_lock(void) { if (disc_lock_ready) LightLock_Lock(&disc_lock); }
void hle_plat_disc_unlock(void) { if (disc_lock_ready) LightLock_Unlock(&disc_lock); }

void hle_plat_exit(int code)
{
    hle_plat_log_flush();
    hle_3ds_gfx_release_bottom();
    printf("\nPS2RC runtime exited with code %d. Press START to close.\n", code);
    for (;;) {
        if (!aptMainLoop()) break;
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    exit(code);
}

/* libctru/newlib has no timegm. Kept for the shared memory-card implementation if enabled later. */
time_t timegm(struct tm *t)
{
    static const int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int year = t->tm_year + 1900;
    int64_t days = (int64_t)(year - 1970) * 365;
    for (int y = 1970; y < year; ++y) if ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ++days;
    for (int m = 0; m < t->tm_mon; ++m) days += mdays[m] + (m == 1 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0));
    days += t->tm_mday - 1;
    return (time_t)((((days * 24 + t->tm_hour) * 60 + t->tm_min) * 60) + t->tm_sec);
}
