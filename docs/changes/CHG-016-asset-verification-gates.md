---
type: change
status: archived
area: project
tags: [chg, asset,verification,gates]
created: |
---

# CHG-016-asset-verification-gates

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

GH #1325 (audit finding A4). The asset pipeline had four checks that could not
fail, or could not be trusted:

1. `build_textures.py:orphan_check()` globbed the module constant `GEN_DIR`
   (`src/generated/`, which does not exist in a build tree) instead of the
   directory it was called with. A `tex_*.c` sitting in `build/generated/` with
   no `assets/manifest.json` entry was never reported.
2. Bare `python3 tools/build_textures.py --verify` / `--selfcheck` crashed with a
   traceback on a fresh checkout: the default dir was `src/generated/`, which is
   not what the Makefile generates into (`build/generated/`).
3. `check-textures` was reachable only by hand. `docs/ASSETS.md` claimed drift
   "FAILS the build"; nothing depended on the target.
4. `scripts/check-assets.sh` could never report a pass: under `set -u` on macOS
   bash 3.2, expanding the empty `violations` array aborted the script. It also
   disagreed with itself about the size limit (header 256, test 512, message
   1024) and failed on 21 legitimate 512x512 RGBA sources under
   `assets/originals/` because of a `_16bit` filename convention that does not
   exist anywhere in the repo.

The effect was a verification layer that reported failures it did not have and
would not have reported the failures it was meant to catch. CHG-006 recorded the
21 false positives as "pre-existing, out of scope"; this closes it.

Found while verifying this change: `make test` was **red on main**. PR #1269's
merge added `$(POOL_TARGET)` to `TEST_TARGETS` while its definition sat at line
463 — below the `all:` rule at 294. Make expands a rule's prerequisite list when
it parses it, so `all` expanded `$(POOL_TARGET)` to empty and never built
`test_ui_pool`, while the `run:` recipe (expanded at run time) still listed it
and failed with `./test_ui_pool: No such file or directory`.

## Approach

- `orphan_check(entries, gendir)` takes the directory to check; callers pass the
  dir they actually generate/verify. It no-ops when the dir does not exist.
- `resolve_gendir()`: `--gendir` wins, else the first existing of
  `build/generated/` then legacy `src/generated/`. When the result holds no
  carrays, `--verify`/`--selfcheck` report exit **2** with a message instead of
  raising. Exit 2 is deliberately non-zero — "not checked" must not read as
  "passed" (same rule as CHG-015's closure gate).
- `scripts/check-assets.sh`: one documented limit (`MAX_TEX=512`, the PSP GE
  hardware max for `GU_PSM_8888/4444`; 1024 is a PPSSPP-only extension) used by
  both the test and the message; the `_16bit` advisory removed, because 16-vs-32
  bit is a C call-site decision (`graphics_load_texture_from_image_16bit()`), not
  a filename property of the PNG; the empty-array expansion guarded so a clean
  run passes; the `--json` wrapper fixed from malformed to valid.
- `make verify-assets` = `check-textures` + `check-assets.sh`, both hard-fail.
  Gated as **step 0d of `scripts/pre-merge-check.sh`, before the clean build**:
  drift is only meaningful against a generated dir the current run did not just
  produce, so a prerequisite of the default goal would compare the generator
  against itself. Deliberately not a `.PHONY` prereq of `all` — that would add
  ~4s to every no-op `make`, the cost the `tex_manifest.o` note records removing.
- `generate-assets` now runs `check-assets.sh` unpiped and unlaundered, so a
  constraint violation fails the target instead of printing "skipping".
- `tests/unit/Makefile`: `POOL_SRCS`/`POOL_TARGET` hoisted above
  `TEST_TARGETS`, with the parse-time hazard documented on the list; the `run:`
  recipe now verifies every listed suite was actually built and aborts with a
  pointer to the cause instead of a bare "No such file or directory".
- `docs/ASSETS.md`: `src/generated/` → `build/generated/` throughout (the old
  path is not what any target writes), the false "drift FAILS the build" claim
  replaced with a table of what each check catches and where it is gated, plus
  the exit-code contract.

## Tasks

- [x] Orphan guard checks the dir passed to it (GH #1325 AC1)
- [x] `--verify`/`--selfcheck` default to the real generation dir or fail cleanly (AC2)
- [x] Drift check gated where it can fail; docs corrected to match (AC3)
- [x] A failing `check-assets.sh` is reported as a failure (AC4)
- [x] One documented answer for the asset limits (512×512, 2MB audio)
- [x] `make test` green again (parse-time target dropout)
- [x] CHG record + INDEX row

## Verification

- Orphan probe: `touch build/generated/tex_orphan_probe.c` →
  `--verify --gendir build/generated` exits 1 naming the file; `make
  check-textures` fails through the generation rule. Same probe removed
  afterwards → exit 0.
- Missing dir: `--verify --gendir <local>/tmp/does-not-exist` exits 2 with the
  "generate it / --gendir DIR" message and no traceback; a bare `--verify` in a
  tree with no generated dir does the same. `--selfcheck` verified both ways.
- `make verify-assets` and `make check-textures` pass on this tree.
- `scripts/check-assets.sh`: 21 violations → **0** on `assets/`; against a probe
  dir holding a 600×600 PNG, a 3MB wav and a `.psd` it reports 3 violations and
  exits 1; `--json` output parses (`python3 -m json.tool`) for both the clean and
  the failing case. `shellcheck -S warning` clean.
- `make test`: **91 suites pass, exit 0** (was `FAILED: 1 suite(s)` — 76 PASS
  plus the unbuilt `test_ui_pool`). `make -p -n | grep '^all:'` now lists
  `test_ui_pool`. The new harness guard was proven by simulating the original
  dropout (a phantom target defined below `TEST_TARGETS`): it aborts with the
  diagnostic instead of running a missing binary.
- `bash scripts/check-context.sh` passes after the doc edits; `python3 -m
  py_compile tools/build_textures.py` clean; `tools/sprite_loop.py` (the only
  other consumer of the changed functions) passes its dir explicitly, so the
  signature change is compatible.

## Context sync

- [x] No — change is internal, no context update needed
- [x] `docs/ASSETS.md` updated (paths, gate table, exit codes); ran
      `bash scripts/check-context.sh` — passed

## Notes

- Found and **not** fixed here, recorded rather than silently left:
  `scripts/pre-merge-check.sh` step 0 diffs `origin/main...HEAD` for its CHG
  check, but `origin` in this repo is the stale local bare mirror — the live
  remote is `github`. Left alone because changing it can fail the gate for other
  sessions if `github/main` is not fetched; it belongs with the topology work.
- `tools/sprite_loop.py` still drives its legacy `src/generated/` pipeline; the
  Makefile's real path is `build/generated/`. Untouched — separate pipeline.
- Exit codes are now part of the tool's contract, so a future `--verify` caller
  must treat 2 as "not verified", not as success.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
