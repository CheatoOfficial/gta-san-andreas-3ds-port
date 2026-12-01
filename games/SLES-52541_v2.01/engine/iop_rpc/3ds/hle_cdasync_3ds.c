/* hle_cdasync_3ds.c - disc stream reads on a reader thread (3DS; ps2rc.cfg x_disc_async, default 1, from the first
 * main-loop iteration on). The 3DS counterpart of psp/hle_cdasync.c, which explains the PS2 protocol: Read only queues
 * the request, GetStatus answers 255 while it is open, Sync waits for it.
 *
 * Hardware (New 3DS, b105 profile build) measured io.disc at ~9.8 ms per main-loop iteration, all of it the game
 * thread blocked in SD reads. The reader thread runs on core 2 on a New 3DS (the exheader grants it: CanAccessCore2)
 * and otherwise on core 0 above the game thread, where it still overlaps the game with the time the FS service needs.
 * It uses the disc layer under its lock (hle_plat_disc_lock, hle_3ds_platform.c), never logs and never touches the
 * profiler; the game thread's own disc / audio file accesses wait for the read in progress.
 */
#include <3ds.h>
#include <string.h>
#include "hle.h"
#include "hle_hitch.h"
#include "hle_fast.h"

int hle_disc_read_lsn_quiet(uint32_t lsn, uint32_t nsect, void *dst);
void hle_plat_disc_lock_create(void);
/* APT hooks in hle_3ds_gfx.c set this while the HOME Menu has the app parked: no FS request from this thread then. */
extern volatile int hle_3ds_suspended;

#define NCH 8
static struct { volatile int busy; uint32_t lsn, n; void *dst; } job[NCH];
static volatile int ring[NCH * 2];
static volatile unsigned ring_w, ring_r;
static LightSemaphore sem_work;
static LightEvent ev_done[NCH];
static Thread th;
static int started, dead, opt = -1, core = -1;
static volatile int quitting, reader_exited;
static uint64_t st_reads, st_sectors, st_busy_polls, st_sync_waits, st_sync_us, st_reissue_waits, st_errors;
static uint32_t st_sync_max_us, st_read_max_us;
static uint64_t st_read_us;

static uint64_t now_us(void) { return svcGetSystemTick() / (SYSCLOCK_ARM11 / 1000000u); }

static void reader(void *arg)
{
    (void)arg;
    for (;;) {
        LightSemaphore_Acquire(&sem_work, 1);
        if (__atomic_load_n(&quitting, __ATOMIC_ACQUIRE)) { __atomic_store_n(&reader_exited, 1, __ATOMIC_RELEASE); return; }
        /* Suspended by the HOME Menu: park before touching the FS service (the game thread waits in aptMainLoop). */
        while (__atomic_load_n(&hle_3ds_suspended, __ATOMIC_ACQUIRE) && !__atomic_load_n(&quitting, __ATOMIC_ACQUIRE))
            svcSleepThread(20000000LL);
        if (__atomic_load_n(&quitting, __ATOMIC_ACQUIRE)) { __atomic_store_n(&reader_exited, 1, __ATOMIC_RELEASE); return; }
        unsigned r = ring_r;
        int ch = ring[r % (NCH * 2)];
        ring_r = r + 1;
        uint64_t t0 = now_us();
        if (hle_disc_read_lsn_quiet(job[ch].lsn, job[ch].n, job[ch].dst) != 0) st_errors++;
        uint32_t dt = (uint32_t)(now_us() - t0);
        st_read_us += dt;
        if (dt > st_read_max_us) st_read_max_us = dt;
        /* the data must be visible to the game thread's core before it can see the channel idle */
        __atomic_store_n(&job[ch].busy, 0, __ATOMIC_RELEASE);
        LightEvent_Signal(&ev_done[ch]);
    }
}

static int ready(void)
{
    if (opt < 0) opt = hle_x_opt("disc_async", 1);
    if (!opt || dead) return 0;
    if (!hle_mainloop_iters) return 0;            /* boot / loading screens: synchronous as before */
    if (started) return 1;
    hle_plat_disc_lock_create();
    LightSemaphore_Init(&sem_work, 0, NCH * 2);
    for (int i = 0; i < NCH; i++) LightEvent_Init(&ev_done[i], RESET_ONESHOT);
    bool new3ds = false;
    APT_CheckNew3DS(&new3ds);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (new3ds) { core = 2; th = threadCreate(reader, NULL, 0x4000, prio, 2, true); }
    if (!th) { core = 0; th = threadCreate(reader, NULL, 0x4000, prio > 0x18 ? prio - 1 : prio, 0, true); }
    if (!th) {
        LOG("disc stream async: reader thread NOT started - synchronous reads\n");
        dead = 1;
        return 0;
    }
    started = 1;
    LOG("disc stream async (x_disc_async=1): reader thread on core %d started at main-loop iteration %llu - Read "
        "queues, GetStatus 255 while reading, Sync waits\n", core, (unsigned long long)hle_mainloop_iters);
    return 1;
}

static void wait_ch(uint32_t ch, uint64_t *count)
{
    if (!__atomic_load_n(&job[ch].busy, __ATOMIC_ACQUIRE)) return;
    (*count)++;
    uint64_t t0 = now_us();
    while (__atomic_load_n(&job[ch].busy, __ATOMIC_ACQUIRE))
        LightEvent_WaitTimeout(&ev_done[ch], 200000000LL);
    uint32_t dt = (uint32_t)(now_us() - t0);
    st_sync_us += dt;
    if (dt > st_sync_max_us) st_sync_max_us = dt;
    hle_hitch_us[HITCH_DWAIT] += dt;
}

/* 1 = queued (the caller must not touch the buffer until GetStatus says 0), 0 = do it synchronously */
int hle_cdasync_read(uint32_t ch, uint32_t lsn, uint32_t n, void *dst)
{
    if (ch >= NCH || !ready()) return 0;
    wait_ch(ch, &st_reissue_waits);                /* a channel holds one request */
    LightEvent_Clear(&ev_done[ch]);
    job[ch].lsn = lsn;
    job[ch].n = n;
    job[ch].dst = dst;
    __atomic_store_n(&job[ch].busy, 1, __ATOMIC_RELEASE);
    unsigned w = ring_w;
    ring[w % (NCH * 2)] = (int)ch;
    __atomic_store_n(&ring_w, w + 1, __ATOMIC_RELEASE);
    st_reads++;
    st_sectors += n;
    LightSemaphore_Release(&sem_work, 1);
    return 1;
}

int hle_cdasync_status(uint32_t ch)
{
    if (ch >= NCH || !started) return 0;
    if (__atomic_load_n(&job[ch].busy, __ATOMIC_ACQUIRE)) { st_busy_polls++; return 255; }
    return 0;
}

void hle_cdasync_sync(uint32_t ch)
{
    if (ch < NCH && started) wait_ch(ch, &st_sync_waits);
}

/* HOME Menu close: let the read in progress finish (it holds the disc lock and writes guest RAM), then end the reader
   before the FS session closes under it. Queued requests are dropped; the game does not run again. */
void hle_cdasync_shutdown(void)
{
    if (!started) return;
    __atomic_store_n(&quitting, 1, __ATOMIC_RELEASE);
    LightSemaphore_Release(&sem_work, 1);
    /* the thread is detached (libctru frees it on return), so wait for its flag rather than join; at most 1 s */
    for (int i = 0; i < 100 && !__atomic_load_n(&reader_exited, __ATOMIC_ACQUIRE); i++) svcSleepThread(10000000LL);
    started = 0;
    dead = 1;
}

void hle_cdasync_report(void)
{
    if (!opt) return;
    LOG("disc stream async: %llu reads (%llu sectors) on the reader thread (core %d), %llu.%llu ms per read (max %u us), "
        "%llu errors (zero-filled); GetStatus answered 'reading' %llu times; the game thread waited %llu times in "
        "Sync + %llu times before re-using a channel, %llu ms in all (max %u us)%s\n", (unsigned long long)st_reads,
        (unsigned long long)st_sectors, core, (unsigned long long)(st_reads ? st_read_us / st_reads / 1000u : 0),
        (unsigned long long)(st_reads ? st_read_us / st_reads / 100u % 10u : 0), st_read_max_us,
        (unsigned long long)st_errors, (unsigned long long)st_busy_polls, (unsigned long long)st_sync_waits,
        (unsigned long long)st_reissue_waits, (unsigned long long)(st_sync_us / 1000u), st_sync_max_us,
        dead ? " - THE READER THREAD DID NOT START" : !started ? " - never started (no main loop)" : "");
}
