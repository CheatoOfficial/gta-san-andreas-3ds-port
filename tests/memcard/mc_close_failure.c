/* Run the real core + 3DS stdio file layer on synthetic host files; inject fclose failure. */
#define main existing_mc_main
#include "mc_unit.c"
#undef main
#include <errno.h>
static int fail_close;
static int checked_fclose(FILE *f) {
    int r = fclose(f);
    if (fail_close) { fail_close = 0; errno = ENOSPC; return EOF; }
    return r;
}
const char *hle_mc_host_dir;
int hle_x_opt(const char *name, int def) { (void)name; return def; }
const char *hle_plat_disc_root(void) { return ""; }
#define fclose checked_fclose
#define hle_plat_mc_config unused_3ds_config
#include "../../hle/3ds/hle_3ds_mcfs.c"
#undef hle_plat_mc_config
#undef fclose
int hle_plat_mc_config(char *root, size_t n) { snprintf(root, n, "%s/", hle_mc_host_dir); return 1; }
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    mode = "close-failure";
    snprintf(card, sizeof card, "%s", argv[1]);
    hle_mc_host_dir = card;
    hle_ram_end = 16u << 20; hle_ram = calloc(1, hle_ram_end);
    call(hle_fn_sceMcInit, 1, 0u);
    int fd = mc_open("/save", 0x203);
    memcpy(hle_ram + G_BUF, "OLD!", 4);
    CHECK(fd >= 0 && mc_write(fd, G_BUF, 4) == 4 && mc_close(fd) == 0, "original save");
    for (int empty = 0; empty < 2; ++empty) {
        fd = mc_open("/save", 0x203);
        CHECK(fd >= 0, "open staged replacement");
        if (!empty) {
            memcpy(hle_ram + G_BUF, "NEW!", 4);
            CHECK(mc_write(fd, G_BUF, 4) == 4, "buffered write succeeds");
        }
        fail_close = 1;
        CHECK(mc_close(fd) == -3, "close failure reaches game, including empty create");
        char path[600], bytes[4]; snprintf(path, sizeof path, "%s/save", card);
        FILE *f = fopen(path, "rb");
        CHECK(f && fread(bytes, 1, 4, f) == 4 && !memcmp(bytes, "OLD!", 4), "old save survives");
        fclose(f);
        snprintf(path, sizeof path, "%s/save._ps2rc_new", card);
        CHECK(hle_plat_mc_exists(path) == 0, "incomplete save never promoted");
    }
    /* An unrelated operation may release the cached writer before its Close. */
    fd = mc_open("/save", 0x203);
    CHECK(fd >= 0 && mc_write(fd, G_BUF, 4) == 4, "interleaved staged write");
    fail_close = 1;
    int other = mc_open("/other", 0x203);
    CHECK(other >= 0 && mc_close(other) == 0, "interleaved open and close");
    CHECK(mc_close(fd) == -3, "earlier close failure remains attached to writer");
    fd = mc_open("/save", 0x203);
    memcpy(hle_ram + G_BUF, "GOOD", 4);
    CHECK(fd >= 0 && mc_write(fd, G_BUF, 4) == 4 && mc_close(fd) == 0, "later save succeeds");
    puts("PASS buffered fclose failure preserves old save (data and empty create)");
    return 0;
}
