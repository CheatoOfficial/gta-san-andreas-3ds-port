/* hle_3ds_mcfs.c - 3DS file layer of the memory card HLE (hle/core/hle_memcard.c, hle_memcard.h), the counterpart of
 * hle/host/hle_mcfs_host.c on libctru's sdmc devoptab (stdio + dirent). The card is a folder under the data root
 * (hle_plat_disc_root(): sdmc:/3ds/ps2rc-sa/mc/). Standalone so 3ds-port/probes/mcfs-test can exercise it on Azahar.
 */
#include <3ds.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "hle_memcard.h"
#include "hle_fast.h"

#define MC_PATH_MAX 384
const char *hle_plat_disc_root(void);

/* Memory card in slot 1 = sdmc:/3ds/ps2rc-sa/mc/ (ps2rc.cfg x_memcard=0 leaves the slot empty). The core
   (hle_memcard.c) writes through temporary files and renames them, so an interrupted save keeps the previous one.
   Same layer as hle/host/hle_mcfs_host.c, on libctru's sdmc devoptab (stdio + dirent). */
int hle_plat_mc_config(char *root, size_t size)
{
    if (!hle_x_opt("memcard", 1)) return 0;
    snprintf(root, size, "%smc/", hle_plat_disc_root());
    return 1;
}

static void mc_from_tm(const struct tm *t, HleMcTime *out)
{
    out->sec = (uint8_t)t->tm_sec; out->min = (uint8_t)t->tm_min; out->hour = (uint8_t)t->tm_hour;
    out->day = (uint8_t)t->tm_mday; out->month = (uint8_t)(t->tm_mon + 1); out->year = (uint16_t)(t->tm_year + 1900);
}

void hle_plat_mc_now(HleMcTime *out)
{
    time_t now = time(NULL);
    struct tm t;
    gmtime_r(&now, &t);
    mc_from_tm(&t, out);
}
void hle_plat_mc_set_mtime(const char *path, const HleMcTime *t) { (void)path; (void)t; }

int hle_plat_mc_list(const char *dir, HleMcListFn fn, void *ctx)
{
    DIR *d = opendir(dir);
    if (!d) return -1;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char p[MC_PATH_MAX];
        struct stat st;
        snprintf(p, sizeof p, "%s%s%s", dir, dir[0] && dir[strlen(dir) - 1] == '/' ? "" : "/", e->d_name);
        if (stat(p, &st) != 0) continue;
        if (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode)) continue;
        time_t when = st.st_mtime ? st.st_mtime : time(NULL);
        struct tm tm;
        HleMcTime mt;
        gmtime_r(&when, &tm);
        mc_from_tm(&tm, &mt);
        fn(ctx, e->d_name, S_ISDIR(st.st_mode), S_ISDIR(st.st_mode) ? 0 : (uint32_t)st.st_size, &mt, &mt);
    }
    closedir(d);
    return 0;
}

int hle_plat_mc_exists(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return S_ISDIR(st.st_mode) ? 2 : 1;
}

/* the one cached data file (hle_memcard.h: the layer may keep one file open between calls) */
static FILE *mc_fp;
static int mc_fp_wr;
static char mc_fp_path[MC_PATH_MAX];

int hle_plat_mc_release(void)
{
    int result = mc_fp ? fclose(mc_fp) : 0;
    mc_fp = NULL;
    mc_fp_path[0] = 0;
    return result < 0 ? -1 : 0;
}

static FILE *mc_cached(const char *path, int wr, int create)
{
    if (mc_fp && !create && !strcmp(mc_fp_path, path) && (mc_fp_wr || !wr)) return mc_fp;
    if (hle_plat_mc_release() < 0) return NULL;
    FILE *f = fopen(path, create ? "w+b" : wr ? "r+b" : "rb");
    if (!f) return NULL;
    mc_fp = f;
    mc_fp_wr = wr;
    snprintf(mc_fp_path, sizeof mc_fp_path, "%s", path);
    return f;
}

int hle_plat_mc_mkdir(const char *path) { hle_plat_mc_release(); return mkdir(path, 0777) == 0 ? 0 : -errno; }
int hle_plat_mc_rmdir(const char *path) { hle_plat_mc_release(); return rmdir(path) == 0 ? 0 : -errno; }
int hle_plat_mc_remove(const char *path) { hle_plat_mc_release(); return unlink(path) == 0 ? 0 : -errno; }
int hle_plat_mc_rename(const char *from, const char *to)
{
    hle_plat_mc_release();
    if (hle_plat_mc_exists(to)) return -EEXIST;
    return rename(from, to) == 0 ? 0 : -errno;
}

int64_t hle_plat_mc_read(const char *path, uint32_t offset, void *dst, uint32_t size)
{
    FILE *f = mc_cached(path, 0, 0);
    if (!f || fseek(f, (long)offset, SEEK_SET) != 0) return -1;
    size_t got = fread(dst, 1, size, f);
    if (ferror(f)) { clearerr(f); return -1; }
    return (int64_t)got;
}

int64_t hle_plat_mc_write(const char *path, uint32_t offset, const void *src, uint32_t size, int create)
{
    FILE *f = mc_cached(path, 1, create);
    if (!f) return -1;
    if (!size) return 0;
    if (fseek(f, (long)offset, SEEK_SET) != 0) return -1;
    size_t put = fwrite(src, 1, size, f);
    if (ferror(f)) { clearerr(f); return -1; }
    return (int64_t)put;
}
