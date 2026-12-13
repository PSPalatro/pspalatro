# CHG-2087-tex-manifest-without-sdk

- **Issue:** #2087
- **Branch:** `fix/2087-ci-host-unit-tests`
- **Date:** 2026-10-03

## Context

PR #2088 added a CI job named `Unit Tests (host, no PSP SDK)` and wired it to
`make test`. That target is the PSP build: the root `Makefile` has an
unconditional `include $(PSPSDK)/lib/build.mak` at `Makefile:537`, so the job
needs a PSP SDK it explicitly claims not to require. The runner log showed the
consequence and nothing else:

```
Makefile:537: /lib/build.mak: No such file or directory
```

The job therefore **can never pass**, and because it fails, the useful signal is
absent: `github/main` runs no host test suite at all, so a green run on main
currently attests only to clang-format and the docs gate.

`tests/unit/Makefile` already has its own `run:` target (line ~1307) that chains
the ~25 checks and then `all`, and it needs no SDK. That is the route #2088
should have used.

Fixing the route exposes a second, separate blocker: `build/generated/tex_manifest.h`
is **generated, never committed**, and four link sets reach it transitively. On a
clean checkout the build dies with:

```
../../src/card_render_atlas.c:11:10: fatal error: generated/tex_manifest.h file not found
```

The root Makefile can build that header (`Makefile:100`), but reaching any target
through the root Makefile means passing the unconditional PSPSDK include at line
537 — the one thing an SDK-free host run must not require.

## Approach

Add a `tex-manifest` target to `tests/unit/Makefile` that invokes the same
generator, the same script and the same output directory as the existing #1247
sidebar rule, so `build/generated` is populated without the SDK.

The dependency is declared **per-suite as an order-only prerequisite on the four
targets that need it** — `DGP`, `MBUD`, `BOOST`, `CB` — and deliberately *not* on
`all:`. Two independent constraints make that the only shape that works:

1. `all` is `.PHONY`, and make does not honour an order-only prerequisite there
   ahead of its normal prerequisites. Wiring it on `all:` was tried first and
   **failed in practice**: the first suite still began compiling before the
   generator ran, and died with the error quoted above. This was measured, not
   assumed — the ordering guarantee does not exist for a phony aggregate.
2. `check_test_targets.sh` parses the aggregate as
   `/^all:[ \t]*\$\(TEST_TARGETS\)/`. Any prerequisite added to that line makes
   the rule fail to match, and the gate exits 2 with
   `FATAL: no 'all: $(TEST_TARGETS)' rule found`.

Per-suite order-only satisfies both: each suite's own recipe cannot start before
the header exists, and the aggregate line is untouched.

Scope note: the root `Makefile` PSPSDK include is left alone — making it
conditional is a larger change and belongs on `main` once, on its own.

## Tasks

- [x] Confirm the two failure modes on a clean tree: the SDK include at
      `Makefile:537`, and the untracked `tex_manifest.h`.
- [x] Determine which suites actually reach `tex_manifest.h`, by finding every
      `*_SRCS` list linking a consumer (`card_render_atlas.c`, `draw_stage_bg.c`).
      Result: exactly `DGP`, `MBUD`, `BOOST`, `CB` — no missing, no extra.
- [x] Add the `tex-manifest` target, following the existing #1247 sidebar rule.
- [x] Wire the four suites with an order-only prerequisite on the header.
- [x] Verify from a wiped `build/generated` that each of the four exits 0 and
      that the binary is freshly built (mtime checked, not assumed).
- [x] Mutate the wiring — remove the `BOOST` prerequisite — and confirm the
      original fatal error returns; restore and `cmp`-verify the restore.
- [x] Run `check-test-targets` (102 suites, OK).
- [ ] CI job in `.github/workflows/ci.yml` — **intentionally not in this commit.**
      Two prerequisites it must satisfy are recorded below.

## Verification

Measured on a wiped `build/generated` with the affected binaries deleted first,
under a stripped environment (`env -i PATH=... HOME=...`, no `PSPSDK`/`PSPDEV`),
so a stale binary could not mask a failure:

| command | result |
|---|---|
| `make -C tests/unit test_booster_open` | **EXIT=0**, header generated, binary mtime fresh |
| `make -C tests/unit test_draw_gameplay` | **EXIT=0**, header generated |
| `make -C tests/unit test_card_batch` | **EXIT=0**, header generated |
| `make -C tests/unit test_motion_budget` | **EXIT=0**, header generated |
| `make -C tests/unit check-test-targets` | **EXIT=0** — OK, 102 suites, every one wired, defined before `all:`, carrying its own rule |

No `psp-config`, `PSPSDK` or `build.mak` error appears anywhere in the run: the
run is SDK-free, which was the whole point.

**Mutation table** — the new wiring must be load-bearing, or it is decoration:

| # | mutation | expected | observed |
|---|---|---|---|
| 1 | remove `\| ../../build/generated/tex_manifest.h` from `$(BOOST_TARGET)` | build fails | **caught** — `EXIT=2`, reproduces `card_render_atlas.c:11:10: fatal error: 'generated/tex_manifest.h' file not found` |

Restore: `cmp` reports `Makefile` byte-identical to the pre-mutation file, and a
repeat run from a wiped `build/generated` exits **0** again.

`AUD_SRCS` (including its `../../src/audio.c` link) and `JNEG_TARGET` are
untouched, as required.

### Prerequisites for the CI job (not in this commit)

Two environment facts were measured while verifying, and the job must handle both:

- **`tools/build_textures.py` needs Pillow.** Without it the recipe fails with
  `Error: PIL (Pillow) is required`, and the suite target fails rather than
  skipping.
- **The repo's scripts need Python 3.10+.** `scripts/dispatch.py` and
  `scripts/check-doc-index.py` use `X | None` annotation syntax, which is a
  `SyntaxError` on 3.9. On this machine `/usr/bin/python3` is **3.9.6**, so a
  stripped `PATH=/usr/bin:/bin` fails before reaching any C compile. The runner
  image's default interpreter is not guaranteed to satisfy this.

So the job should pin an interpreter with `actions/setup-python` (3.10+) and
install `Pillow` before invoking `make -C tests/unit run` — never root
`make test`.