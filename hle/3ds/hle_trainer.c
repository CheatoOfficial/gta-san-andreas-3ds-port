/* hle_trainer.c - the trainer: the game's own cheat codes, typed by the port.
 *
 * Why cheats instead of memory writes: the cheat detector is the game's own supported input path, so the effects are
 * exactly the ones Rockstar wrote (full health and armour, the weapon sets, the wanted level), and there is no guest
 * address to find and keep correct across the disc's versions. The port already owns the pad: hle_plat_pad_read feeds
 * scePadRead, and this module can substitute a button sequence for the real pad while one plays.
 *
 * Hotkeys are L + R + SELECT + a direction, read from the real pad before any substitution, so they cannot fire by
 * accident during play. One button per TRAINER_STEP_US (40 ms = one PAL frame at 25 Hz, the rate the game's own
 * detector samples at), advanced on the clock rather than on reads because scePadRead may be called more than once
 * per frame. The real pad is swallowed while a sequence plays - the player does nothing during the ~0.5 s it takes.
 *
 * x_trainer=0 turns the whole thing off (default 1: the keys are the only way to reach a cheat, and a silent trainer
 * would be useless). Nothing here runs when no sequence is in flight.
 */
#include <3ds.h>
#include <string.h>
#include <stdint.h>
#include "hle.h"
#include "hle_fast.h"

/* DualShock 2 button bits, as hle_3ds_padmap.c produces them (1 << bit of the serial report). */
#define TB_SELECT   (1u << 0)
#define TB_START    (1u << 3)
#define TB_UP       (1u << 4)
#define TB_RIGHT    (1u << 5)
#define TB_DOWN     (1u << 6)
#define TB_LEFT     (1u << 7)
#define TB_L2       (1u << 8)
#define TB_R2       (1u << 9)
#define TB_L1       (1u << 10)
#define TB_R1       (1u << 11)
#define TB_TRIANGLE (1u << 12)
#define TB_CIRCLE   (1u << 13)
#define TB_CROSS    (1u << 14)
#define TB_SQUARE   (1u << 15)

/* The hotkey prefix: L + R + SELECT, then one direction picks the cheat. */
#define TRAINER_PREFIX (TB_L1 | TB_R1 | TB_SELECT)
#define TRAINER_STEP_US 40000u

typedef struct {
    const char *name;
    uint16_t hot;                 /* the direction that selects this cheat */
    const uint16_t *seq;
    unsigned len;
} TrainerCheat;

/* Personal-vehicle-health / full health and armour (the classic "full health" code). */
static const uint16_t seq_health[] = {
    TB_R1, TB_R2, TB_L1, TB_CROSS, TB_LEFT, TB_DOWN, TB_RIGHT, TB_UP, TB_LEFT, TB_DOWN, TB_RIGHT, TB_UP
};
/* Weapons set 1: 9mm, shotgun, micro SMG, assault rifle, rifle, rocket launcher, Molotovs. */
static const uint16_t seq_weapons[] = {
    TB_R1, TB_R2, TB_L1, TB_R2, TB_LEFT, TB_DOWN, TB_RIGHT, TB_UP, TB_LEFT, TB_DOWN, TB_DOWN, TB_DOWN
};
/* Never wanted: clears the wanted level. */
static const uint16_t seq_no_wanted[] = {
    TB_R1, TB_R1, TB_CIRCLE, TB_R2, TB_RIGHT, TB_LEFT, TB_RIGHT, TB_LEFT, TB_RIGHT, TB_LEFT
};
/* Raise wanted level by two stars. */
static const uint16_t seq_wanted_up[] = {
    TB_R1, TB_R1, TB_CIRCLE, TB_R2, TB_UP, TB_DOWN, TB_UP, TB_DOWN, TB_UP, TB_DOWN
};

static const TrainerCheat cheats[] = {
    {"full health and armour", TB_UP,    seq_health,    sizeof seq_health / sizeof seq_health[0]},
    {"weapons set 1",          TB_DOWN,  seq_weapons,   sizeof seq_weapons / sizeof seq_weapons[0]},
    {"never wanted",           TB_LEFT,  seq_no_wanted, sizeof seq_no_wanted / sizeof seq_no_wanted[0]},
    {"raise wanted level",     TB_RIGHT, seq_wanted_up, sizeof seq_wanted_up / sizeof seq_wanted_up[0]},
};

static int on = -1;
static int test_at = -2;                 /* x_trainer_test: seconds into the game to fire one code by itself */
static int test_code = -2;               /* x_trainer_test_code: which code (0 health, 1 weapons, 2 no-wanted, 3 wanted) */
static const TrainerCheat *playing;
static unsigned step;
static uint16_t holding;
static int releasing;                   /* 0 = pressing the current button, 1 = the release between two */
static uint64_t next_us;
static unsigned played;

static uint64_t now_us(void) { return svcGetSystemTick() / (SYSCLOCK_ARM11 / 1000000u); }

static void start(const TrainerCheat *cheat)
{
    playing = cheat;
    step = 1;                                   /* the first button goes out on this read */
    holding = cheat->seq[0];
    releasing = 0;
    next_us = now_us() + TRAINER_STEP_US;
    played++;
    LOG("trainer: %s (%u buttons)\n", cheat->name, cheat->len);
}

/* Called from hle_plat_pad_read with the real pad; returns what the game should see. */
uint16_t hle_trainer_pad(uint16_t real, uint8_t sticks[4])
{
    (void)sticks;
    if (on < 0) on = hle_x_opt("trainer", 1);
    if (test_at == -2) {
        test_at = hle_x_opt("trainer_test", 0);
        test_code = hle_x_opt("trainer_test_code", 3);
    }
    if (!on) return real;

    /* Self-test (x_trainer_test=S, x_trainer_test_code=N): fire one code S seconds after the first main-loop
       iteration, so the injection can be verified in an emulator run without pressing anything. */
    if (!playing && test_at > 0 && hle_mainloop_iters >= (uint64_t)test_at * 25u) {
        test_at = -1;
        if (test_code < 0 || test_code > 3) test_code = 3;
        LOG("trainer: self-test at %llu iterations (code %d)\n",
            (unsigned long long)hle_mainloop_iters, test_code);
        start(&cheats[test_code]);
        return holding;
    }

    if (playing) {
        const uint64_t t = now_us();
        if (t >= next_us) {
            if (releasing) {
                /* the release is over: press the next button, or finish */
                if (step >= playing->len) {
                    LOG("trainer: %s done\n", playing->name);
                    playing = NULL;
                    return real;
                }
                holding = playing->seq[step++];
                releasing = 0;
            } else {
                /* every button gets a full release after it: the game counts presses, and two identical buttons in a
                   row (R1, R1 in both wanted-level codes) are one long press without the gap. */
                holding = 0;
                releasing = 1;
            }
            next_us = t + TRAINER_STEP_US;
        }
        return holding;                          /* the real pad is swallowed while the code is typed */
    }

    if ((real & (TRAINER_PREFIX | TB_UP)) == (TRAINER_PREFIX | TB_UP)) { start(&cheats[0]); return holding; }
    if ((real & (TRAINER_PREFIX | TB_DOWN)) == (TRAINER_PREFIX | TB_DOWN)) { start(&cheats[1]); return holding; }
    if ((real & (TRAINER_PREFIX | TB_LEFT)) == (TRAINER_PREFIX | TB_LEFT)) { start(&cheats[2]); return holding; }
    if ((real & (TRAINER_PREFIX | TB_RIGHT)) == (TRAINER_PREFIX | TB_RIGHT)) { start(&cheats[3]); return holding; }
    return real;
}

void hle_trainer_report(void)
{
    if (!on || !played) return;
    LOG("trainer: %u cheat code(s) typed (x_trainer=1, L+R+SELECT + a direction)\n", played);
}
