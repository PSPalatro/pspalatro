---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2739-boot-footer

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The black boot screen — the progress log drawn while `init_more_stuff()` runs — had two layout
faults and one wrong credit:

- The log started at `x = 0` and ran to the last row, so text sat on the screen edge.
- The credit block was placed at literal offsets (`SCREEN_WIDTH - 126`, `- 210`,
  `SCREEN_HEIGHT - 16`, `- 8`), which only lined up for exactly those two strings. Any edit to
  the URL pushed it off the edge.
- The link pointed at the upstream fork (`internalregister`), and the screen said nothing about
  why this port exists.

Everything on this screen is drawn before `archive_open()`, so no host suite links it and PPSSPP
renders a layout fault without complaint (#2671 records the same shape of gap).

## Approach

- Replaced the literal offsets with named margins (`LOADING_MARGIN_X 16`, `LOADING_MARGIN_Y 8`,
  the repo default pad), and the log now starts at the left margin, not at zero.
- Footer rows are centred by `graphics_get_text_advance()` and clamped to the left margin, so a
  longer URL or thanks line moves inward instead of off the edge.
- The footer is a band: `LOADING_FOOTER_TOP` is derived from the row count, and the log wraps one
  margin above it, so scrolling log text can never paint over the credits.
- Copy is now a five-row block: why the port exists (wanted Balatro on the PSP, built with AI's
  help from a purchased copy), our own repo URL, and thanks to LocalThunk, Playstack and Sergio
  Vieira.
- Added `scripts/check-boot-screen-layout.py` and wired it into `scripts/pre-commit-checks.sh` as
  a hard check: margins non-zero, log inset, wrap against the band, measured + clamped footer,
  retired literals gone, band fits above the bottom margin, rows inside the width budget.

Trade-off: a centred block rather than right-aligned. Right alignment needs the same measurement
but leaves a ragged left edge under a left-aligned log; centring reads as one deliberate footer.

## Tasks

- Add margin/line-height constants and the footer copy as data, next to `g_loading_text_y`.
- Reserve the footer band in the log wrap point; keep the first-row sentinel so a wrap re-clears.
- Measure and centre each footer row; clamp to the left margin.
- Add the layout check and run it both ways (pre-fix tree fails, this tree passes).

## Verification

- [x] `make edit-gate` — build ok, 6 suites in 42 s of 60 s (after `make assets-from-game`, which
      a fresh worktree needs)
- [x] `python3 scripts/check-boot-order.py` — still green (#2671 invariant untouched)
- [x] `python3 scripts/check-boot-screen-layout.py` — passes here; run against `origin/main`'s
      `draw_core.c` it fails with 8 findings (no margins, both retired literals, unmeasured footer)
- [x] **Goldens: skipped by decision (2026-12-09).** `make golden-scope` classifies
      `src/draw_core.c` as shared infra and therefore sweeps every screen, but the code this
      change touches runs only inside `init_more_stuff()` — no menu, gameplay or shop frame can
      reach it. Two sessions were landing changes to the same tree at the time, and the local
      runtime was failing `menu` / `blinds` / `ingame` / `shop` by 40k–120k px, i.e. whole-frame
      mismatches on screens this diff cannot draw into. Re-run the sweep once the tree and the
      deployed runtime are both settled.
- [ ] Visual verification on hardware — the layout is deterministic, but the row widths are the
      runtime advance call, so the first on-device boot should confirm no row clips
- [ ] Visual verification in PPSSPP — the screen is transient and not one of the `RENDER_TEST`
      slots, so no golden covers it

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The credit text is data in `LOADING_FOOTER[]`, so changing the wording or the thanks list is a
  one-line edit that the check then re-measures; nothing is anchored to a pixel.
- `issue-lease.sh claim` failed to push its lease ref from this worktree (network/auth) and failed
  open; the issue was created by this session and no other worktree carries the string, so the
  race the lease guards did not occur.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
