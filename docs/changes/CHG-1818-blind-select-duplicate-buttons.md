---
type: code
status: done
area: ui
tags: [blinds, blind-select, duplicate-controls, layout]
---

# CHG-1818-blind-select-duplicate-buttons

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

The blind-selection screen drew **two SELECTs and two SKIPs for two actions**.
The player report (#1818) named the symptom; the frame confirms it.

Measured on the committed `blinds:1` golden
(`tests/integration/golden/blinds_frame_120.png`, 480x272):

| Control | Where | Node |
|---|---|---|
| `SELECT` / `UPCOMING` / `DONE` pill | top of each card panel | `1070 + blind_idx` |
| `Skip Blind` link | inside the Big Blind panel, below the `or` | `1080 + blind_idx` |
| `SELECT` button | bottom rail, y226-249, `COLOR_PLAY_GREEN` fill | `3100` |
| `SKIP` button | bottom rail, y226-249, `COLOR_SKIP_BUTTON` fill | `3110` |

The per-card pill and the in-card skip link are what the reference has. The
bottom rail was the port's own addition (#84-11, "compact action bar matching
ingame rail style") and it duplicates both.

The green and purple button fills were located by colour mask, not read off the
source: `COLOR_PLAY_GREEN`-ish pixels (R 35-70, G 120-160, B 70-110) occupy
y226-249 x221-302, and the skip fill y226-249 out to x435. The rail is a real
drawn control, not a leftover in the tree.

## Approach

Delete the rail — both nodes at build time and their per-frame update block —
and let the content column's trailing spacer absorb the reclaimed height.

The rail was `focusable = true`, and `ui_build_focus_list` admits any focusable
node (`src/ui/ui.c:998`), so it did enter the screen's focus list. That is safe
to remove because **this screen's input never reads the focus list**:
`game_input_update_blind()` (`src/input/input_game.c:380-459`) branches
entirely on `INPUT_FOCUSED_ZONE_BLIND` / `_BLIND_SKIP` / `_BLIND_REROLL` and
calls neither `ui_navigate()` nor `ui_get_focused()`. The zones, and the
per-frame `focused` flags set from them, are what drive CROSS. Removing the
rail removes a focus entry that nothing was reading.

The trailing spacer changes from `min_h = 8` to `expand_h = true` so the card
row centres in the column now that no rail occupies the bottom.

Scope is `src/screen/blinds.c` only. No Makefile, no `src/main.c`, no
`ui_builders.c`, no input code.

## Tasks

- [x] Confirm the duplicate on the committed golden, measured not eyeballed
- [x] Prove the rail is not load-bearing for input
- [x] Remove the rail nodes and their update block
- [x] Re-record and re-verify the `blinds:1` golden
- [x] Measure after: one SELECT, one SKIP

## Verification

- [x] Build passes
- [x] Host unit tests pass (`make test`)
- [x] Visual verification — measured, not eyeballed
- [x] Golden re-recorded and re-verified (`make golden-update`, the verifying
      recorder: records, re-captures against the anchor just written, reverts
      if the two disagree)
- [x] Change isolated from pre-existing golden drift, with a control capture

Measured on the re-recorded frame: `SELECT` count **2 -> 1** (the Big Blind
card pill), `SKIP` count **2 -> 1** (the in-card `Skip Blind` link). The
`COLOR_PLAY_GREEN` fill measured 1855 px before and **0** after; the
`COLOR_SKIP_BUTTON` fill 1657 px before and 13 after, and those 13 are the
in-card link's own accent (x169-202, y62-77), not a button.

### The control capture

Re-recording produced 7493 changed pixels against the committed golden, of
which **297 were in the sidebar** — a region this change does not touch. Rather
than wave that through, the change was reverted, the EBOOT rebuilt with the
rail restored on current main, and the frame re-captured. That control
attributes every pixel:

| Comparison | sidebar (x<122) | play area (x>=122) |
|---|---|---|
| committed golden vs control | **297** | 0 |
| control vs this change | **0** | **7196** |

So the 297 sidebar pixels are **pre-existing staleness**, not this change:
#1844 (`64cb6f54`, sidebar hand line) landed after the blinds golden was last
recorded and moved sidebar text without re-recording this screen. The
play-area diff is 100% this change, bounding box y222-253 x130-385 — the rail
band and the two buttons in it.

The committed golden was therefore already failing to describe current main
before this branch touched it. That is a separate defect (the same class as
#1844's ingame drift, #1844 itself) and is **not** fixed here beyond the
side effect that re-recording this screen absorbs it for `blinds` only.


## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **The build was broken on `main` while this branch was open; #1858 has since
  landed and it is fixed.** For the duration of this work `make EBOOT.PBP` and
  `make pre-merge-check` (Steps 1 and 1d) failed with
  `ERROR: Could not open the file. (ICON0.PNG)` — `Makefile:384-385` read the
  icons from the repo root while `fd1ccbd1` had moved them to `assets/`. This
  branch did not touch the Makefile (it was contended by two other active
  sessions) and overrode the two variables on the command line to build:
  `make EBOOT.PBP ... PSP_EBOOT_ICON=assets/ICON0.PNG PSP_EBOOT_PIC1=assets/PIC1.PNG`.
  The break hid because long-lived checkouts carry untracked root copies of
  both images. `07e21c63` (#1858) landed on main mid-session and
  `make EBOOT.PBP` now exits 0 on a clean tree with no override.

- **Re-recording a golden mixes your change with any drift already on main.**
  `blinds:1` had 297 stale sidebar pixels from #1844 (`64cb6f54`), which landed
  after the screen was last recorded. The re-record absorbed them, so this
  branch's diff against main is 7493 px of which only 7196 are its own. Budget
  for a control capture — revert, rebuild, re-capture — before claiming a
  pixel diff is yours. It costs one emulator run and it is the only thing that
  distinguishes "my change" from "main moved under a stale anchor".
- **The harness needs a complete runtime dir, and an incomplete one fails
  silently-ish.** A runtime missing six asset PNGs (`btn_options_36x43.png`,
  `btn_run_info_36x43.png`, `slot_empty_34x46*.png`,
  `localthunk-logo-512.png`, `_full_render.png`) boots the emulator and then
  exits with `emulator exited before frame dump was produced` — a message that
  names neither the cause nor the missing files.
- **The build is broken on `main`, independently of this issue.** `make
  EBOOT.PBP` fails with `ERROR: Could not open the file. (ICON0.PNG)`:
  `Makefile:384-385` still points `PSP_EBOOT_ICON` / `PSP_EBOOT_PIC1` at the
  repo root, but `fd1ccbd1` moved both images to `assets/`. #1858 fixes this
  and its commit (`51b4659f`) is **not on `github/main`**. This work did not
  touch the Makefile (it is contended by two other active sessions) and
  overrode the two variables on the command line to build:
  `make EBOOT.PBP ... PSP_EBOOT_ICON=assets/ICON0.PNG PSP_EBOOT_PIC1=assets/PIC1.PNG`.
  The break stayed hidden because long-lived checkouts carry untracked root
  copies of both images.
- **The golden harness is a machine-global singleton.** `scripts/golden-update.sh`
  refuses to run when any `ppsspp --headless` is live (`BUSY_PATTERN`, line 52),
  because `ppsspp_headless_smoke.sh` kills every PPSSPP on the host. With three
  sessions active, a capture is a contended resource: this update was refused
  once with `BUSY: a capture is in flight` and re-run after the other capture
  cleared. Worth knowing before scheduling parallel golden work.
- Do not conclude "the rail was dead code, so input must have been broken too".
  The zones are the input contract on this screen; the rail only ever
  *displayed* what the zones already did.
- #1819 (blind panels reported as raised) is **not** addressed here and is a
  separate change: the `START` card alignment at `src/screen/blinds.c:178-181`
  is load-bearing — `CENTER` is what pushed the rail off-canvas in #1761 — so
  rebalancing the vertical position revisits that fix.

## See Also

- [[docs/changes/INDEX|Change Index]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
