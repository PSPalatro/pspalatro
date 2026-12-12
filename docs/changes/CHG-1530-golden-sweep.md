---
type: change
status: archived
area: project
tags: [chg, golden,sweep]
created: |
---

# CHG-1530-golden-sweep

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

`make golden-test` loops `GOLDEN_SCREENS` under `set -e`, so the **first** mismatch aborts the batch and the
remaining screens are never compared. A run that reports one failure cannot say whether one frame moved or
eight, and a capture hiccup on screen 2 hides screens 3-8 — in this session that cost a hand-rolled sweep,
written into a scratch script and run screen by screen, to get a verdict per screen.

Three facts make the hand-rolled version the wrong thing to keep hand-rolled:

- **The harness takes the machine.** `tests/integration/ppsspp_headless_smoke.sh` calls
  `scripts/close-ppsspp.sh`, which terminates every PPSSPP on the box, and `make deploy` calls it too — so
  provisioning is unsafe mid-capture as well. Two sessions sweeping at once destroy each other's run and
  both report `HARNESS FAIL: emulator exited before frame dump was produced`, which reads like a broken
  screen. A hand-rolled sweep has no guard; it takes the harness regardless.
- **The version that existed lived outside the repo.** A busy-guarded sweep on this machine was a
  `~/.hermes/scripts` file, so no reader of the repo or of #1511 can reach it — and it exited 0 when busy,
  i.e. a sweep that did not run read as a sweep that passed.
- **Nothing in CI can compare these frames, measured.** The draw path loads its textures out of the licensed
  archive (`graphics_load_texture_from_archive_16bit`, `src/draw_core.c`; `archive_open_stream`,
  `src/audio.c`), and init runs `archive_open` then `game_init_draw()` with `return false` on either failure
  (`src/main.c:302`). A/B on a worktree at `refs/remotes/github/main`, one screen, fresh home: a synthetic
  zip (152 B, valid `PK` header, flat assets deployed) → rc 2, no compare record; the real 54,536,299 B
  archive in the same runtime → `GOLDEN PASS [menu]`, 20 px of the 652-px budget. The local sweep *is* the
  check, so it must fail closed.

## Approach

`scripts/golden-sweep.sh` plus a `golden-sweep` Makefile target, with the Makefile's `GOLDEN_SCREENS` as the
single source of the screen list (the script parses it rather than keeping a second copy):

- one `make golden-test` invocation per screen, `build/golden-home` cleared before each (state accumulates
  across boots within a batch, and the last screen is where that shows up as a bogus failure);
- each verdict read from that screen's `compare_<screen>.json` (`px over tolerance`), then
  `screens failing: N of M`;
- a **busy guard that refuses** (requires `--check-only` in one flag-safe mode): exit 2, never 0, because a
  sweep that did not run must not read as a sweep that passed;
- exit 0 all matched · 1 a mismatch or capture failure · 2 could not run (busy, unreadable screen list, or a
  runtime without the archive — named as a prerequisite, not reported as N screen failures);
- capture failures are distinguished from mismatches: a screen with no compare record is reported
  `CANNOT RUN`, never as a moved frame.

Deliberately not done: making CI run it. That is impossible by construction, and the evidence is above.

## Tasks

- [x] `scripts/golden-sweep.sh` — guard, per-screen invocation, per-screen verdict, exit contract
- [x] `golden-sweep` make target (passes the Makefile's own `GOLDEN_RUNTIME` default through, so the default
      stays defined once) + `.PHONY`
- [x] `tests/integration/golden/README.md` — the sweep under "Running it locally"

## Verification

- [x] **Guard, idle**: `bash scripts/golden-sweep.sh --check-only` → `CLEAR: no capture in flight — the
      sweep would run.`, rc 0
- [x] **Guard, teeth** — proven against a live process, not asserted: `exec -a 'ppsspp --headless' sleep 25`
      in the background, then `--check-only` → `BUSY: a capture is in flight — this sweep did NOT run.`
      naming that pid, **rc 2**; and the sweep without `--check-only` → the same refusal, **rc 2**, having
      captured nothing
- [x] **Fail closed on the prerequisite**: `GOLDEN_RUNTIME=<empty dir> … --screens menu:0` → rc 2 with
      `no licensed archive in that runtime — … fails at archive_open, src/main.c:302`, not a screen failure
- [x] **A real screen through the script**: `make deploy-ppsspp` + a donated licensed archive in this
      worktree's runtime, then `GOLDEN_RUNTIME=<that dir> … --screens menu:0` →
      `PASS  menu   (17 px over tolerance)`, `screens failing: 0 of 1`, rc 0 at `c7f88a98`
- [x] `bash -n scripts/golden-sweep.sh` clean; `shellcheck -S style` clean; no bash-4-only constructs
      (`mapfile`/`readarray`), since this box is bash 3.2
- [x] `make clean && make` and `make test` pass in the gate run — no C touched, so the build is unchanged
      by construction; the gate is run to prove the target list, `.PHONY` and the record rules still agree
- [x] `PSP_LATRO_SKIP_CPPCHECK=1` — stated for the record: this change touches no C or H file, so cppcheck
      has nothing of its own to add
- [x] `bash scripts/check-chg-record.sh` passes (the gate runs it as step 0)

## Context sync

- [x] Yes — `tests/integration/golden/README.md` is the golden gate's contract, and the sweep is part of
      running it locally, so the section went there rather than into a second document
- [ ] `docs/project/WORKFLOWS.md` — not changed: it carries no golden section (the README is the record of
      truth for this gate), so adding a pointer would have split the spec
- [x] Ran `bash scripts/check-context.sh` — passes in the gate run

## Notes

- The guard pattern is bracketed (`[p]psspp --headless`) so the `pgrep` command line cannot match itself.
  An unbracketed form reports BUSY against the script's own process, which is the fail-closed direction but
  makes the sweep unrunnable — the version this replaces had that shape available to it.
- The id is 1530 rather than 1511 because the change-record gate refuses a second record for an id already
  on the mainline (#1511's record is the sibling's `CHG-1511-golden-fixtures.md`). #1511 stays the tracker for
  the CI gap this cannot close, and this branch's issue is the mitigation.
- `~/.hermes/scripts/verify_main_goldens.sh` is superseded by this script; it was left in place (it is not
  in the repo and not owned by this change) rather than deleted, so nothing another session may be running
  disappears underneath it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
