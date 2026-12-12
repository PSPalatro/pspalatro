---
type: doc
status: done
area: project
tags: [chg, golden, gate, parallel, 2494]
---

# CHG-2494-golden-parallel

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

`scripts/golden-gate.sh` (#2480) put the committed pixel baseline in front of the
merge gate, but it ran the scoped captures one after another: on the 5-screen
core scope measured here, **290 s wall** (283 s in the sweep). That is a third of
a ~1,034 s gate, and the work is independent per screen.

The parallel machinery already existed and was not being used. `golden-sweep.sh`
grew `--jobs N` in #2268: N worker shells, each with its own hermetic PPSSPP home
(`build/golden-home-<w>`, so the memstick, save state and dump path are not
shared), `GOLDEN_NO_KILL=1` so a worker's launch does not `pkill` its siblings,
and the pre-launch foreign-capture guard kept at the sweep's start. The gate
called `golden-fast.sh`, which called the sweep with no `--jobs`, so the pool
width was always 1.

The ticket names `PSP_LATRO_SWEEP_WORKERS`, but that is the release-hygiene
unmerged-branch audit's knob (`scripts/branch_reclamation_sweep.py`), not the
golden sweep's. The golden capture pool's mechanism is `--jobs` (#2268); this
change reuses that and adds only the gate-level name for its width.

The scoping half was also wrong in an expensive way. `golden-fast.sh` always
pulls in the core set (`menu`, `ingame`, `shop`, `blinds`, `cashout`), so a diff
that cannot draw anything — a docs-only PR — still paid five captures. Its
`why` lines went to stderr and the gate never repeated them, so the run could not
say why a screen was in scope.

## Approach

**Pass the width; do not build a second pool.** `golden-fast.sh` gains `--jobs N`
and forwards it to `golden-sweep.sh` unchanged, on all three capture paths
(scoped, shared-infra full sweep, untracked-src full sweep). `golden-gate.sh`
owns the width as `GOLDEN_GATE_JOBS`, default `min(cpu_count, 4)` — the width
#2268 proved for concurrent captures, capped so a wide host does not start more
emulators than the scope has screens. `=1` is the serial loop, which is exactly
what the sweep already does for `--jobs 1`. A non-numeric or zero width is
COULD NOT AUDIT rather than a silent clamp, because a mistyped width must not be
read as "the gate ran as asked".

Isolation is inherited, not reimplemented: per-worker `--home`
(`build/golden-home-<w>`), one warm render EBOOT shared read-only, per-screen
logs and compare records already keyed by screen name, and `GOLDEN_NO_KILL=1`
inside the pool. The harness's per-home runtime install and its dual-memstick
layout are unchanged (#2252, #2268).

**Report the scope's reasons.** `golden-fast.sh` now emits one
`golden-fast-scope:` line per compared screen naming the declared source(s) that
moved, or saying `CORE SET — no declared source changed (backstop)` when the
core set is the only reason. The gate repeats those lines under
`scope — why each screen was compared:`, so the reason survives in the gate's
own report instead of only in the live sweep output.

**Docs-only costs zero captures.** Before the runtime check, the gate asks
`golden-fast.sh --print-only` (which captures nothing) whether the diff has
anything to compare. If every changed path — committed, staged, unstaged and
untracked — is under `docs/`, no frame can move: the gate reports
`NOTHING TO COMPARE — docs-only diff: 0 screen captures` and exits 0 without a
runtime and without a capture. The probe is advisory; any error in it is ignored
and the capture run produces the real verdict (fail-closed: it captures).

**The gate's own wording stays honest.** A docs-only PASS says zero captures
rather than "the scoped screens matched"; the pre-merge summary says "no
in-scope screen failed" and points at step 2c for what was compared.

## Tasks

- [x] `scripts/golden-fast.sh` — `--jobs` passthrough on every capture path;
      `golden-fast-scope:` reasons; docs-only zero-screen exit
- [x] `scripts/golden-gate.sh` — `GOLDEN_GATE_JOBS` (default `min(cpu, 4)`,
      `=1` serial, invalid → rc 2), scope probe, docs-only path, why report
- [x] `scripts/pre-merge-check.sh` — PASS wording no longer claims captures that
      did not happen
- [x] `tests/unit/check_golden_gate_selftest.sh` — docs-only with no runtime,
      code-diff control (still COULD NOT AUDIT), width passthrough for 3 and 1,
      invalid widths, why report, core-set wording
- [x] `docs/project/WORKFLOWS.md` — document the width and the zero-capture case
- [x] Measure serial before/after on one tree; prove parallel and serial verdicts
      identical; prove a broken frame still fails under the parallel path
- [x] This record + index row

## Verification

Host: macOS, 8 CPUs, PPSSPP 1.20.4 (`/opt/homebrew/bin/ppsspp`), runtime
`$HOME/.config/ppsspp/PSP/GAME/PSPalatro`, one warm render build
(`make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1`, 71 s, paid before both runs).
Scope on this branch: the 5-screen core set (no declared `sources` changed).

| Run | Command | Wall | Sweep | Verdict |
|---|---|---|---|---|
| serial, before | gate at `8a39b593`, no width knob | **290.2 s** | 283 s | rc 5, `ingame` stale |
| serial, after | gate, `GOLDEN_GATE_JOBS=1` | **282.4 s** | 278 s | rc 5, `ingame` stale |
| parallel, after | gate, `GOLDEN_GATE_JOBS` default (4) | **110.7 s** | 106 s | rc 5, `ingame` stale |

**2.6× faster** against the same-tree serial control (`=1`), 2.6× against the
pre-change run. Per screen (`=1` → pool): menu 58 → 58 s, blinds 55 → 58,
ingame 55 → 58, shop 55 → 58, cashout 55 → 47. The pool's wall clock is the
slowest worker round plus its second round, not the sum; the first clean
parallel run on this tree measured 87.6 s (83 s), so the width's benefit moves
with host load but never returns fewer or different verdicts.

Verdict identity (same tree, same goldens; only times differ):

```
serial =1 : PASS menu 24 · PASS blinds 0 · PASS ingame 0 · PASS shop 0 · PASS cashout 0 · rc 5 (ingame)
parallel  : PASS menu 24 · PASS blinds 0 · PASS ingame 0 · PASS shop 0 · PASS cashout 0 · rc 5 (ingame)
```

The per-screen `artifacts/compare_<screen>.json` records — the byte-level
readings the verdict comes from (`match`, `within_tolerance`, `max_channel_diff_any_pixel`,
`pixels_over_tolerance`, `mean_abs_channel_diff`) — were captured from both runs
and compared with `diff -r`: **byte-identical, no output**. The verdict lines,
sorted per screen with the elapsed seconds normalised, are **identical** (`diff`
of the two extracted sets is empty); the exit code is 5 in both. Ordering under
the pool is by completion, so the lines are compared as a per-screen set, not as
positional text.

`=1` control: the measured 282.4 s run above IS the serial loop, and the selftest
asserts the capture invocation receives `--jobs 1`. A broken-frame control was
run through the parallel path: the `menu` anchor was corrupted in a way that
moves ~63,000 pixels and its `sha256` re-synced so provenance still passes (a
frame that moved, not a metadata error), then `golden-sweep.sh --jobs 2
--screens "menu:0 shop:3"` was run. It exits 1 with

```
menu failed attempt 1 (rc=2, 63007 px) — retrying once
PASS  shop   (0 px over tolerance, 56s)
FAIL  menu   (rc=2, 63007 px over tolerance, max 255) — both attempts
```

so a per-worker failure is tallied and retried under the pool, not swallowed by
its sibling's PASS. The corrupted files were restored with `git checkout --`.

Scoping, confirmed by the run itself:

```
scope — why each screen was compared:
  menu:0 CORE SET — no declared source changed (backstop)
  blinds:1 CORE SET — no declared source changed (backstop)
  ingame:2 CORE SET — no declared source changed (backstop)
  shop:3 CORE SET — no declared source changed (backstop)
  cashout:7 CORE SET — no declared source changed (backstop)
```

So on this tree **every compared screen had no changed declared source**: they
were the core-set backstop, and the report says so instead of implying the map
predicted them. A docs-only tree now reports zero captures; the selftest proves
it exits 0 with no runtime, and a source-diff control still returns COULD NOT
AUDIT without one.

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (step 2c's width knob and zero-capture case)

## Notes

- The pool's guard is host-wide and the harness pkill is host-wide; a foreign
  capture on the same host still makes the sweep refuse (rc 2), and that is
  correct. Timings above were taken with no other capture in flight; one attempt
  was refused mid-run by another worktree's sweep and was re-run rather than
  reported.
- The gate pays one extra `golden-fast.sh --print-only` pass (~0.2 s) to decide
  docs-only before the runtime check. The real capture run repeats that scoping;
  the duplication is deliberate, so the zero-capture decision is owned by the
  scoping script rather than a second predicate in the gate.
- Serial remains reachable and is the default for `golden-fast.sh` invoked
  directly; only the gate defaults to a pool, because only the gate is a
  one-shot merge step where width is free.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
