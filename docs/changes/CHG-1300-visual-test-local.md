---
type: change
status: archived
area: build
tags: [chg, visual,test,local]
created: |
---

# CHG-1300-visual-test-local

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`tests/visual/test_card_render` is a second compiled surface: a standalone PSP
binary, separate from the game, that compiles the card-render path as one unity
TU (`test_main.c` includes `src/graphics.c`, `src/card_render*.c`, …).

CI builds it. `.github/workflows/ci.yml`, in the `psp-build` job, runs
`make -C tests/visual/test_card_render`, and `merge-gate` requires `psp-build` —
so the surface *is* gated; a break goes red on the PR.

Nothing local built it:

- the root `Makefile` had no target for it (`CARD_VISUAL_TEST=1` is a different
  thing — a flag that turns the *game* build into card-visual mode);
- `make test` is `tests/unit` only;
- `scripts/pre-merge-check.sh`, the local pre-merge gate, never touched it.

Measured on `github/main` (`dbd075c3`), so the defect was real and not
hypothetical: a change to `graphics.c` or `card_render*.c` could not fail locally
before a push — `make`, `make test` and the pre-merge gate were all green while
the visual test's unity build could only fail after a push. Same class as #1288
(a module no host test can link) and #1298 (a gate whose own cheap checks had
been skipped): a check exists, but not where the developer is.

The second half was worse, because it was the *documented* path. Both header
comments — `tests/visual/test_card_render/Makefile` and `test_main.c` — said
`make -C tests/visual/test_card_render`, and on a clean tree that dies:

```
../../../src/graphics.c:11: fatal error: generated/tex_manifest.h: No such file or directory
```

The unity TU includes `generated/tex_manifest.h`, which only a root build writes
(it is a by-product of the texture generator, and `build/` is gitignored, so a
fresh worktree has none). The CI step only works because `psp-build` runs a full
`make EBOOT.PBP` first — an order dependency nothing stated. So the surface had
no local entry point *and* the local entry point it claimed to have was broken.

## Approach

Four parts, each closing a different half of the gap.

**1. A real local entry point — `make test-visual` (root `Makefile`).** It carries
the same generator prerequisite as `test:` and `verify:`
(`test-visual: $(TEX_GEN_DIR)/tex_manifest.c`), which is what makes it work on a
clean tree instead of inheriting the order dependency. Named `test-visual` so it
reads as a test surface, next to `make test`.

**2. The local gate runs it — `scripts/pre-merge-check.sh` step 1c.** After step
1's clean build, so the generated headers already exist. When `psp-config` is
absent the step prints a skip line and moves on — deliberately loud, not a silent
pass: a check that skips itself is how the previous count-only CHG gate reported
records that had landed on main months earlier (#1299).

**3. The documented commands corrected.** The two headers now point at
`make test-visual` from the repo root and say why a bare `make -C …` cannot work
on a clean tree. `docs/project/WORKFLOWS.md` gained the target in its Test
section.

**4. A drift guard for the class — `tests/unit/check_ci_local_parity.sh`.** Every
`make` invocation in `.github/workflows/ci.yml` is read, and each *distinguishing*
token — a `-C <dir>` target directory, or a `NAME=` build flag — must appear in a
file a developer can run: a `Makefile`, a shell script, or a python tool. Prose
does not count. Wired as `check-ci-parity` into `make -C tests/unit run`, so both
local `make test` and CI's `unit-tests` job enforce it — and the job re-reads
`ci.yml` against itself.

The guard's property is **presence, not semantics**: it cannot know that a
`-C <dir>` line actually builds the same thing CI does. What it can know is
whether a surface is absent from every local entry point — which is exactly
#1300, and what the next `make -C <newdir>` added to CI would be. The failure
message names the `ci.yml` line, the token, and what to do about it.

Rejected: making the guard a *baseline* of known-uncovered surfaces (that is a
list of accepted decay, and #1300's own tree is the argument against it — the
surface it never mentioned was the bug); and building the flag-variants locally
inside the guard (they are already mirrored — see Notes).

**Pre-fix evidence for the guard, not just a post-fix pass.** The first cut
searched every tracked file outside `.github/` and `docs/`, and it *passed on the
pre-fix tree*: `tests/visual/test_card_render/test_main.c` names its own directory
in a header comment, so the token was "found" in prose. Restricting the search to
runnable files is what makes the guard detect the bug it was written for — the
negative test is the stash of the root `Makefile` edit (tree as on `main`),
expecting rc=1.

## Tasks

- [x] Root `Makefile`: `test-visual` target + `.PHONY`.
- [x] `scripts/pre-merge-check.sh`: step 1c, with a loud skip when `psp-config` is absent.
- [x] `tests/visual/test_card_render/Makefile`, `test_main.c`: corrected build commands.
- [x] `docs/project/WORKFLOWS.md`: `make test-visual` in the Test section.
- [x] `tests/unit/check_ci_local_parity.sh` + `check-ci-parity` in `tests/unit/Makefile`.
- [x] Negative tests: pre-fix tree, empty workflow, missing token.

## Verification

- [x] `make test-visual` from a clean tree (no `build/` at all): generates the
      manifest and links `EBOOT.PBP` (9,317,424 B) and `test_card_render.elf`
      (10,406,480 B) in 22.2 s. The bare `make -C tests/visual/test_card_render`
      fails on the same tree with the missing-include error above.
- [x] Guard negative test, pre-fix tree (`git stash push -- Makefile`): rc=1 with
      `MISS … tests/visual/test_card_render` — the #1300 condition is detected.
- [x] Guard negative test, workflow with no `make` invocation: rc=2 (fails closed
      rather than reporting a vacuous pass).
- [x] Guard positive run on the fixed tree: rc=0, 7 tokens across 9 `make`
      invocations of `ci.yml`.
- [x] `bash scripts/pre-merge-check.sh` — **GATE_RC=0**, "All pre-merge checks passed — ready to merge into main" (steps 0 → 2b), including the new **Step 1c: ✅ PASS: make test-visual (standalone card-render EBOOT links)**; ran with `PSP_LATRO_SKIP_CPPCHECK=1` — no `src/` code is touched, which is the same skip the pre-commit hook applies to non-`src` changes (cppcheck's `--enable=all --inconclusive` sweep of `src/` was still running at 20 minutes and is unaffected by this change).
- [x] `make -C tests/unit run` — "All suites passed" (includes the new `check-ci-parity`), and the same via the gate's Step 2.
- [x] `bash scripts/check-chg-record.sh` — rc=0, base `github/main`, "1 record(s), 1 row(s) added"
- [x] `bash scripts/check-context.sh` — rc=0

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The visual test's *execution* (30 s headless boot, asserting no crash) stays in
  CI's `psp-boot` job, which is `workflow_dispatch`-only; running it locally is not
  part of this change. The local target mirrors CI's `psp-build` step, which is
  build-only by design.
- The other CI build surfaces were already mirrored locally, which is why the
  guard has no allowlist: `make EBOOT.PBP` (default build, and step 1 of
  pre-merge-check), `make EBOOT.PBP TEST_MODE=1`
  (`tests/integration/build_and_run_ppsspp.sh`), `make EBOOT.PBP RENDER_TEST=1
  FRAMEBUFFER_DUMP=1` (`scripts/verify-loop.sh`, `scripts/audit-screenshot.sh`,
  `make golden-test`), `make deploy PSP_DIR=…` (root `Makefile`).
- Residual, stated rather than hidden: the guard checks that a token is reachable
  from some runnable file, not that the local path builds what CI builds. A token
  mentioned in an unrelated script would satisfy it. It closes the "no local entry
  point at all" failure, which is the one that happened; it is not a build-graph
  proof.
- `make test-visual` leaves its artifacts in `tests/visual/test_card_render/`
  (`EBOOT.PBP`, `*.elf`, `*.o`), all gitignored — same as the game build.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
