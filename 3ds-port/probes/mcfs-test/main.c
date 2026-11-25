/* mcfs-test: exercises the 3DS memory-card file layer (hle/3ds/hle_3ds_mcfs.c) on a real sdmc - the operations
   hle/core/hle_memcard.c issues for a save: card folder, save folder, create / append / overwrite / truncate, the
   crash-safe rename of a finished temporary file, listing, removal. Game-free; results on screen and in
   sdmc:/mcfs-test.log. Runs as a 3DSX in Azahar or from the Homebrew Launcher. */
#include <3ds.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hle_memcard.h"

int hle_x_opt(const char *name, int def) { (void)name; return def; }
const char *hle_plat_disc_root(void) { return "sdmc:/mcfs-test/"; }

static FILE *logf;
static int failures, checks;
static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    if (logf) { va_start(ap, fmt); vfprintf(logf, fmt, ap); va_end(ap); fflush(logf); }
}
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; say("FAIL %d: ", __LINE__); say(__VA_ARGS__); say("\n"); } } while (0)

typedef struct { char names[16][64]; int dir[16]; uint32_t size[16]; int n; } Listing;
static void collect(void *ctx, const char *name, int is_dir, uint32_t size, const HleMcTime *m, const HleMcTime *c)
{
    (void)m; (void)c;
    Listing *l = ctx;
    if (l->n < 16) { snprintf(l->names[l->n], 64, "%s", name); l->dir[l->n] = is_dir; l->size[l->n] = size; l->n++; }
}
static int find(const Listing *l, const char *name)
{
    for (int i = 0; i < l->n; i++) if (!strcmp(l->names[i], name)) return i;
    return -1;
}

static void run(void)
{
    char root[256], dir[300], tmp[340], fin[340], other[340];
    CHECK(hle_plat_mc_config(root, sizeof root) == 1, "config");
    CHECK(!strcmp(root, "sdmc:/mcfs-test/mc/"), "root %s", root);
    /* a clean slate from an earlier run */
    snprintf(dir, sizeof dir, "%sBESLES-52541GTASA", root);
    snprintf(tmp, sizeof tmp, "%s/GTASAsf1._ps2rc_tmp", dir);
    snprintf(fin, sizeof fin, "%s/GTASAsf1", dir);
    snprintf(other, sizeof other, "%s/icon.sys", dir);
    hle_plat_mc_remove(tmp); hle_plat_mc_remove(fin); hle_plat_mc_remove(other); hle_plat_mc_rmdir(dir);
    hle_plat_mc_rmdir("sdmc:/mcfs-test/mc"); hle_plat_mc_rmdir("sdmc:/mcfs-test");

    /* the core creates the parent and the card folder when they are missing */
    CHECK(hle_plat_mc_exists("sdmc:/mcfs-test") == 0, "parent absent at start");
    CHECK(hle_plat_mc_mkdir("sdmc:/mcfs-test") == 0, "mkdir parent");
    CHECK(hle_plat_mc_mkdir("sdmc:/mcfs-test/mc") == 0, "mkdir card");
    CHECK(hle_plat_mc_exists("sdmc:/mcfs-test/mc") == 2, "card is a directory");
    Listing l = {0};
    CHECK(hle_plat_mc_list("sdmc:/mcfs-test/mc", collect, &l) == 0 && l.n == 0, "empty card lists nothing (%d)", l.n);

    CHECK(hle_plat_mc_mkdir(dir) == 0, "mkdir save folder");
    CHECK(hle_plat_mc_mkdir(dir) < 0, "mkdir of an existing name fails");
    CHECK(hle_plat_mc_exists(dir) == 2, "save folder exists");

    /* a save-sized file in 2 KB chunks through the one cached handle, then read back */
    enum { SAVE = 202752 };
    uint8_t *data = malloc(SAVE), *back = malloc(SAVE);
    for (int i = 0; i < SAVE; i++) data[i] = (uint8_t)(i * 31 + (i >> 9));
    int64_t w = 0;
    for (uint32_t off = 0; off < SAVE; off += 2048) {
        uint32_t n = SAVE - off < 2048 ? SAVE - off : 2048;
        w += hle_plat_mc_write(tmp, off, data + off, n, off == 0);
    }
    CHECK(w == SAVE, "chunked write %lld", (long long)w);
    CHECK(hle_plat_mc_release() == 0, "close/flush");
    CHECK(hle_plat_mc_exists(tmp) == 1, "temporary file exists");
    memset(back, 0, SAVE);
    int64_t r = 0;
    for (uint32_t off = 0; off < SAVE; off += 4096) r += hle_plat_mc_read(tmp, off, back + off, SAVE - off < 4096 ? SAVE - off : 4096);
    CHECK(r == SAVE && !memcmp(data, back, SAVE), "read back %lld bytes, equal %d", (long long)r, !memcmp(data, back, SAVE));
    CHECK(hle_plat_mc_read(tmp, SAVE - 100, back, 4096) == 100, "short read at the end");
    CHECK(hle_plat_mc_read(tmp, SAVE + 10, back, 16) == 0, "read past the end");

    /* overwrite in place (no create), and the cached read handle must see it */
    CHECK(hle_plat_mc_read(tmp, 0, back, 4) == 4, "read before overwrite");
    CHECK(hle_plat_mc_write(tmp, 1000, "XYZW", 4, 0) == 4, "overwrite in place");
    CHECK(hle_plat_mc_release() == 0, "close/flush");
    CHECK(hle_plat_mc_read(tmp, 998, back, 8) == 8 && !memcmp(back + 2, "XYZW", 4) && back[0] == data[998] &&
          back[6] == data[1004], "overwrite landed, neighbours intact");
    memcpy(data + 1000, "XYZW", 4);

    /* the crash-safe commit: finished temporary renamed over a name that does not exist yet */
    CHECK(hle_plat_mc_rename(tmp, fin) == 0, "rename tmp -> final");
    CHECK(hle_plat_mc_exists(tmp) == 0 && hle_plat_mc_exists(fin) == 1, "rename moved the file");
    CHECK(hle_plat_mc_write(other, 0, "icon", 4, 1) == 4, "second file");
    CHECK(hle_plat_mc_release() == 0, "close/flush");
    CHECK(hle_plat_mc_rename(other, fin) == -EEXIST, "rename onto an existing name is refused");
    r = 0;
    for (uint32_t off = 0; off < SAVE; off += 4096) r += hle_plat_mc_read(fin, off, back + off, SAVE - off < 4096 ? SAVE - off : 4096);
    CHECK(r == SAVE && !memcmp(data, back, SAVE), "renamed file intact");

    memset(&l, 0, sizeof l);
    CHECK(hle_plat_mc_list(dir, collect, &l) == 0, "list save folder");
    int fi = find(&l, "GTASAsf1"), oi = find(&l, "icon.sys");
    CHECK(l.n == 2 && fi >= 0 && oi >= 0, "listing has both files (%d entries)", l.n);
    if (fi >= 0) CHECK(!l.dir[fi] && l.size[fi] == SAVE, "listed size %u", (unsigned)l.size[fi]);
    memset(&l, 0, sizeof l);
    CHECK(hle_plat_mc_list(root, collect, &l) == 0 && l.n == 1 && l.dir[0], "card root lists the save folder");

    /* create = 1 on an existing file truncates it */
    CHECK(hle_plat_mc_write(other, 0, NULL, 0, 1) == 0, "recreate empty");
    CHECK(hle_plat_mc_release() == 0, "close/flush");
    memset(&l, 0, sizeof l);
    hle_plat_mc_list(dir, collect, &l);
    oi = find(&l, "icon.sys");
    CHECK(oi >= 0 && l.size[oi] == 0, "recreated file is empty (%u)", oi >= 0 ? (unsigned)l.size[oi] : 9999u);

    CHECK(hle_plat_mc_read(tmp, 0, back, 16) < 0, "reading a missing file fails");
    CHECK(hle_plat_mc_rmdir(dir) < 0, "rmdir of a non-empty folder fails");
    CHECK(hle_plat_mc_remove(fin) == 0 && hle_plat_mc_remove(other) == 0, "remove files");
    CHECK(hle_plat_mc_rmdir(dir) == 0 && hle_plat_mc_exists(dir) == 0, "rmdir empty folder");
    HleMcTime now;
    hle_plat_mc_now(&now);
    CHECK(now.year >= 2020 && now.month >= 1 && now.month <= 12, "clock %04u-%02u-%02u", now.year, now.month, now.day);
    free(data); free(back);
}

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    logf = fopen("sdmc:/mcfs-test.log", "w");
    say("mcfs-test: 3DS memory-card file layer\n");
    run();
    say("%s: %d checks, %d failures\n", failures ? "FAILED" : "PASSED", checks, failures);
    if (logf) { fclose(logf); logf = NULL; }
    say("START: exit\n");
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
    gfxExit();
    return 0;
}
