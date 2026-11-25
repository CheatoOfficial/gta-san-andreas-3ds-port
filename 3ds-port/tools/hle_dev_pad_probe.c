/* Deterministic controller input for local Azahar startup diagnostics only.
 * Do not enable this in a normal game or a distributed 3DSX. */
#include <stdint.h>
#include <math.h>
#include "hle.h"
#include "hle_w3d.h"
extern W3dCam w3d_cam;

#ifndef HLE_DEV_PAD_SCRIPTED
#define HLE_DEV_PAD_SCRIPTED 1
#endif

typedef struct {
    uint32_t begin_ms;
    uint32_t end_ms;
    uint16_t buttons;
    int8_t left_x;
    int8_t left_y;
} ProbeEvent;

#define START  (1u << 3)
#define UP     (1u << 4)
#define TRIANGLE (1u << 12)
#define CROSS  (1u << 14)
#define SQUARE (1u << 15)

static void log_player_state(void)
{
    const uint32_t ped = gw(0x0070A260u);
    const uint32_t model = ped ? gw(ped + 0x14u) : 0;
    const uint32_t vehicle = ped ? gw(ped + 0x5CCu) : 0;
    const uint32_t intro_ip = gw(0x006B26C4u);
    float position[3] = {0.0f, 0.0f, 0.0f};
    if (model) memcpy(position, gptr(model + 0x30u, sizeof position), sizeof position);
    LOG("3DS player probe: vtime %.3f s ped=%08x model=%08x pos=%.2f,%.2f,%.2f vehicle=%08x intro_ip=%08x\n",
        (double)hle_vtime / EE_HZ, ped, model, position[0], position[1], position[2], vehicle, intro_ip);
}

#if HLE_DEV_PAD_SCRIPTED
#define SKIP_PROMPT_AT(ms) \
    { (ms), (ms) + 200u, START, 0, 0 }, \
    { (ms) + 250u, (ms) + 850u, CROSS, 0, 0 }
static const ProbeEvent events[] = {
    /* The first chord is ignored; the second skips straight to the city. */
    SKIP_PROMPT_AT(40500), SKIP_PROMPT_AT(45500),
    /* Check movement and the nearby bike immediately after the observed city transition. */
    { 46500, 49500, UP, 0, -96 },
    { 49700, 50100, TRIANGLE, 0, 0 },
    { 50300, 54000, UP, 0, -96 },
    { 54100, 54500, TRIANGLE, 0, 0 },
    { 54600, 58000, UP, 0, -96 },
    /* The waypoint driver takes over at 58.1 seconds. */
};
#undef SKIP_PROMPT_AT
#endif

uint16_t hle_dev_pad(uint8_t sticks[4])
{
#if HLE_DEV_PAD_SCRIPTED
    const uint32_t now_ms = (uint32_t)(hle_vtime * 1000ull / EE_HZ);
    uint16_t buttons = 0;
    int8_t left_x = 0;
    int8_t left_y = 0;
    for (unsigned i = 0; i < sizeof(events) / sizeof(events[0]); ++i) {
        if (now_ms >= events[i].begin_ms && now_ms < events[i].end_ms) {
            buttons |= events[i].buttons;
            left_x = events[i].left_x;
            left_y = events[i].left_y;
        }
    }
    /* Keep the measured route on the open north/south street rather than walking
       into the roofed yard to the east or the closed alley to the west.
       Read the camera basis to steer toward world-space waypoints using only
       ordinary stick input. No player, health or world state is changed. */
    if (now_ms >= 58100u) {
        static unsigned waypoint;
        static const float points[][2] = {
            {2268.0f, -1262.0f}, {2268.0f, -1175.0f},
            {2268.0f, -1120.0f},
            {2268.0f, -1175.0f}
        };
        const uint32_t ped = gw(0x0070A260u);
        const uint32_t model = ped ? gw(ped + 0x14u) : 0;
        /* The active-camera global is cleared between draws; retain the renderer camera. */
        const uint32_t camera = w3d_cam.camera;
        buttons = 0; left_x = 0; left_y = 0;
        if (model && camera) {
            float p[3], basis[16];
            memcpy(p, gptr(model + 0x30u, sizeof p), sizeof p);
            memcpy(basis, gptr(camera + 0x20u, sizeof basis), sizeof basis);
            float dx = points[waypoint][0] - p[0];
            float dy = points[waypoint][1] - p[1];
            if (dx*dx + dy*dy < 16.0f) {
                waypoint = waypoint < 3u ? waypoint + 1u : 2u;
                dx = points[waypoint][0] - p[0];
                dy = points[waypoint][1] - p[1];
                LOG("3DS route waypoint: %u at %.1f,%.1f\n", waypoint, p[0], p[1]);
            }
            const float distance = sqrtf(dx*dx + dy*dy);
            /* Driver X includes half of depth (clip X = 2*X - Z). */
            const float right_x = 2.0f*basis[0] - basis[2];
            const float right_y = 2.0f*basis[4] - basis[6];
            const float right_length = sqrtf(right_x*right_x + right_y*right_y);
            const float forward_length = sqrtf(basis[2]*basis[2] + basis[6]*basis[6]);
            if (isfinite(distance) && distance > 0.01f &&
                right_length > 0.01f && forward_length > 0.01f) {
                float x = (dx*right_x + dy*right_y) / (distance*right_length);
                float y = -(dx*basis[2] + dy*basis[6]) / (distance*forward_length);
                x = fmaxf(-1.0f, fminf(1.0f, x));
                y = fmaxf(-1.0f, fminf(1.0f, y));
                left_x = (int8_t)(x * 127.0f);
                left_y = (int8_t)(y * 127.0f);
                buttons = CROSS;
                /* Retreat from an obstruction instead of repeatedly pushing into it. */
                static float last_x, last_y;
                static uint32_t moved_at;
                const float mx = p[0] - last_x, my = p[1] - last_y;
                if (!moved_at || mx*mx + my*my > 1.0f) {
                    last_x = p[0]; last_y = p[1]; moved_at = now_ms;
                } else if (now_ms - moved_at >= 2000u) {
                    buttons |= SQUARE;
                    waypoint = waypoint == 2u ? 3u : 2u;
                    moved_at = now_ms;
                    last_x = p[0]; last_y = p[1];
                    LOG("3DS route obstacle: reverse toward waypoint %u at %.1f,%.1f\n",
                        waypoint, p[0], p[1]);
                }
            }
        }
    }
    static uint16_t previous_buttons = 0xFFFFu;
    static int8_t previous_x = 0x7F;
    static int8_t previous_y = 0x7F;
    /* The path between input changes: position and facing once a second while the route runs. */
    static uint32_t next_track_ms = 46000u;
    if (now_ms >= next_track_ms && now_ms < 420000u) {
        next_track_ms = now_ms - now_ms % 1000u + 1000u;
        const uint32_t ped = gw(0x0070A260u);
        const uint32_t model = ped ? gw(ped + 0x14u) : 0;
        float m[16] = {0};
        if (model) memcpy(m, gptr(model, sizeof m), sizeof m);
        LOG("3DS route track: vtime %.1f s pos=%.1f,%.1f,%.1f facing=%.2f,%.2f\n",
            (double)hle_vtime / EE_HZ, m[12], m[13], m[14], m[4], m[5]);
    }
    if (buttons != previous_buttons || left_x != previous_x || left_y != previous_y) {
        LOG("3DS scripted pad: vtime %.3f s mask=%04x left=%02x,%02x\n",
            (double)hle_vtime / EE_HZ, buttons, (uint8_t)(left_x + 0x80), (uint8_t)(left_y + 0x80));
        log_player_state();
        hle_plat_log_flush();
        previous_buttons = buttons;
        previous_x = left_x;
        previous_y = left_y;
    }

    if (sticks) {
        sticks[2] = (uint8_t)(left_x + 0x80);
        sticks[3] = (uint8_t)(left_y + 0x80);
    }
    return buttons;
#else
    (void)sticks;
    return 0;
#endif
}

void hle_dev_pad_observe(uint16_t buttons, const uint8_t sticks[4])
{
    static uint16_t previous_buttons = 0xFFFFu;
    static uint8_t previous_left_x = 0xFFu, previous_left_y = 0xFFu;
    const uint8_t left_x = sticks ? sticks[2] : 0x80u;
    const uint8_t left_y = sticks ? sticks[3] : 0x80u;
    if (buttons != previous_buttons || left_x != previous_left_x || left_y != previous_left_y) {
        LOG("3DS observed pad: vtime %.3f s mask=%04x left=%02x,%02x\n",
            (double)hle_vtime / EE_HZ, buttons, left_x, left_y);
        log_player_state();
        hle_plat_log_flush();
        previous_buttons = buttons;
        previous_left_x = left_x;
        previous_left_y = left_y;
    }
}
