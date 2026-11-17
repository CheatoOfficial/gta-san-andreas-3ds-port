/* Optional Old 3DS Circle Pad Pro transport. No changes to installed libctru.
 * IPC/wire facts: 3dbrew IRUSER and Circle Pad Pro documentation; see 3DS_CPP.md.
 * No foreign implementation is incorporated. All service replies are checked.
 */
#include <3ds.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "hle_3ds_cpp.h"
#include "hle_3ds_cpp_protocol.h"

enum { SHARED = 4096, RECV = 2048, SEND = 1024, PACKETS = 32, SEND_PACKETS = 8,
       DATA_START = 0x20 + PACKETS * 8, DATA_SIZE = RECV - PACKETS * 8 };
static Handle service, memory;
static volatile uint8_t *shared;
static int initialized, connected, calibrated;
static unsigned packet_index, cal_offset;
static u64 retry_tick, request_tick, input_tick;
static HleCppCalibration calibration;
static HleCppInput input;

static Result submit(void)
{
    Result r = svcSendSyncRequest(service);
    return R_FAILED(r) ? r : (Result)getThreadCommandBuffer()[1];
}
static Result command(unsigned id, unsigned argc, u32 value)
{
    u32 *c = getThreadCommandBuffer();
    c[0] = IPC_MakeHeader(id, argc, 0);
    if (argc) c[1] = value;
    return submit();
}
static Result send_request(const uint8_t *p, unsigned n)
{
    u32 *c = getThreadCommandBuffer();
    c[0] = IPC_MakeHeader(0x0d, 1, 2);
    c[1] = n; c[2] = IPC_Desc_StaticBuffer(n, 0); c[3] = (u32)p;
    return submit();
}
static void reset_connection(void)
{
    connected = calibrated = 0;
    memset(&input, 0, sizeof(input));
    input_tick = 0;
    if (initialized) {
        command(9, 0, 0); /* Disconnect */
        command(3, 0, 0); /* ClearReceiveBuffer */
        command(4, 0, 0); /* ClearSendBuffer */
        packet_index = 0;
    }
}
void hle_3ds_cpp_exit(void)
{
    reset_connection();
    if (initialized) command(2, 0, 0); /* FinalizeIrnop */
    initialized = 0;
    if (memory) svcCloseHandle(memory);
    if (service) svcCloseHandle(service);
    memory = service = 0;
    free((void *)shared); shared = NULL;
}
int hle_3ds_cpp_init(void)
{
    if (initialized) return 1;
    bool is_new = true;
    if (R_FAILED(APT_CheckNew3DS(&is_new)) || is_new) return 0;
    if (R_FAILED(srvGetServiceHandle(&service, "ir:USER"))) { service = 0; return 0; }
    shared = memalign(SHARED, SHARED);
    if (!shared) goto fail;
    memset((void *)shared, 0, SHARED);
    if (R_FAILED(svcCreateMemoryBlock(&memory, (u32)shared, SHARED, MEMPERM_READ, MEMPERM_READWRITE))) goto fail;
    u32 *c = getThreadCommandBuffer();
    c[0] = IPC_MakeHeader(0x18, 6, 2);
    c[1] = SHARED; c[2] = RECV; c[3] = PACKETS; c[4] = SEND; c[5] = SEND_PACKETS;
    c[6] = 4; c[7] = IPC_Desc_SharedHandles(1); c[8] = memory;
    if (R_FAILED(submit())) goto fail;
    initialized = 1;
    retry_tick = request_tick = input_tick = 0;
    packet_index = 0;
    return 1;
fail:
    hle_3ds_cpp_exit();
    return 0;
}
static uint32_t shared_word(unsigned off)
{
    return *(volatile uint32_t *)(shared + off);
}
static int receive(uint8_t *payload, unsigned cap)
{
    /* BufferInfo.packet_count at 0x18; descriptors start at 0x20. */
    u32 count = shared_word(0x18);
    if (!count) return 0;
    if (count > PACKETS) return -1;
    unsigned d = 0x20 + packet_index * 8;
    size_t n = hle_cpp_packet(shared + DATA_START, DATA_SIZE, shared_word(d),
                             shared_word(d + 4), payload, cap);
    if (R_FAILED(command(0x19, 1, 1))) return -1;
    packet_index = (packet_index + 1) % PACKETS;
    return (int)n;
}
int hle_3ds_cpp_read(uint32_t *keys, int16_t *x, int16_t *y)
{
    if (keys) *keys = 0;
    if (x) *x = 0;
    if (y) *y = 0;
    if (!initialized) return 0;
    u64 now = svcGetSystemTick();
    if (shared[8] != 2) { /* connection_status */
        if (connected) { reset_connection(); retry_tick = now; }
        if (!retry_tick || now - retry_tick >= SYSCLOCK_ARM11) {
            command(9, 0, 0);
            command(6, 1, 1); /* RequireConnection: Circle Pad Pro */
            retry_tick = now;
        }
        return 0;
    }
    if (!connected) { connected = 1; cal_offset = 0; request_tick = 0; }
    /* Drain a bounded snapshot. No event waits or sleeps in the guest pad path. */
    for (unsigned i = 0; i < PACKETS; ++i) {
        uint8_t p[80];
        int n = receive(p, sizeof(p));
        if (n < 0) { reset_connection(); return 0; }
        if (!n) break;
        if (!calibrated && n == 69 && p[0] == 0x11 && p[1] == (cal_offset & 255) && p[2] == (cal_offset >> 8)) {
            if (hle_cpp_calibration(p, n, &calibration)) calibrated = 1;
            else cal_offset = cal_offset < 0x400 || cal_offset >= 0x7c0 ? 0x400 : cal_offset + 0x40;
            request_tick = 0;
        } else if (calibrated && hle_cpp_input(p, n, &calibration, &input)) input_tick = now;
    }
    if (!request_tick || now - request_tick >= SYSCLOCK_ARM11 / 4) {
        uint8_t p[6] = {2, 100, cal_offset & 255, cal_offset >> 8, 64, 0};
        unsigned size = 6;
        if (calibrated) { p[0] = 1; p[1] = 32; p[2] = 0x87; size = 3; }
        if (R_FAILED(send_request(p, size))) { reset_connection(); return 0; }
        request_tick = now;
    }
    if (!input_tick || now - input_tick > SYSCLOCK_ARM11 / 2) return 0;
    if (keys) *keys = ((input.buttons & 32) ? KEY_ZL : 0) | ((input.buttons & 64) ? KEY_ZR : 0) | ((input.buttons & 128) ? KEY_R : 0);
    if (x) *x = input.x;
    if (y) *y = input.y;
    return 1;
}
