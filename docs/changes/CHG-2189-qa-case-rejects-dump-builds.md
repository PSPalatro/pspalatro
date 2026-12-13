---
type: doc
status: done
area: project
tags: [chg, tests]
---

# CHG-2189-qa-case-rejects-dump-builds

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

`qa_case.sh` decides whether to build the QA EBOOT by grepping the driver's
marker string in `$REPO_ROOT/EBOOT.PBP`. It accepted *any* binary carrying that
string — including a `RENDER_TEST=1 FRAMEBUFFER_DUMP=1` build, which
`golden-test`/`golden-sweep`/`golden-update` leave behind. That build auto-exits
at its dump frame, so it quits around frame 120 while the case is still driving.

Two sessions have now lost time to the symptom: a case that previously passed
fails, the guest exits mid-script, and per-frame diagnostics show `draw_us: 0` on
every frame. Nothing about that points at the harness — it reads exactly like a
draw-path regression in the game.

## Approach

Extend the detection to *reject* a dump-build rather than accept any driver-
carrying binary. The dump path string `PSPalatroBGTest` is the discriminator:
compiled into any `FRAMEBUFFER_DUMP` build, absent from a QA-input build.

Rejected as alternatives:

- **Record which build is in place in a stamp file.** Doable, but the stamp
  itself can go stale if a golden tool writes the EBOOT without updating it, and
  the string check needs no durable state to be wrong.
- **Give the two tools separate output paths.** Correct long-term, and a bigger
  change: the golden harness assumes `$REPO_ROOT/EBOOT.PBP` in several places.
  Worth filing separately.

Kept the existing driver-marker check — a driver-less binary still has to force
the build — and added a one-line explanation to stderr so the next person sees
"harness collision" instead of guessing.

## Tasks

- [x] Reproduce: leave a dump-build in the tree, run a case, observe the exit
- [x] Reject dump-builds in `qa_case.sh`'s build detection
- [x] Verify: run a case against a dump-build and confirm it rebuilds and passes

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification (if UI change) — n/a

Verified directly: with `EBOOT.PBP` holding a dump-build, `make qa-case` now
prints `qa_case: rebuilding a QA-input build — see #2189` and the case passes.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
