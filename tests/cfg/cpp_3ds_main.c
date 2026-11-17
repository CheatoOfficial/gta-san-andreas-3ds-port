#include <assert.h>
#include <stdio.h>
#include "hle_3ds_cpp_protocol.h"

int main(void)
{
    /* CRC-8/SMBUS check vector, independent of the decoder. */
    assert(hle_cpp_crc((const uint8_t *)"123456789", 9) == 0xf4);
    uint8_t packet[] = {0xa5, 1, 6, 0x10, 0, 8, 128, 0xff, 0, 0};
    packet[9] = hle_cpp_crc(packet, 9);
    uint8_t ring[32] = {0}, out[80];
    for (unsigned i = 0; i < sizeof(packet); ++i) ring[(29 + i) % sizeof(ring)] = packet[i];
    assert(hle_cpp_packet(ring, sizeof(ring), 29, 10, out, sizeof(out)) == 6);
    assert(!memcmp(out, packet + 3, 6));
    assert(!hle_cpp_packet(ring, sizeof(ring), 29, 9, out, sizeof(out)));
    assert(!hle_cpp_packet(ring, sizeof(ring), 29, 10, out, 5));
    assert(!hle_cpp_packet(ring, sizeof(ring), 32, 10, out, sizeof(out)));
    ring[30] ^= 1;
    assert(!hle_cpp_packet(ring, sizeof(ring), 29, 10, out, sizeof(out)));
    /* Extended framing must survive wrapping and a nonzero high length byte. */
    uint8_t large[300] = {0xa5, 1, 0x41, 1};
    for (unsigned i = 4; i < 261; ++i) large[i] = (uint8_t)i;
    large[261] = hle_cpp_crc(large, 261);
    uint8_t output[257];
    assert(hle_cpp_packet(large, sizeof(large), 0, 262, output, sizeof(output)) == 257);

    HleCppCalibration cal;
    uint8_t response[69] = {0x11, 0, 0, 64, 0};
    /* First candidate corrupt, second valid: center 2048, scale 1. */
    uint8_t *record = response + 21;
    record[2] = 8; record[3] = 128;
    float scale = 1;
    memcpy(record + 4, &scale, 4); memcpy(record + 8, &scale, 4);
    record[15] = hle_cpp_crc(record, 15);
    assert(hle_cpp_calibration(response, sizeof(response), &cal));
    assert(cal.x == 2048 && cal.y == 2048 && cal.sx == 1);
    HleCppInput input;
    uint8_t neutral[] = {0x10, 0, 8, 128, 0xff, 0};
    assert(hle_cpp_input(neutral, sizeof(neutral), &cal, &input));
    assert(!input.x && !input.y && !input.buttons && input.battery == 31);
    neutral[4] = 0;
    assert(hle_cpp_input(neutral, sizeof(neutral), &cal, &input));
    assert(input.buttons == 0xe0);
    uint8_t extreme[] = {0x10, 0xff, 0x0f, 0, 0xff, 0};
    assert(hle_cpp_input(extreme, sizeof(extreme), &cal, &input));
    assert(input.x == 156 && input.y == -156);
    assert(!hle_cpp_input(extreme, 5, &cal, &input));
    extreme[0] = 0x11;
    assert(!hle_cpp_input(extreme, 6, &cal, &input));
    scale = NAN; memcpy(record + 4, &scale, 4);
    record[15] = hle_cpp_crc(record, 15);
    assert(!hle_cpp_calibration(response, sizeof(response), &cal));
    assert(!hle_cpp_calibration(response, 68, &cal));
    puts("CPP protocol: wrapped/extended framing, CRC, bounds, calibration, axes and active-low buttons passed");
    return 0;
}
