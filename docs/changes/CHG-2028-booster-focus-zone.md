---
type: test
status: done
area: test
tags: [chg, tests, booster, focus, input]
created: |
---

# CHG-2028-booster-focus-zone

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

**Step 3 of #1782 (tracked here as #2028) — "focus descriptions on the focused booster card" — was
found ALREADY IMPLEMENTED AND WORKING. This change ships no game code and
claims no game fix.** It is regression cover for the half of the description
path that no host assertion reached.

The issue lists "no item descriptions" as a confirmed gap, on the reasoning that
focus gives scale juice only (#915) and nothing shows card text. That reasoning
does not survive contact with the device. Two independent measurements:

1. **A slot-9 capture on the PSP target shows the description.** The frame
   carries a dark hint panel at y=80..117 with two lines of bright text in it,
   reading **"7 of Dubs"** with a chips line beneath — the card name and its
   chip value, which is what `game_draw_card_hint()` draws.
2. **A temporary probe compiled into `game_draw_booster_selected_item()`
   reported `zone=15 hl=1 total=3 type=1`** on the same capture. Zone 15 is
   `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS`, the index is valid, and the item type is
   `ITEM_TYPE_CARD` — so both gates of the overlay pass and the hint genuinely
   dispatches through `g_booster_hint_dispatch` and draws.

I then wrote two candidate game fixes — syncing the nested
`booster_items[i].info.card.draw` in `booster.c`, and setting
`input_focused_zone` in the render-test warp — built each, and captured. **Both
produced a byte-identical frame** (`8479219a…`, 1671 px over the committed
golden either way). That is the decisive result: the description was already
there, so neither change was needed. Both were reverted. The probe was removed.

What is genuinely missing is **test coverage**, and it is coverage of the
mechanism rather than of the pixels. The description is gated on two
conditions:

    1. input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS
    2. 0 <= highlighted_item < booster_total_items

Every focus assertion in `test_booster_open.c` set (1) **by hand** — the suite
wrote the enum straight into `g_game_state` and then checked the panel reacted.
So the file could show a focused slot while never proving that the zone becomes
a focused *node* the hint can anchor to. The blind-pick class of defect is
invisible to it. That is the same shape of hole as #1805 — a real panel and an
unreadable report — and it is why a gap can sit in the issue, be true of the
code, and be false of the game.

## Approach

Drive the real rule instead of hand-setting it, and assert what it becomes.

`game_default_input_zone()` (`src/game_state.c`, #1420) is the single place a
stage-entry focus zone is decided. The test takes the zone from it rather than
writing the enum, then asserts the thing nothing asserted: that the zone turns
into **exactly one focused slot**, on-screen and non-zero-sized — the
preconditions `game_draw_card_hint()` needs to anchor its panel. One, not
one-or-more: two focused slots would draw two frames and two overlapping
descriptions. Middle index rather than 0, so a guard that only ever saw slot 0
cannot pass with an off-by-one on its neighbours.

**What is deliberately *not* claimed here.** The zone's *value* is already
covered: `test_shop_focus_zone.c` asserts
`"entering a pack sub-stage focuses the pack items"` for both `BOOSTER_HAND` and
`BOOSTER_NO_HAND`, and it does so through `game_go_to_stage()` — the real entry
point, which is a stronger probe than asking the rule directly. An earlier cut
of this change asserted the zone for both substages as well; that was a
duplicate and has been removed, with the rule kept here only as the input to the
new link. The genuinely uncovered link is the one between the zone and a
focused node: `test_shop_focus_zone.c` stops at the enum, and never runs the
panel's own update to ask which slot came out focused. Break that link — zone
right, no node focused — and both files still passed, and the player gets a
blind pick.

The stage/sub_stage globals are set before the call, deliberately. The rule
takes them as parameters but the shop branch re-reads the globals through
`game_util_get_default_focus_zone()`, and both `game_go_to_stage()` and
`game_switch_stage()` assign those globals first — so this is production order,
not convenience. **That delegation ignoring its arguments is a real latent trap
and is filed as #2024; it is not fixed here.** A first cut of this test called
the rule with the globals still zeroed and got `INPUT_FOCUSED_ZONE_MENU` back,
which is how the trap presents.

## Tasks

- [x] Establish whether step 3 is actually missing, on the device, not from the
      issue's code reading
- [x] Capture slot 9 and read the hint panel
- [x] Probe the focus zone/index/type at the overlay on the PSP target
- [x] Write and then revert two candidate game fixes (both byte-identical
      captures — proof the description already renders)
- [x] Take the zone from `game_default_input_zone()` rather than hand-setting it
- [x] Assert the zone becomes exactly one focused slot, on-screen, non-zero-sized
- [x] Negative control: inject the wrong zone, prove the suite aborts
- [x] Drop the zone-value assertions that duplicate `test_shop_focus_zone.c`
- [x] Change record and INDEX row

## Verification

Run from `tests/unit`:

- `make test_booster_open && ./test_booster_open` → **exit 0**. Output:

      focused slot 1: x=276.0 y=122.0 w=34.0 h=46.0 (anchors hint)
      PSP-166 host checks passed (buffoon 2 · standard 3 · standard-mega 5 · focus reaches a slot)

  Quoted from the run. Slot 1 is the middle one, at x=276 on a 480px screen, so
  the focus is on-card and not clamped to an edge.
- **Negative control.** Replacing the rule's answer with
  `INPUT_FOCUSED_ZONE_MENU` and rebuilding:

      Assertion failed: (focused == 1), function main, file test_booster_open.c
      NEGATIVE CONTROL EXIT=134 (SIGABRT)

  So the assertion detects exactly the blind-pick condition. Restored afterwards
  and re-verified at exit 0.
- `make test_booster_open` compiles with no new warnings; the LSP's
  `global.h not found` diagnostics are include-path artifacts of running clang
  without the build's `-I` flags, not compile errors — the compiler is clean.
- **Device, on the PSP target** (`make EBOOT.PBP RENDER_TEST=1
  FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=9`, captured under PPSSPP):
  `zone=15 hl=1 total=3 type=1`, and the hint panel reads "7 of Dubs" + chips.
  This is the evidence that step 3 already works, and it is why this record
  claims no game change.
- Two candidate game fixes built and captured: both frames byte-identical to
  the unmodified build. Reverted; not in this diff.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — checked, nothing to update:
  - [x] `docs/project/CONTEXT.md` — no key files or constraints changed
  - [x] `docs/project/REFERENCES.md` — no skills or docs added/removed
  - [x] `docs/project/WORKFLOWS.md` — no build/test/deploy commands changed
  - [x] `docs/ARCHITECTURE.md` — no layer structure changed
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Formatting left to the reviewer, deliberately.** This file is not
format-clean at HEAD: `clang-format` wants ~129 replacements in pre-existing
code, so formatting the whole file is a drive-by reformat of lines this change
never touched, and the pre-commit gate flags it. Only the added lines were
written in the file's existing style. Reformatting the rest is a separate change
and should be its own.

**#1782 stays open** (step 3 needs no work; see #2028). Steps 2 and 4 — the opening ceremony and the art/staging
pass — are untouched here by instruction, and #1805 remains closed as
not-reproducible (its "only the focused slot renders" report was a uint8
luminance overflow in the analysis tooling; with correct int32 luminance all
three card bodies carry ink at 57% / 89% / 72%).

Two findings from this investigation are filed separately and are **not** folded
in here:

- **#2024** — `game_default_input_zone()` ignores its `stage`/`sub_stage`
  parameters on the SHOP and BLINDS branches, working only because callers
  assign the globals first. A real latent trap.
- **#2025** — 4 of the 9 PRESUMED STALE goldens have no waiver. Related but
  separate: `booster:9` fails its own gate on current `main` by 1671 px
  (1.28%), because `ec1c36b1` (#1814) moved the panel and `b33567d8`
  re-recorded the `.raw` while `golden.json`'s `game_build` still names an
  anchor 152 commits older than the file it describes.

## See Also

- [[docs/changes/CHG-1782-booster-render-slot|Step 1 of #1782: render slot 9 + first booster golden]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
