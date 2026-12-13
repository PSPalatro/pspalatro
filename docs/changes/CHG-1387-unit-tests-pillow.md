---
type: change
status: archived
area: build
tags: [chg, unit,tests,pillow]
created: |
---

# CHG-1387-unit-tests-pillow

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

With #1381's duplicate-globals link error cleared, `Unit Tests (Host)` reached a *build* rule it
had never executed on a fresh runner, and died on a missing host package rather than on code:

    mkdir -p ../../build/generated
    cd ../.. && python3 tools/build_textures.py --outdir build/generated
    Error: PIL (Pillow) is required. Install with: pip install Pillow
    make: *** [Makefile:505: ../../build/generated/tex_sidebar_bg.c] Error 1
    ##[error]Process completed with exit code 2.

The dependency is real, not incidental: the host build consumes the generated texture arrays,
`tests/unit/Makefile` regenerates them from `assets/manifest.json`, and `build/generated/` is
not committed (`git ls-files build/generated` → 0 files), so every fresh runner has to run the
converter — and `tools/build_textures.py`'s only non-stdlib import is PIL. The job installed
`libzip-dev` alone (ci.yml:258). The `psp-build` job already installs `python3-pil` (ci.yml:74),
which is exactly why the same converter passes there.

Same shape as #1374 (librsvg2-bin) and #1373 (`malloc/malloc.h`): a step that had never run
before fails on a host prerequisite, and a developer machine cannot see it because it has both
the package and the generated tree.

## Approach

Add `python3-pil` to the `unit-tests` job's install line, with a comment naming the reason, so
the next reader does not have to re-derive why a unit-test job needs an image library.

Deliberately **not** changing the build: `Makefile:736` (`test: $(TEX_GEN_DIR)/tex_manifest.c`)
makes the texture generation a real prerequisite of the host test target, and weakening that to
make the job pass would leave the test build unable to see the textures it compiles against.
The job was the thing out of step, not the build.

## Tasks

- [x] Add `python3-pil` to the `unit-tests` job
- [x] Confirm the converter's only third-party import is PIL (`grep '^import\|^from' tools/build_textures.py`)
- [x] Confirm the generated tree is not committed (`git ls-files build/generated` → 0)
- [x] Validate the workflow still parses

## Verification

- [x] The rule is genuinely part of the CI build step: `make -C tests/unit` on this host runs
      `cd ../.. && python3 tools/build_textures.py --outdir build/generated` and completes
      (exit 0), materialising 33 `tex_*.c` in `build/generated/` — it succeeds here only because
      PIL 12.3.0 is importable, which is exactly what the runner lacked.
- [x] The dependency is structural, not incidental: `tests/unit/Makefile:495` makes
      `tex_sidebar_bg.c` an order-only prerequisite of the sidebar-baked target, and `:503-505`
      regenerate it from `assets/manifest.json` through `tools/build_textures.py`.
- [x] Failure side is CI-only — this host cannot un-install Pillow: run 34701330012 reports
      `Error: PIL (Pillow) is required. Install with: pip install Pillow` at the same command.
- [x] Workflow parses after the edit (`yaml.safe_load` → ok; the run also schedules).
- [ ] Clean-runner sufficiency: only a runner without Pillow can confirm the install line fixes
      it. With #1386 beneath it, the job getting past generation into the run phase is that
      evidence.
- [ ] PSP build / visual verification — n/a, workflow-only change.

## Context sync

- [x] No — CI configuration only, no context update needed

## Notes

- When a job reaches a build rule for the first time, its `apt-get` line is part of the fix's
  blast radius. The cheap check is comparing against the sibling job that already runs the same
  rule: `psp-build` had Pillow and `librsvg2-bin`, `unit-tests` had neither.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
