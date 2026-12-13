---
type: fix
status: done
area: project
tags: [gate, tests, performance, lease]
---

# CHG-2019-lease-stdin-probe

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`test_issue_lease.sh` took **48s**, 44% of the whole pre-merge gate (`make -C tests/unit run` = 104.7s), and its most eye-catching line was a `sleep 30` whose purpose nobody could reconstruct.

The block under investigation:

```sh
( cd "$R11" && exec 0< <(sleep 30); bash "$LEASE" claim 501 session-stdin > "$STDIN_OUT" 2>&1 ) &
STDIN_PID=$!
STDIN_WAIT=0
while kill -0 "$STDIN_PID" 2>/dev/null && [ "$STDIN_WAIT" -lt 20 ]; do sleep 0.5; STDIN_WAIT=$((STDIN_WAIT+1)); done
```

Its stated intent is real and worth keeping: `git hash-object -t tree --stdin` blocks
until EOF unless handed an empty input, so a claim must not inherit a live stdin. That
is a genuine hazard — `_empty_tree()` in `scripts/lib/issue_lease.py` passes
`input=""` precisely to avoid it, and its docstring records the measurement.

## Approach

The probe was measuring itself. A backgrounded subshell cannot exit while `sleep 30` is
still its stdin, so `wait` — and the `kill -0` poll loop standing in for it — always
cost the full 30s regardless of what the claim did.

The control that settles it: the identical scaffolding with `true` in place of the
claim also takes **30.01s**, while the command alone with the writer still alive takes
**0.01s**. And the claim itself returns in **0s** under a 300s stdin writer.

So `PASS: stdin: the claim does not wait on stdin` was produced by the scaffolding, not
observed from the claim. **The assertion could not fail for the reason it exists**: a
regression that made the claim genuinely read stdin would still have passed, because
the writer outlives the claim either way.

The fix moves the writer onto a FIFO held open by a process the claim never owns, runs
the claim in the foreground where its duration is directly observable, and asserts on
**that duration** rather than on the liveness of a wrapper.

## Tasks

- [x] Attribute the 48s — remove the probe block and the script runs in 0.6s
- [x] Prove the cost is the scaffolding: `true` under the same `exec 0< <(sleep 30)` = 30.01s
- [x] Prove the claim never reads stdin: 0s under a 300s writer
- [x] Rewrite the probe to assert on the claim's own elapsed time
- [x] Verify the new probe FAILS when the claim reads stdin
- [x] Keep all 42 assertions green

## Verification

**Control — remove `input=""` from `_empty_tree()`, the exact bug the test exists for:**

```
FAIL: stdin: the claim took 31s while a 30s writer held stdin open — it read stdin
=== 42 tests: 41 passed, 1 failed ===
rc=1
```

Restored, **42/42, rc=0**, and the claim reports its own time:

```
PASS: stdin: the claim returned in 0s with stdin held open for 30s (it did not read stdin)
```

**Runtime: 48s → 17s**, measured over four consecutive runs (17.4 / 16.6 / 17.0 / 17.6s),
no variance worth reporting.

The threshold is 25s against a 30s writer, so the assertion cannot trip on a slow
machine: a claim that reads stdin cannot return before the writer exits, which puts it
at 30s or beyond.

## Notes

**What I got wrong on the way here, since each wrong turn cost a measurement:**

1. *"The 90 C suites are slow."* They are 1.0s in total, median 4ms. My first sweep read
   28.5s — cold page cache on 90 fresh `exec`s. Three further sweeps read 1.0 / 1.0 /
   0.9s. Reporting the cold number would have filed a performance claim against the
   tests that does not exist.
2. *"This script does network."* It makes zero `gh` calls; its remotes are local bare
   repos, and `git ls-remote` inside one is 0.036s.
3. *"The 32 python startups dominate."* 0.197s each in a throwaway repo, not the 1.29s
   measured against a real GitHub remote.
4. *"Four rewrites of the probe."* Two silently dropped the live reader and so weakened
   the assertion; one 19.8s reading was noise that did not reproduce. A FIFO writer owned
   by the waited-on subshell is still 30s — the ownership, not the FIFO, is the whole
   mechanism.

**Still unexplained, and deliberately not claimed:** the remaining ~17s is spread evenly
across all sections (~8.5s lifecycle/race/TTL, ~7.2s push transport, ~2.9s empty-tree and
stdin), not concentrated in one place. 18 lease invocations at ~0.2s account for ~4s, and
the `gh` reachability probe inside them for ~2s of that. The rest is 12 `make_repo`
fixtures and per-invocation python startup. There is no single hot spot left to remove,
and the gate is now a third of what it was.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]