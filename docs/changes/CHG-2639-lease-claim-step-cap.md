---
type: doc
status: done
area: project
tags: [tests, gates, agents, leases]
---

# CHG-2639-lease-claim-step-cap

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

`tests/unit/test_issue_lease.sh` hung instead of finishing or failing, and the
hang was inside `scripts/issue-lease.sh claim`, not the test's harness. The
captured trace ends at `claim 300 session-other` — the second claim on an active
lease.

That matters beyond one test because `test_issue_lease.sh` is in the
`check-phase` pool: the phase that runs *before* the suite loop stopped with no
verdict. Two pool processes were found hours old, blocked, with ~0.1 s of CPU,
and an earlier phase reported "76 check(s) failed or timed out" — an artefact of
the stall, not 76 findings.

Every subprocess on the claim path was **unbounded and inherited the caller's
stdin**:

| step | where | what it could wait on |
|---|---|---|
| `git ls-remote` / `git log` | `_remote_lease` | a transport that never answers |
| `git push` | `_push_claim`, `cmd_release` | a credential prompt, a stalled remote |
| `gh issue view` | `fix_reachability._issue_text` | GitHub, and the terminal |
| `bash scripts/lib/mainline.sh resolve` | `fix_reachability._resolve_mainline` | anything below it |

A child that inherits a live stdin can block on it; a child with no timeout keeps
the caller's pipe open, so the caller's command substitution waits too. That is
the shape a hang needs, and nothing in the chain could cap it.

## Approach

- **New `scripts/lib/bounded_run.py`** — one runner for the whole claim path.
  `stdin=/dev/null` unless input is passed; a non-interactive environment
  (`GIT_TERMINAL_PROMPT=0`, `GCM_INTERACTIVE=never`, no askpass, ssh in batch
  mode); a per-step cap (`ISSUE_LEASE_STEP_TIMEOUT`, default 60 s); on expiry it
  kills the child's **process group** (not just the child — a grandchild holding
  the pipe would reopen the same wait) and raises `StepTimeout`, which names the
  command.
- **`issue_lease.py`** routes every git call through it (plus
  `--no-optional-locks`, so a read does not take the index lock for background
  work), and every command is guarded by `_named_step_guard`: a timeout prints
  `ERROR: could not audit issue #N: <step> did not finish within Ns`, says the
  lease was **not arbitrated**, and exits **2**. Exit 2 is the existing
  fail-closed code for "the ref could not be read"; exit 1 would be a verdict
  about the ref that the ref never gave, and exit 0 would be worse.
- **`fix_reachability.py`** uses the same runner and keeps its own contract: a
  step that times out is **UNKNOWN**, never LANDED, so the #1990 probe stays
  fail-open and a stalled `gh` cannot block a claim.
- **`test_issue_lease.sh`** caps every lease invocation itself
  (`tests/unit/timeout_exec.py`, `LEASE_MAX_SECS`, default 90 s), so a hand-run
  `make check-issue-lease` cannot wait either. The layers are ordered so the
  narrowest one speaks: tool step 60 s → test 90 s → check-phase pool 600 s.

## Tasks

- [x] `scripts/lib/bounded_run.py` — capped, non-interactive, group-killing runner
- [x] `scripts/lib/issue_lease.py` — every git call bounded; `_named_step_guard` on claim/renew/release/status
- [x] `scripts/lib/fix_reachability.py` — bounded git/gh/mainline; a timeout reads UNKNOWN (fail open)
- [x] `tests/unit/test_issue_lease.sh` — `lease()` runs every call under `timeout_exec.py`
- [x] Test: a stalled `git ls-remote` exits 2 in ~2 s and names the step
- [x] Test: a stalled `gh` still grants the lease, and the NOTE names the step
- [x] Test: with the tool's cap above it, the harness cap kills the hang (124)

## Verification

- [x] `time bash tests/unit/test_issue_lease.sh` — 97/97 pass in 57 s (was 85 tests;
      12 are the new cap cases). Three consecutive runs, plus one in the primary
      checkout with the reported shape (stdout and stdin both pipes): all pass.
- [x] Induced stall, `git ls-remote`: `rc=2`, elapsed **2 s**, output names
      `git --no-optional-locks ls-remote --heads github refs/heads/claims/issue-900`
      and says the lease was not arbitrated.
- [x] Induced stall, `gh issue view`: `rc=0` in **3 s**, `OK: … claimed`, NOTE names
      `gh issue view 901 … did not finish within 2s`; no orphaned sleeper.
- [x] Harness cap alone (`ISSUE_LEASE_STEP_TIMEOUT=60`, `LEASE_MAX_SECS=3`): rc 124,
      `timeout_exec: 3s exceeded, killed process group: bash …/issue-lease.sh claim 902 …`.
- [x] `make -C tests/unit check-issue-lease` — the target the pool runs — completes.
- [x] Neighbours: `check-dispatch-leases`, `check-lease-reachability`,
      `check-check-phase-pool-selftest`.
- [x] `make edit-gate`.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (the lease's step cap, and the three caps)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**The hang was not reproduced on this machine.** Before the change the test
passed 85/85 in ~36 s in three shapes (stdin `/dev/null`, a live pipe, a tty), and
12 rounds of the exact failing sequence (`claim 300` active, then
`claim 300 session-other`) had a worst case of 1.3 s. So this change does not
claim a measured fix of an observed stall. What it does claim is narrower and
checkable: the *only* subprocesses that claim can block on were unbounded and
could prompt or read a pipe, and they no longer are. The trace's last line is a
claim on an active lease, whose reachable subprocesses are `git ls-remote` and
`git log` — both now bounded and named.

The "5 h 06 m" pool figure is not explained by the 600 s pool cap alone. A direct
`make -C tests/unit check-issue-lease` — which the process table showed as a
21-minute `make … check-*` child — had no cap at all, and that is the gap the
test's own `lease()` wrapper closes: the check now fails in bounded time however
it is started.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/CHG-2575-check-phase-timeout|CHG-2575]] — the pool cap this composes with
- [[HOME|Back to Home]]
