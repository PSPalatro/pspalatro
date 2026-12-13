---
type: change
status: archived
area: project
tags: [chg, credits,golden]
created: |
---

# CHG-1489-credits-golden

| Field | Value |
|-------|-------|
| Created | 2026-09-14 |
| Last updated | 2026-09-14 |
| Owner | build agent |

## Context

**First step of #1332.** `GOLDEN_SCREENS` covered six screens; `credits` had no visual gate at all. It
is an engine-positioned subpage — `ui_layout` computes its geometry and nothing re-positions it — so
it is exactly the kind of screen whose numbers can drift from its textures with nothing to say so.

## Approach

`RENDER_TEST_SCREEN` gains a case for `GAME_SUBSTAGE_MENU_CREDITS` (10), the same shape as `title:4`: a
menu substage with no stage number that lands on it, so the substage is set directly. Unlike
`run_setup:5` it needs no transition helper — `game_draw_credits()` builds its own root lazily and its
focus comes from `ui_build_focus_list` — and that difference was checked against the source rather than
assumed, because the `run_setup` case warns that a substage set alone can dump a frame the player never
sees when a screen reads state a transition would have reset.

`credits:10` joins `GOLDEN_SCREENS`, and the baseline is captured.

**What the captured frame contains**, read from the preview rather than inferred from the file size:
the CREDITS panel — "PSP-latro / A PSP fan recreation of Balatro", the LocalThunk and team lines, the
licence text — with a **Back** button drawn carrying the focus border, presented as a modal over the
menu chrome (PLAY and COLLECTION visible behind it).

## Tasks

- [x] `RENDER_TEST_SCREEN == 10` sets `GAME_SUBSTAGE_MENU_CREDITS`; `credits:10` in `GOLDEN_SCREENS`
- [x] Baseline captured, reproducible, and distinct from the other six
- [ ] Next in #1332: `sidebar.c` (98 position literals) and `ui_run_setup.c` (112), golden between each

## Verification

| what | result |
|---|---|
| `credits_frame_120.raw` | 522240 bytes (480x272 RGBA), sha256 10b6a8a059fc8d0f... |
| `golden.json` entry | `screens.credits` with that sha256, game_build v0.14.2-797-gfd1ca396 |
| `make golden-test GOLDEN_SCREENS=credits:10` | exit 0 — **byte-exact**: over=0, ratio 0.0, max channel diff 0 |
| `check_distinct.py` over all seven | OK — 7 screens, 7 distinct frames (credits 10b6a8a0 != menu bd35b485) |
| `make golden-test` (six existing screens) | exit 0 — blinds/shop/run_setup 0px, menu 16, title 197, ingame 84 |
| the seven-screen batch | the first six passed and the seventh failed on the *reused* home: `emulator exited before frame dump` plus a `ppsspp.ini` write error. **2/2 captures on a cleared home against 0/1 on the shared one**, so this is the harness's home across seven boots, not the case. |
| `make` (PSP unity build) | exit 0 |
| `make test` | exit 0, all suites passed |
| `git clang-format --diff` | clean (verified) |

## Context sync

- [x] No — internal plumbing plus a captured fixture.

## Notes

- **The harness's home is shared across a batch's screens.** Six green then one dead, with the same
  build capturing twice on a cleared home, is what that looks like. A new screen's first capture
  belongs on a clean home, and a red *last* screen after six green ones should be read as this before
  it is read as the new screen's fault.
- `check_distinct.py` takes screen *names* (`check_distinct.py blinds credits ...`), not a flag; it
  reports "no golden for .../--help_frame_120.raw" if asked for one, which is a usage error rather
  than a gate failure.
- **A hand-written record has no INDEX row, and `chg-new.sh` refuses when the record file already
  exists**, so the row must be appended by hand (`| <issue> | <file> | <summary> | <owner> | <date> |`).
  Second time this has bitten: the first was #1450, where the fix was folding one record into another.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
