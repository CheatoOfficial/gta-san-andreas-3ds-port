#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <3ds.h>
#include "hle_3ds_cpp.h"
#include "hle_3ds_cpp_protocol.h"
static u32 ipc[16];
static uint8_t *mem;
static int new_model, deny_service, send_fail, handles, calls;
static unsigned index_in;
static u64 tick = SYSCLOCK_ARM11;
Result APT_CheckNew3DS(bool *out) { *out = new_model; return 0; }
Result srvGetServiceHandle(Handle *out, const char *name)
{
    assert(!strcmp(name, "ir:USER"));
    if (deny_service) return -1;
    *out = 1; ++handles; return 0;
}
Result svcCreateMemoryBlock(Handle *out, u32 addr, u32 size, unsigned own, unsigned other)
{
    assert(size == 4096 && own == 1 && other == 3);
    mem = (uint8_t *)addr; *out = 2; ++handles; return 0;
}
Result svcCloseHandle(Handle h) { assert(h == 1 || h == 2); --handles; return 0; }
u32 *getThreadCommandBuffer(void) { return ipc; }
u64 svcGetSystemTick(void) { return tick; }
static void word(unsigned off, uint32_t value) { memcpy(mem + off, &value, 4); }
Result svcSendSyncRequest(Handle h)
{
    assert(h == 1); ++calls;
    unsigned cmd = ipc[0] >> 16;
    if (send_fail && cmd == 0x0d) return -1;
    if (cmd == 0x18) {
        assert(ipc[1] == 4096 && ipc[2] == 2048 && ipc[3] == 32 && ipc[6] == 4);
        mem[8] = 2; index_in = 0;
    }
    if (cmd == 3) { word(0x18, 0); index_in = 0; }
    if (cmd == 9) mem[8] = 0;
    if (cmd == 0x19) { assert(ipc[1] == 1); word(0x18, 0); index_in = (index_in + 1) % 32; }
    ipc[1] = 0;
    return 0;
}
static void inject(const uint8_t *payload, unsigned n)
{
    /* Independent producer writes the documented receive descriptor and data. */
    uint8_t *frame = mem + 0x120;
    unsigned header = n < 64 ? 3 : 4;
    frame[0] = 0xa5; frame[1] = 1;
    if (header == 3) frame[2] = n;
    else { frame[2] = 0x40 | (n >> 8); frame[3] = n; }
    memcpy(frame + header, payload, n);
    frame[header + n] = hle_cpp_crc(frame, header + n);
    word(0x20 + index_in * 8, 0); word(0x24 + index_in * 8, header + n + 1);
    word(0x18, 1);
}
int main(void)
{
    uint32_t keys = 1; int16_t x = 1, y = 1;
    assert(!hle_3ds_cpp_read(&keys, &x, &y) && !keys && !x && !y);
    new_model = 1; assert(!hle_3ds_cpp_init() && !handles && !calls);
    new_model = 0; deny_service = 1; assert(!hle_3ds_cpp_init() && !handles);
    deny_service = 0; assert(hle_3ds_cpp_init() && handles == 2);
    assert(hle_3ds_cpp_init() && handles == 2); /* idempotent */
    assert(!hle_3ds_cpp_read(&keys, &x, &y));
    uint8_t cal[69] = {0x11, 0, 0, 64, 0};
    cal[7] = 8; cal[8] = 128;
    float one = 1; memcpy(cal + 9, &one, 4); memcpy(cal + 13, &one, 4);
    cal[20] = hle_cpp_crc(cal + 5, 15);
    inject(cal, 69);
    assert(!hle_3ds_cpp_read(&keys, &x, &y));
    uint8_t input[] = {0x10, 0xff, 0x0f, 0, 0, 0};
    inject(input, 6);
    assert(hle_3ds_cpp_read(&keys, &x, &y));
    assert(keys == (KEY_ZL | KEY_ZR | KEY_R) && x == 156 && y == -156);
    tick += SYSCLOCK_ARM11;
    assert(!hle_3ds_cpp_read(&keys, &x, &y) && !keys && !x && !y); /* stale */
    send_fail = 1; tick += SYSCLOCK_ARM11;
    assert(!hle_3ds_cpp_read(&keys, &x, &y) && !keys && !x && !y);
    hle_3ds_cpp_exit(); assert(!handles);
    hle_3ds_cpp_exit(); assert(!handles);
    puts("CPP transport: New bypass, unavailable service, calibration, input, stale/reset and cleanup passed");
    return 0;
}
