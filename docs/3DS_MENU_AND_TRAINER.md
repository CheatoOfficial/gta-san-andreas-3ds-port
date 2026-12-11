# On-console menu and trainer: what is feasible, what is not

Status: design only (no code yet). Written after the owner asked for the port's extra settings to live in "GTA's
settings" and for a trainer and QoL options.

## The short version

* **The game's own Options menu is not a good home for new rows.** That menu is translated guest code (the frontend
  manager, `CMenuManager`): its item table is a fixed-size array in guest RAM, and its input, layout and draw walk are
  all part of the emulated game. Adding rows means finding and patching that table, its count, its scroll maths and its
  draw loop, one address at a time, in code we do not have symbols for - and a mistake corrupts the pause menu, which
  is the one screen a player cannot work around.
* **A port overlay is the sane route.** The port already has everything except the UI: a settings registry with labels,
  ranges, choice lists and live-apply hooks (`hle_settings_menu.c`), the apply path (`hle_cfg_set` /
  `hle_x_set` / `hle_tune_set`), a 2D path that can draw textured quads on either screen, and a font atlas in
  `hle_ge.c` (`font_tex`, 16x16 glyphs of 8x8) that the PSP text overlay already uses.
* **A trainer needs no UI at all to be useful.** The port hooks guest calls per site (`sites.def`: function + return
  address -> handler), which is exactly the mechanism a trainer needs. Config keys first, menu rows later.

## Phase 1 - trainer (no UI) - EXPERIMENTAL, in b198

`hle/3ds/hle_trainer.c` types the game's own cheat codes through the pad path: it owns the pad in `scePadRead` while a
code plays, so nothing else leaks into the sequence (the scripted route's held CROSS was masking it). Hold
**L + R + SELECT** and tap a direction:

| hotkey | code typed |
|---|---|
| L + R + SELECT + **Up** | full health and armour |
| L + R + SELECT + **Down** | weapons set 1 |
| L + R + SELECT + **Left** | never wanted (clears the stars) |
| L + R + SELECT + **Right** | raise wanted level (two stars) |

One press and one release per button at 40 ms, so repeated buttons (R1, R1) and edge-sensitive detectors work. `x_trainer=0`
turns it off; `x_trainer_test=S` (with `x_trainer_test_code=N`) fires one code S seconds into the game by itself.

**Verification state: the injection is proven, the codes are not.** In the route, the observed pad now reads exactly the
weapons sequence (`R1, release, R2, release, L1, release, R2, ...`), so the typing works - but the wanted-level and
weapons codes produced no visible change in two runs (the HUD, the world state and the captures stayed identical to the
control). That means one of: the button sequences differ in this PAL build, or the detector wants a different cadence.
Guessing again is not the way to settle it. A bounded search of the boot program (5.68 MB) for the sequences as
button-mask arrays found **nothing** - not little- or big-endian u16, not their inverses, not u32 forms - and the only
"CHEAT" strings in the file are clothing model names (`CHEAT8`, `CHEAT1`). So the table is not stored as raw masks: it
is most likely an array of button *ids* or a rolling input history compared against constants inside the routine that
consumes the pad. Settling it needs a reverse-engineering pass on that routine (the project's REA tooling is the right
instrument), not a data scan. The cheap alternative is a real console: the codes are the published PS2 ones, and with
the real pad nothing else leaks into the sequence, so a 30-second test on hardware may simply work where the emulator
route could not. Until then treat the hotkeys as unconfirmed, and money is not offered at all.

This is deliberately not memory writes: none of these effects needs a guest field address, and a wrong address in this
game corrupts state silently.

## Phase 1 (original plan) - trainer keys

New keys, all default off, all applied only to state the port can already reach:

| key | effect | how |
|---|---|---|
| `x_train_invincible` | player health stays at its maximum | per-frame write on the health field the game already updates |
| `x_train_money` | money pinned to a chosen value | write on the money field at the cash-update site |
| `x_train_wanted` | wanted level held at 0 | write on the wanted field each frame |
| `x_train_weapons` | every weapon with full ammo, once | one-shot write through the weapon list |
| `x_train_nofall` | no falling damage | hook the damage call closest to the fall test |

Rules, consistent with the rest of the project: each key is a `SITE` handler or a per-frame write in `hle_*`, each has
a log line when it acts, each is neutral (a no-op) when off, and none of them touch the simulation cadence - the game
still ticks 25 times a second.

The addresses come from the same workflow as the HUD and far-entity hooks: find the field, confirm it with a console
log, keep it behind a key until it reproduces. This is the piece that can be built and tested without any UI work.

## Phase 2 - the overlay menu (settings first)

A menu on the **bottom screen**, toggled by a combo (L + R + SELECT is taken by the frame counter; use L + R + START
or similar, and keep it out of the game's pad mapping). It draws with the existing 2D quad path:

1. a tiny text renderer: font atlas -> one 128x128 texture at init, each glyph a quad, a cursor and a small layout;
2. rows generated from `hle_settings_menu.c` (already grouped: Graphics, World, Performance, Controls) plus a
   `Preset` row (`performance` / `balanced` / `quality`) and a `Trainer` group from Phase 1;
3. input: D-pad/analogue to move, A to change, B to back, START to close; read with `hidScanInput` next to whatever
   the port already does for the guest pad, so the game does not see the menu keys;
4. the game keeps running underneath (the PSP menu pauses the guest thread; on 3DS the 25 Hz tick would stutter if we
   did that, so freeze the overlay's own state instead and let the game run).

Acceptance: with the menu closed, the route must stay pixel-identical and unchanged in time (the same gate every other
change goes through); with it open, the game must neither advance its pad state nor lose frames beyond the overlay cost.

## Phase 3 - QoL ideas worth measuring

Only things that do not change the simulation speed:

* **Widescreen HUD option** - the HUD already has `hud_scale` / `hud_layout`; a `hud_wide` row is nearly free.
* **No letterbox on cutscenes** - cosmetic 2D state, easy to gate.
* **Skip intro movies** - the converter has `--movies skip`; a runtime key could jump the movie player, but it changes
  when the game starts, so it needs its own measurement.
* **Colour/contrast tweak** - a 2D pass on the final image; cheap on PICA but it costs a full-screen blit, so it needs
  measuring before it ships.
* **Not planned**: any frame-rate "unlock", any render-at-60 decoupling, anything that changes the guest clock. Those
  are the physics changes the owner vetoed.

## What this deliberately does not do

* It does not put rows inside the game's Options screen.
* It does not ship any game data or a build of the game (see TAKEDOWN.md: the project distributes neither).
* It does not offer a 30 or 60 fps mode; the ceiling is the game's own 25 Hz PAL cadence (docs/3DS_PRESETS.md).
