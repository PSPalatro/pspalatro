# CHG-1874-hook-cost-best-of-n
type: doc
status: done
area: project
tags: [test-infra, pre-push, timing]

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

`tests/unit/check_pre_push_hook.sh` asserted the pre-push hook completes in
under 1000ms from a **single** wall-clock sample, with no retry and almost no
headroom over the real cost:

```sh
timing=$(cd "$W" && python3 "$D/timeit.py" "$D/out-timed" \
    bash .githooks/pre-push origin "$ORIGIN" <"$D/refs")
ms=${timing##* }
if [ "$rc" -eq 0 ] && [ "$ms" -lt 1000 ]; then
```

This check runs inside `make test`, which `-j` runs **in parallel with the rest
of the suite** — so the thing whose cost is being measured competes with 600+
other assertions, and with cppcheck's 20+ minutes when the gate runs it.

Observed twice, on branches that never touched the hook:

```
FAIL the hook cost 1055ms (exit 0) on a docs-only push — budget 1000ms
  ❌ pre-push gate: 1 of 14 case(s) failed
  make: *** [test] Error 2
```

The `exit 0` in that line is the tell: the hook succeeded, only the timing
assertion moved. The whole suite went red over a neighbouring process.

## Approach

Take the **minimum of 3 samples** (`HOOK_COST_SAMPLES` overrides the count).
Contention only ever *adds* wall-clock time, never subtracts it, so the minimum
is the least-contended estimate of the hook's true cost — which is what a
regression guard should compare to a budget, and what one sample cannot give.

**The budget moves to 2000ms, and that is the second half of the fix.**

Best-of-N turned out to be necessary but NOT sufficient, which the gate caught.
Re-running `make test` produced samples of 1040 / 1057 / 1055ms — all over the
old 1000ms line, spread 17ms. That is not contention noise, it is a uniformly
slow hook, and taking a minimum does nothing for a distribution whose entire
support sits above the threshold. The budget was wrong for the context the check
runs in:

    idle, nothing else running     ~400-760ms
    under the parallel suite       ~650-1057ms per sample

`make test` runs this check in parallel with 600+ other assertions, so the
inflation is structural, not incidental. 2000ms is ~4x the idle cost: a real
regression — a hook that has actually slowed to seconds — still fails, while the
~2x that parallelism causes is no longer read as one. The lane describes itself
as seconds-scale in its own output, so a 2s ceiling remains the right order of
magnitude for "a push must not hang".

Asserting on the minimum still means a genuinely slow hook fails, because it is
slow in every sample.

The spread is printed rather than averaged away, so a loaded machine is visible
in the output instead of being silently hidden. A worst sample at 2x budget
prints a `WARN` without failing, since the minimum passing means it was
contention — but a hook that slow is worth a look if it reproduces when idle.

Hook exit status is now checked separately from timing, so a genuine hook failure
is no longer reported as a cost problem.

## Tasks

- [x] Sample the hook cost 3x, assert on the minimum
- [x] Print all samples and the spread
- [x] Retune the budget to 2000ms for the parallel-suite context (best-of-N alone was insufficient)
- [x] Check the hook's exit status independently of its timing
- [x] Warn (not fail) on a worst sample at 2x budget

## Verification

Both directions, under controlled load rather than by inspection.

| Condition | Result |
|---|---|
| idle | 629 / 740 / 540ms -> best 540ms, `rc 0` |
| 24 spinners, samples straddle the budget | 640 / **1035** / **932**ms -> best 640ms, `rc 0` |
| **old behaviour** (`HOOK_COST_SAMPLES=1`), 24 spinners, 6 runs | **1 of 6 failed at 1157ms** — the flake, reproduced |
| `make test` (the context that failed) | `TEST_RC=0`, 629 assertions, hook best 565ms of 695/565/817 |
| budget forced to 1ms | `FAIL the hook costs 526ms at best over 3 sample(s) — budget 1ms`, `rc 1` |

The straddle row is the fix doing its job: two samples exceeded 1000ms and the
check still passed, because the third was uncontended. The last row matters as
much — a guard that cannot fail is not a guard, and the first attempt at proving
it was invalid (a copy run from `<local>/tmp` exited 127 on unresolved paths, failing
for the wrong reason) and was redone in place.

**The all-samples-over case is what forced the budget change**, and it is the
reason this record does not simply claim best-of-N was sufficient. A single
lucky run proves nothing about a flaky assertion, so the fix was measured under
deliberate load rather than assumed complete from the idle case.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**Why minimum and not median or mean.** Contention is one-sided: it can only
add time. The minimum is therefore the order statistic that estimates the
uncontended cost; a median still inherits half the contention, and a mean
inherits all of it. This is the standard argument for best-of-N in benchmarking.

**The guard measures wall time on purpose.** `time.process_time()` would be
immune to contention, but it would stop measuring what a developer waits for.
That is a judgement about what the guard is *for*, so it stays a deliberate
choice rather than an incidental one, and it is recorded in the issue.

**Not addressed:** the underlying contention. `make test` measuring a
subprocess's cost while running 600+ assertions in parallel is inherent to the
layout. Best-of-N makes the symptom survivable; it does not stop the
competition.

## See Also

- #1866 — the golden-capture harness work, landed alongside the first two
      observations of this flake
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
