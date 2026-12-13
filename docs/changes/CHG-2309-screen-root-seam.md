---
type: doc
status: done
area: project
tags: [change]
---

# CHG-2309-screen-root-seam

| Field | Value |
|-------|-------|
| Created | 2026-10-16 |
| Last updated | 2026-10-18 |
| Owner | build agent |

> Re-land (2026-10-18): the same issue's follow-up — content reconcile out of the
> draw path — is folded into this record below rather than filed as a second
> record, because the id *is* the issue number (one issue holds one record;
> `check-chg-record.sh` #2008). The first landing (#2416) was reverted (#2420)
> after it crashed on-device; this section records the crash and the guard.

## Context

Screen roots were file-scoped globals (`g_credits_root`, `g_menu_root`, …), each read by builders and reached by the router through its address. Ownership, lifetime, and lookup leaked across modules, and cleanup was verifiable only through full-router tests. (Backfilled 2026-10-18: this record was merged as an unfilled scaffold; the work it documents landed as PR #2366 and the follow-on root wave #2380/#2384.)

## Approach

Introduce the router-owned screen-root slot seam in `ui_screen.c` — `ui_screen_root(id)` / `ui_screen_set_root(id, root)`, hiding the backing array — and migrate screens one at a time, credits first as the proof slice. Unmigrated screens keep their globals; the header documents which have moved. The credits migration landed as PR #2366; the remaining sixteen roots then migrated in three batches under spec #2380 (PR #2384). Decision recorded as **ADR-0002** (`docs/adr/ADR-0002-screen-root-slot-seam.md`).

## Tasks

- Credits root to the slot seam (proof slice) — PR #2366
- The remaining 16 roots in three batches: scene, panel, layer — spec #2380, PR #2384

## Verification

- Router suite (`tests/unit/test_ui_screen_router.c`) observes build/fetch/destroy per screen through the seam
- Full host unit run green per batch; behavior and goldens unchanged
- `make check-docs` green

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Backfill: the record shipped empty (a scaffold) because the change-record gate was satisfied by a sibling record on the branch. The decision and evidence live in ADR-0002 and spec #2380; this record now points at them.

## Follow-up — content reconcile out of the draw path (#2309, re-land)

The root seam gave every screen one *lifetime*, but four panels still rebuilt
their *content* from inside the function that drew them: `ui_update_collection()`,
`ui_update_profile()` and `ui_update_language()` (called from `game_draw_menu()`),
`hs_build_deck_rows()` (from `ui_high_scores_draw()`), and the run-setup card
preview inside `ui_update_run_setup_data()` (from `ui_run_setup_draw()`). This
landing adds a **content-reconcile step** to `ui_screen_route()` (step 4,
`reconcile_screen()`): after Enter builds the current screens, the router runs
each current screen's content check in the same update phase. The draw entry
points (`game_draw_menu`, `ui_high_scores_draw`, `ui_run_setup_draw`) now only
read the tree. `ui_high_scores_reconcile()` is the one new public entry point.

### Why the first landing was reverted (#2420), and the guard

The first landing ran the content check in the **same** update in which the tree
was built. `ui_screen_route()` runs after input (`src/game_loop.c`), so on the
frame a transition is requested the screen is built (step 3) and reconciled
(step 4) in one pass. On start-a-run (menu → Play → X) the run-setup content
check then ran a phase earlier than it ever had, over a tree the builder had
*just* produced, and wrote through a near-NULL pointer (PSP addr ~0xb18, #2399).
On-device bisect: pre-#2309 survives, #2309 crashes, the revert (#2420)
survives.

The re-land **does not reconcile a screen in the frame it was built**:
`ui_screen_route()` records which screens step 3 built (`built_this_frame[]`) and
step 4 skips them; they are reconciled by the next `route()`, when the tree is
already a frame old. The builder makes a fresh tree's content current itself, so
nothing is one frame stale in a way the player sees.

Each moved check was also made safe to call with partly-initialised state:
`ui_update_run_setup_data()` guards the card-preview `ui_image()` NULL (the one
unguarded deref in the function — `ui_image()` already sets `color`, so the
redundant write is now conditional) and clamps `selected_stake` before the two
`g_stake_names[]` reads; `ui_update_collection()` guards its `ui_hbox()`
backdrop; the profile/language traversals guard a NULL child and their stack
bound.

### Verification

- `test_ui_screen_router.c` proves a screen built this frame is **not**
  reconciled on that frame and **is** reconciled on the next, for run-setup,
  profile, language and high-scores; the collection builder's own initial
  content call is not doubled; a content-less screen is never reconciled.
- `test_high_scores.c` and `test_run_setup_def.c` prove the draw entry points
  allocate and free nothing with a rebuild pending: the node pool's used count
  and generation are unchanged across the draw, and the reconcile is what
  rebuilds.
- `test_menu_draw.c` proves `game_draw_menu()` calls none of the
  `ui_update_collection/profile/language` content checks.
- `make -C tests/unit run` green; `make check-docs` green; `git clang-format
  --diff --commit github/main -- src/ tests/` clean.
- **Goldens are a local gate, not run here.** The affected screens
  (`collection`, `profile`, `language`, `high_scores`, `run_setup`) are in the
  golden set, and CI cannot compare frames (the draw path needs the licensed
  archive). The move is expected frame-identical, but a golden run on a machine
  with the archive + PPSSPP is still owed.

### On-device verification is REQUIRED before merge

The first landing passed every host test and still crashed on hardware. The
same-frame guard is the specific change that removes that crash, and **it must
be confirmed on-device before this merges**: launch the build, navigate
**menu → Play → X** (start a run), and confirm the run-setup screen appears and
the game does not fault. Do not merge on the host suite alone.

## See Also

- [[docs/adr/ADR-0002-screen-root-slot-seam|ADR-0002]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[HOME|Back to Home]]
