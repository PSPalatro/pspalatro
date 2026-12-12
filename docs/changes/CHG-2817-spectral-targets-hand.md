---
type: doc
status: done
area: project
tags: [bug, events, draw, layout, hardware-batch]
---

# CHG-2817-spectral-targets-hand

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

# The #2817 hardware batch

*This record holds the whole batch. The file name is its first landing (the spectral fix); the other sub-fixes of #2817 are folded in here because one issue holds one record.*

One record for one issue. #2817 is a hardware pass: seven defects reported against
`PSPalatroD1` (`f3bb0dfa`), with the issue itself noting that the first four "may
share a clip/draw-order cause with the sidebar loss". They did, in part — #2815's
vertex-ring defect was that cause — and the rest split into separate defects, each
fixed and verified on its own branch. This record holds the batch.

## 1. Targeted spectrals did nothing (fixed)

Talisman, Aura, Trance, Medium, Deja Vu and Cryptid walked
`g_game_state.played_hand` instead of `g_game_state.hand`. `played_hand` is emptied
before every pick-hand screen (`game.c:261`, `events_score.c:1473`), so it was empty
at every moment a consumable can be used: the loops iterated zero times, the
consumable was removed anyway, and `scoring.selected_cards_count` was zeroed while
the card kept `selected = true` — card spent, nothing changed, Play then refused
until the card was re-toggled. Tarot had been moved to `hand` for #981; this file
never followed.

Test first: `test_spectral_targeted_apply_to_hand` drives Trance, Deja Vu and
Talisman through the real handler. Failed on the seal assertion before (`exit 134`),
passes after.

Two further silent-loss paths found while tracing it, deliberately NOT bundled:
`game_items.c` dispatches `USE_SPECTRAL` with no target guard (tarot calls
`game_util_can_tarot_be_used`), and `game_shop.c:144` dispatches it from
`INPUT_FOCUSED_ZONE_SHOP_SINGLES` while the handler only resolves the consumables
zone. Both still lose a card silently.

Nothing spectral converts to Spades — that is The World, a tarot, whose handler was
already correct.

## 2. The sealed pack was half a card, frame-centred (fixed)

`game_draw_booster_open_beat()` drew both halves at the same `y` (`cy - half`) from
the same texels, so at `tear == 0` the two quads were identical: a 45.9x42.6 card
back instead of a 45.9x85.1 pack, and the tear parted two copies of the upper half.
It was centred on `SCREEN_WIDTH / 2` (240) rather than the play area (292), since
the sidebar owns x<104.

Lower half now sits below the centre line sampling the cell's lower half; `/ 2.0f`
not `/ 2`, because `/ 2` on a 93 px cell left a 1 px UV gap once the halves were
positioned. Test first: `test_booster_pack_is_one_tall_card`, red on the tiling
assert, green after.

## 3. The pick row was laid out in a stale container (fixed)

`DRAW_BOOSTER_ITEMS_X 142` + `WIDTH 350` = 492 on a 480-wide screen, left over from
a 118-wide sidebar: row centre 317, 25 px right of the play area, zone band 12 px
off the right edge. Two more things went wrong around it. `game_util_get_item_position()`
returns a CENTRE on its even-spacing branch and the emplace code read it as a left
edge, so the row's centre landed at `start_x + width/2` by accident. And the restore
path re-derived the same row with `CARD_WIDTH` instead of `BOOSTER_CARD_WIDTH` and
neither half-growth offset, so a restored pack differed from a fresh open.

One rule now lives in `src/booster_row.h` and the fresh open, the restore path, the
prompt and the zone band all read it: fixed 8 px gap (the spec's, not a
container-dependent 39 px), centred on the play area. `DRAW_BOOSTER_ITEMS_Y` stays
198 and is documented as the row's VISUAL top — an arcana pack draws its hand at
100..148, so 198 is the first clear line below it. The "86 px too low" in the
original report compared the hand path against the tree path, which has no hand
above it and legitimately centres at 112.

Two corrections this forced, both worth keeping: `draw.x` is the LEFT edge of the
UNSCALED box (four call sites and `graphics.c:1105` agree), not its centre; and
`game_util_get_item_position`'s two branches have incompatible contracts, which is
why a fixed-width container could never express this row.

Test first: `test_booster_open` asserts the row centre against the play-area centre
for 2, 3 and 5 slots, and asserts the restore path places exactly the rule's values.
Red at 280.0/284.0 and at the old restore x, green after. Against the old code the
same assertion fails at `d->x`, which is the restore path's drift stated as a number.

Landed as its own PR rather than with the sealed-pack fix: that one was a
regression fix for a crash (#2821) and this is an intended layout change, so they
were separated to keep the regression's diff readable.

## 4. hbox reserved gaps for hidden children (fixed)

`layout_hbox()` reserved `gap * (child_count - 1)` while the placement loop skips
invisible children, so any row with hidden children sat left of centre by half the
surplus — measured at 12 px for two slots and 8 px for three. Test first: the row
centre assertion above, red before.

## 5. What the batch left standing

- **The four "invisible" items**: the ring defect (#2815) explains their shape, and
  the audit found separate defects behind the rest.

  The chips/mult counters are FIXED: their pill is filled with the accent colour and
  the label carried the same accent, so each number was drawn in its own background
  — invisible in every phase, not only while scoring. Confirmed from hardware
  ("I can't see the mult value and chip value, the text might be the same colour as
  the container"). White text plus a shadow, matching the stat values beneath them.
  `test_sidebar` now asserts the value is legible on its pill; red before with
  "chips value is painted in its own pill colour ffff9900".

  Arcana/Spectral pack items are FIXED: that branch materialises its contents at
  the pack position and never called `game_init_draw_object()`, so `draw.alpha`
  stayed 0 — the materialize dissolve was the only thing that ever raised it, and
  reduced motion skips the dissolve. With reduced motion on, the whole row (backs
  included) drew invisible, which is the owner's "tarot cards go invisible (pack
  UI)". The slot branch was unaffected: it goes through
  `game_set_initial_final_shop_booster_item_position()`, which does initialise.
  `test_booster_open` opens an ARCANA pack with reduced motion on and asserts every
  item is drawable; red before with "arcana item 0 has draw.alpha 0.00".

  The in-run joker tooltip is FIXED: `game_draw_item_cards()` drew the focus zoom
  and no hint, because the only call lived in `game_draw_top_jokers()` — which the
  flat-array rewrite disabled (#2311). The shop rail never had the bug, so the fix
  mirrors its shape: hand `game_draw_joker_hint()` the tray slot position and put
  the real one back afterwards. It is its own entry point,
  `game_draw_focused_joker_hint()`, so a host suite can assert the dispatch without
  the GE: red before with `g_hint_calls == 1` (a no-op function), green after.
- **Music at a context switch CRASHED the game on hardware** (fixed): entering the
  shop killed the run. Every context but the menu fell back to the menu track
  because the five tracks cannot fit the heap, and the fallback stopped and
  re-entered the `OggVorbis_File` that was ALREADY decoding, without a rewind. The
  hardware log names the frame: the last line is `stage 3 SHOP` at frame 3524,
  after `audio_us` jumped to 69 ms. The host suites cannot see it — they have no
  audio thread. The fallback is gone: a missing track is silence plus a
  `music_missing` log, never a re-entry. This removes the crash and the crackle at
  a switch, and leaves the "music does not change" symptom for the residency fix
  below.
- **Audio crackle**: two mechanisms, now instrumented rather than guessed at.
  (a) The shop pop is the context switch on a track that never changes: the guard
  tested the requested context while the fallback collapsed every context onto the
  menu track, so entering the shop stopped and re-entered the decoder already
  playing — emptying the ring (a hole) and resuming mid-phrase (a step). Removing
  the fallback removes the flush with it. (b) The menu crackle is the mix having no
  headroom: at the shipped defaults `gain_i` computes to 32768, i.e. music at
  unity, and SFX are summed on top and hard-clipped; menu repeat plays
  `highlight1.ogg` (0.300 s) at ~10/s, so three voices overlap continuously. Which
  of clipping and starvation it is cannot be settled from source, so
  `audio_update()` now logs `audio_clip` (samples that hit a rail) and
  `audio_underrun` (worst run of empty callbacks) once a second, and only when
  non-zero. One run at a reproducible moment names the cause; silence in those
  lines is a result too. First hardware run: `audio_clip` never fired, so mix
  clipping is RULED OUT; `audio_underrun` reported 641 callbacks, which was the
  instrument's own flaw — with the fallback gone most contexts have no track and
  the callback zero-fills by design, so the counter now only counts empties while
  `ogg_id >= 0`, which is the only state where an empty ring means starvation.
- **Hardware crashes could not name their screen**: `frame_end`/`render` are
  emitted only on a CHANGE, and the log is truncated at the crash, so three runs in
  a row ended with no stage line — the owner's description and the log disagreed
  about where the game was. A per-second `screen` heartbeat (stage, sub_stage,
  layer) now makes the last line before any crash name the screen within a second.
  It logs at `DBG_LVL_DEBUG`, which is where `DBG_CAT_FRAME`'s threshold sits — the
  first revision passed INFO and was filtered, so it wrote nothing at all.
- **Crash logs destroyed themselves**: `debug_log_init` removed and truncated a
  version-named file on every boot, so a crash's log was destroyed by the relaunch
  that followed it. Three hardware investigations in a row read a LATER session and
  reported the wrong screen — a 441-frame menu session that died entering blind
  select, while the owner had been in-game the whole time. Init now takes the first
  free suffix (`_1`..`_9`), so a crash log survives the boot after it.
  `src/debug_log.c` was linked by no host suite, so the first attempt split the
  picker into `debug_log_path.c` to make it linkable — and that broke the PSP link:
  the unity build includes sources from `main.c`, which was not updated, so
  `main` could not produce a release EBOOT at all. The picker now lives inside
  `debug_log.c` and is covered by `test_debug_log` (which also pins the rotation:
  base, then `_1`..`_9`, cap at `_9`). No new source file, no unity-build edit.
- **The menu→blinds hand-off crashes on hardware only**: the heartbeat puts it at
  frame 660-670, `sub 4` (`GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS`), dead before the
  stage ever reports BLINDS. The emulator reproduces neither that transition (render
  slot 18 dumps cleanly at the hand-off frame) nor the blinds screen (a
  `DEBUG_WARP_STAGE=1` build enters BLINDS and runs 240+ frames), so there is no
  host stack and the failure is hardware-specific — a freed pointer reads as a wild
  one on a PSP and as untouched memory on the emulator. `game_start_run()` now logs
  `start_run_step` before and after `ui_screen_invalidate(UI_SCREEN_MENU)`, after
  `game_save_run()` and after `hover_feedback_reset()`, so the next hardware run
  names the call it died in.
  The next hardware run carried NO `start_run_step` line at all, which puts the
  death inside the ceremony itself, before the hand-off — and the ceremony animates
  the whole deck. The rotated-fan pool can therefore run out, and its overflow path
  did exactly what crashed the ingame capture: a mid-frame `GU_FINISH` +
  `sceGuStart`. The pool is now 256 slots, overflow serves the fan from a small
  list allocation instead of restarting the list, and it logs `fan_pool_overflow`,
  so the next run says whether the pool was the cause.
- **The crash moved, and got narrower**: with the fan overflow fixed the ceremony now
  COMPLETES (`start_run_done` fires, which it never had) and the game dies on the
  FIRST BLINDS FRAME — `os:"blinds"` appears once and the log ends. `fan_pool_overflow`
  never fired, so the pool was not the limit. `game_draw_blind_select()` now logs
  `blinds_step` at six points (enter, chrome, card fills, ui_draw, focus pass, boss
  skull, deck) for the screen's first three frames, so the next hardware run names
  the draw call rather than the frame.
- **The first in-game log since #2815**: the run STARTED (`start_run_done`), the
  blinds frame drew all seven `blinds_step`s, and the game ran in `stage 2` for
  ~800 frames with a steady 2228 quads. It then died at a FRAME BOUNDARY while
  `sub 12` (`GAME_SUBSTAGE_PAUSE_OVERLAY`), `layer 4` (`LAYER_PAUSE`) — so the
  trigger was an action in the pause menu, not a draw. The log recorded no inputs,
  so `game_input_update()` now logs `input_press` (button mask, focus zone,
  substage) on every edge: the next run names the button that precedes the death.
  No `fan_pool_overflow` in that session, so the fan pool is cleared for it.
- **A crash I introduced, and the class behind it**: the `input_press` line used the
  key `buttons_u`. `debug_log_event()` infers the value's type from the key suffix
  and knows only `_i`, `_f` and `_s` (the default) — an unknown suffix therefore fell
  into the STRING branch, read an `int` as a `char *` and printed a wild pointer. The
  game died on the first button press in the menu, on hardware, while the same
  binary booted and ran in the emulator because its memory layout happened to
  survive the deref. The key is `buttons_i` now, and the logger treats any suffix
  other than `_s` as an int, so the trap cannot be walked into again.
- **ROOT CAUSE of the crash chain, found by bisect (2026-12-11)**: the per-batch
  vertex allocation introduced with the ring fix reserved `MAX_QUADS * 2 * 24` bytes
  for EVERY batch — 6144 B at 128 quads. The display list is 262144 B, so only
  **42 batches** fitted, while an in-game frame draws **110-111** (measured in the
  hardware logs). Every such frame overflowed the list and drove the allocator
  through its mid-frame `GU_FINISH` + `sceGuStart` path repeatedly — the one pattern
  known to crash this game. That single fault explains run start, the pause menu and
  the fifth card, and why the menu survived (34 batches ≈ 209 KiB, just under) and
  why the pre-ring build `v4304` played fine (no vertices in the list at all).
  `MAX_QUADS` is now 16 (768 B per batch, ~105 KiB for a 2200-quad frame), and the
  overflow path logs `gu_list_full` at ERROR so the budget cannot regress silently.
  The bisect that found it: `v4351` and `v4324` both crashed the pause sequence;
  `v4307` (ring fix alone) crashed at run start — narrowing to that commit.
- **Music on game over**: the switch is correct; the heap is carved at 11.5 MiB
  (`main.c:34`) while `music1..5` total 13.08 MiB resident, so the game-over and boss
  tracks cannot load, the OOM arm returns -1 without logging, and the menu fallback
  re-enters the track already decoding without `ov_pcm_seek`. Needs a decision: the
  reference uses the CURRENT track at half pitch, and `music4` is the shop theme.
- **Boss and pack backgrounds**: fixed structurally. Both palettes existed in
  `bg_tune.c` and were unit-tested, but since #2688 the only reader of
  `bg_tune_get_effective()` was the menu branch, so a boss blind fell to a flat
  `COLOR_FELT_BOSS` clear and the pack screen was the shop felt under its 0x88
  scrim. `bg_kind_for()` now decides the background's KIND in one pure place and
  `draw_stage_background()` obeys it: boss and booster substages take the tuned
  animated field, ordinary play keeps the baked felt, and the transient panels keep
  their flat colour. Test: `test_bg_kind_selection` in `test_bg_tune.c`, red against
  the old selection (assertion at the boss case) and green after.
  Superseded the same day, on the owner's report that the restored animated field
  "is corrupted, suffering the previous issues found with the menu splash and in
  game": the boss blind and the pack opening now draw the SAME baked felt as
  ordinary play, in their own colour scheme. `gen_felt_texture.py` takes
  `--c1/--c2/--c3`; `felt_boss.t8` uses the navy of `BOSS_TUNE`, and `felt_pack.t8`
  is the green felt hue-rotated to red keeping saturation and value
  (#4E7E64 -> #7E4E4E, #43C090 -> #C04343, #509F7A -> #9F5050) — the same texture in
  a different scheme rather than invented reds. `TEX_FELT_BOSS`/`TEX_FELT_PACK` fall
  back to the paint tile when a deploy lacks them, and both suites now assert the
  felt path for boss and pack instead of the animated field. No screen uses the
  animated field any more except the menu, which owns its splash arm.
  `scripts/deploy-assets.sh` also gained the four required lines — the first cut of
  this change left the script out, so a deploy would have shipped the EBOOT without
  the tiles and silently fallen back to green.

## A spectral taken from a pack is used there (fixed 2026-12-11)

Reported from hardware: "I opened a pack and when I tried to use the spectral card,
it didn't look like it applied and instead was stored in my consumables". Three
defects in one path:

- `game_items.c`'s `ITEM_TYPE_SPECTRAL` case copied the card into a consumables slot
  and spent the pick, while the tarot case directly above it applied in place;
- `events_actions_spectral.c` forced `highlighted_item = 0` at INIT, so a spectral in
  any slot but the first applied the WRONG card — and a pack pick has no consumables
  index at all;
- it resolved its source only from `INPUT_FOCUSED_ZONE_CONSUMABLES`, so a pack pick
  could not have applied even if routed there.

The handler now keeps the caller's index, resolves the source by zone (consumables
or `shop.booster_items`) and consumes from the array it came from, with the pack's
pick limit honoured in the pack branch. The pack pick queues
`AUTOMATED_EVENT_USE_SPECTRAL` and banks nothing; the pack item is spent by the
handler when the effect completes, so a blocked use cannot eat the card.
`test_events_actions` pins it: the event is queued, nothing is banked, and the pack
item is still available until the handler consumes it. Red against the banking code.

## Opening a pack no longer hides the rest of the shelf (fixed 2026-12-11)

Same report: "After returning to the shop, the spectral pack shows as sold but the
unpurchased pack is gone." `automated_event_open_booster()` marked the opened
booster unavailable and decremented `shop.booster_count` **without compacting the
array**, while the shop draws boosters up to `booster_count` — so every booster
AFTER the opened one stopped being drawn. With two packs that is exactly the
symptom: the opened one renders as sold, the other vanishes.

The shelf now compacts: the tail shifts down, `total_boosters` and `booster_count`
both drop by one, the vacated tail is cleared, and the highlight is clamped. The
count stays truthful for the draw, the hit test and the save.
`test_events_actions_blind_booster` opens the first of two packs and asserts the
survivor is the second one, still available — red against the bare decrement.

## A targeted spectral refuses without a target (fixed 2026-12-11)

Reported after the pack fix landed: "I opened a spectral pack, when I clicked use on
the spectral card, they spun but nothing appeared to happen." Exactly that — a
TARGETED spectral (Trance, Talisman, Aura, Medium, Deja Vu, Cryptid) ran its flip,
applied to an empty selection and was consumed. The type table has carried each
card's target range all along (`Sigil 0,0`, `Trance 1,1`); the tarot path has checked
its own since #981, and this is the same check:
`game_util_can_spectral_be_used()`. Both use sites (pack pick and consumable slot)
refuse now, so the card stays where it is until a card is selected. An untargeted
spectral is unaffected. `test_events_actions` pins all three cases; red without the
guard.

## The blind card takes the sidebar's palette (2026-12-11)

Prototyped in `tools/prototype/blind-panel-d1.html` (which computes its swatches with
the game's own arithmetic), then implemented:

- **Surfaces are the D1 greys** — panel `#272F32` (band), block and score outer
  `#313A3D` (rail), strip and score inner `#1F2527` (tile), banner rim `#4A565A`
  (field). The card is the same object in all three cases.
- **The blind's colour is the panel's 2 px border, and nothing else.** The previous
  fills mixed 55% of the blind toward slate, so all three read as mud
  (`#2B607D` / `#53492A` / `#3C364B`).
- **Skip Blind is the action red** `#FE5F55`, not the inactive grey pair — the one
  control you can press was drawn as the least pressable thing on the card.
- **The boss extras are centred** with the rest of the card.
- **An even 8 px rhythm**: state 9-23, banner 31-46, icon 54-88, score 96-142,
  strip 150-184. The score box grew 39 -> 46 px because its three rows collided
  (the number's row ended at 128 and the reward began at 129); the icon gave up 2 px
  to pay for it.

**A colour-convention bug, found twice over.** This is worth recording in full
because the first diagnosis was wrong and the test agreed with it.

The palette change put two conventions in one function. `blind_main_colour()`
returns `0xRRGGBB`, like the reference's Lua. Every `COLOR_*` constant is already
packed `AABBGGRR`, because `RGBA_TO_PSP` packs it. `blind_tint()` treated both as
`0xRRGGBB` — harmless while every fill was derived from the blind colour, and wrong
the moment the fills became `COLOR_*` constants.

The first "fix" read the low byte as red, which made the greys render correctly (a
packed grey is its own swap) and **the blind's border render swapped** — the blue
blind drew an orange outline. The host test passed anyway, because it compared the
recorded packed value's low 24 bits to the unpacked constant: packing and unpacking
the same way makes a swapped colour compare equal. That is a tautology, not a check.

The PPSSPP capture of the merged build settled it. The card's greys were right and
its border was `#B47815` where the small blind's `#1578B4` belonged — the two
conventions, visible in one frame.

The correction: `blind_tint()` takes **packed** colours, which is what every surface
passes; `blind_rgb()` converts the one `0xRRGGBB` value (the blind's colour) once.
The test now compares **what the eye sees on both sides** — `rendered_rgb()` unpacks
the recorded colour before comparing — so a channel swap fails it. Red with the old
`0xRRGGBB` reading (greys swap first), green after.

`test_blinds_draw` pins the design: the four greys are used, and **each blind's
colour appears exactly once** — as its border.

## A spectral used from the shop shelf is applied there (fixed 2026-12-11)

The last of the silent-loss paths found while tracing #2817, deliberately left
unbundled at the time. "Use" on a spectral in the shop charged the coins, marked
the tile sold and dispatched `USE_SPECTRAL` from `INPUT_FOCUSED_ZONE_SHOP_SINGLES`.
The handler resolved only the consumables row and the open pack, so it found no
card, bailed at INIT — and the shop had already taken the money and the card. The
tarot branch beside it has always checked `game_util_can_tarot_be_used()`; the
spectral branch now checks `game_util_can_spectral_be_used()` **before** charging,
and no longer marks the tile sold at dispatch (the handler spends it when the
effect completes, so a blocked use cannot eat it).

Resolving the shelf card exposed a second, larger defect. INIT jumped straight to
`END` for every non-consumables source — a leftover from the old banking design —
so the apply and remove stages never ran for a pack pick either. A spectral taken
from a pack flipped, applied nothing, and was never spent; the "used there" fix
looked correct in the queue and did nothing on screen. The jump is gone, and the
apply stage's dissolve and particles now follow the card actually used instead of
reading `consumables[highlighted_item]` regardless of source. A zone-resolving
`spectral_source_card()` is shared by INIT, APPLY and REMOVE.

Tests: `test_spectral_from_shop_shelf_is_used_there` (the effect runs and the tile
leaves the shelf), `test_spectral_from_pack_applies_and_spends_the_pick` (Ankh on
two jokers goes 2 -> 1 and the pick is spent), and
`test_shop_use_spectral_needs_a_target` (no target: refused, nothing charged, tile
still on the shelf). Red against the jump-to-END code and against the unguarded
shop branch.

## The boss card draws the boss's own icon (fixed 2026-12-11)

The boss card showed the wrong boss. The reference keeps the `BlindChips` cell on
the blind itself — `G.P_BLINDS[k].pos` (`game.lua:269-299`): The Wall is row 9,
The Flint row 24, The Ox row 2, The Hook row 7, The Mouth row 18. The port indexed
atlas rows in its own `BOSS_TYPE_*` order (`row = type + 2`), so every boss drew a
different boss's icon, and the five showdown bosses had no row at all.

Two smaller defects in the same path: the atlas's rows are 16.48 px apart after the
346/714 resample, so stepping by the rounded 16 px frame size drifts by a row over
the sheet — the scaled row pitch is now exposed as `g_blind_chip_row_step` and a row
index is multiplied by it. And while the boss was the blind being chosen, the card
hid the chip and drew a procedural skull (`draw_boss_skull`) instead of the asset;
the reference never substitutes anything, so the stand-in is gone and the chip is
always the boss's own cell.

`test_blinds_draw` drives six bosses (rows 9/2/7/13/28/25) and the current-boss case,
asserting the chip's `v` and that it stays visible. Red against `type + 2`.

## Verification

**Hardware, 2026-12-11, `v4353_c34ee43e`:** survived the full checklist — boot, menu,
start run, blind select, play a hand, pause -> options -> right/right, shop. Every
one of those steps had killed a build earlier the same day, and `start_run_done` had
only ever appeared in a single session before the display-list budget was fixed.
The crash chain is closed on hardware; the visual fixes below are still only
verified in the emulator.

| fix | red before | green after |
|---|---|---|
| spectral targets | seal assertion failed, exit 134 | applies, consumes selection |
| pack geometry | halves did not tile | 45.9x85.1 at centre 292 |
| row container | row at 280.0 / 284.0, restore x stale | 292.0 for 2/3/5, restore matches |
| hbox gaps | same assertion | same assertion |
| boss/pack field | selector and draw both red | both green; `test_draw_stage_bg` new |

Edit gate green at each step (three separate branches, 3-43 suites). Not verified on
hardware, and the goldens predate the redesign, so none of this has a pixel verdict.

## Notes

The batch was fixed as four separate branches rather than one, because each defect
had its own reproduction and could be verified alone. The 8 px row gap and the 198
row top are the two places where the fix had to choose: the gap follows the spec and
the tree path, and 198 is kept because 112 would paint the cards over the hand.

A regression from #2815 itself (a display-list crash on ingame, caused by the
per-batch allocator abandoning a chunk per rotated quad) is recorded in
CHG-2813-sidebar-rail-d1.md, where that change lives.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
