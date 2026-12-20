/* hle_cheats.c - the cheat keyboard (ported from RESA-3DS, Epic0522, PS2RC License v1.2).
 *
 * The pad trainer (hle_trainer.c) types a code into the pad, but the game's cheat detector never registered the
 * synthetic presses. RESA-3DS showed the direct route: call the game's own PAL cheat-input routine (0x59DB40) once
 * per character, restoring the guest context between calls, so the native toggles, help text, cheat stats and
 * mission effects all happen exactly as when the code is typed. The alias table is RESA's (hle_cheats_data.h).
 *
 * Hotkey: L + R + ZL + ZR opens the 3DS software keyboard. Type a PC cheat alias (e.g. AEZAKMI, HESOYAM) and
 * confirm. x_cheats=0 turns the keyboard off.
 */
#include <3ds.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hle.h"
#include "hle_plat.h"
#include "hle_fast.h"
#include "hle_cheats_data.h"

/* the translated PAL cheat-input routine: takes one character in r4 */
extern void fn_0059db40(R5900Ctx *c);

static volatile int requested;
static int on = -1;

void hle_cheats_request(void) { requested = 1; }

void hle_cheats_tick(R5900Ctx *c)
{
    if (!requested) return;
    requested = 0;
    if (on < 0) on = hle_x_opt("cheats", 1);
    if (!on) return;
    /* Only while the game is live: not in the pause menu, loading or a cutscene. */
    const uint32_t gp = c->r[28].w[0];
    if (!hle_mainloop_iters || gb(0x7005a0 + 104) || gb(gp + 3976)) return;

    const uint64_t before = hle_plat_pace_now_us();
    char text[40];
    const char *hint = "Enter cheat code";
    for (;;) {
        SwkbdState keyboard;
        swkbdInit(&keyboard, SWKBD_TYPE_QWERTY, 2, 39);
        swkbdSetHintText(&keyboard, hint);
        swkbdSetValidation(&keyboard, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
        const SwkbdButton pressed = swkbdInputText(&keyboard, text, sizeof text);
        if (pressed != SWKBD_BUTTON_CONFIRM) break;
        char normalized[64];
        unsigned at = 0;
        for (unsigned i = 0; text[i] && at < 63; ++i) {
            unsigned ch = (unsigned char)text[i];
            if (ch == ' ' || ch == '\t' || ch == '\n') continue;
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            normalized[at++] = (char)ch;
        }
        normalized[at] = 0;
        unsigned i = 0;
        const unsigned n = (unsigned)(sizeof sa_cheats / sizeof *sa_cheats);
        for (; i < n; ++i)
            if (!strcmp(normalized, sa_cheats[i].alias)) break;
        if (i == n) { hint = "Unknown code. Try again."; continue; }

        const R5900Ctx saved = *c;
        /* clear the game's cheat-input buffer, then feed each character to the native routine */
        sb_(0x890000 - 7200, 0);
        for (const char *p = sa_cheats[i].sequence; *p; ++p) {
            c->r[4].d[0] = (unsigned char)*p;
            fn_0059db40(c);
            *c = saved;
        }
        LOG("cheats: %s -> PAL native entry %u\n", normalized, sa_cheats[i].index);
        break;
    }
    /* the keyboard time must not count as game time in the pacer */
    hle_plat_pace_adjust((int64_t)(hle_plat_pace_now_us() - before));
}
