---
type: change
status: archived
area: project
tags: [chg, lease,push,retry]
created: |
---

# CHG-1624-lease-push-retry

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1624 |

## Context

`scripts/issue-lease.sh claim` pushes a freshly built commit to `claims/issue-N`; the push intermittently exits non-zero with `error: RPC failed; HTTP 400 …` — sometimes *after* the ref has landed and sometimes without creating it. #1615 fixed the **verdict** over that fault (`won` is read from the ref's state, so a 400 that landed is still a win); this record is the hardening of the **attempt** itself.

The issue's stated trigger — that the fault comes from the parentless lease commit `claim` builds — does **not** reproduce. Measured tonight, from the board's checkout:

| Path | Attempts | Result |
|---|---|---|
| `issue-lease.sh claim`, fresh (parentless by construction) | 11 | **11 clean** — ref landed, no 400 at all |
| hand-built parentless `commit-tree` + plain push | 12+ | **400 every time**, ref never landed |
| hand-built **parented** (`-p HEAD`) + plain push | 6 | 6 clean |
| the same sha pushed through `_push_claim` itself | 2 | 400, `won=False` |
| HTTP/1.1 pinned (`-c http.version=HTTP/1.1`) | 2 | still fails (sideband disconnect) |
| a byte-shape copy of the script's own commit (same tree, same message, parent-free) | 2 | **400** |

So parenthood is not the discriminator, the tree is not, the message is not, the ref namespace is not, and it is not an HTTP/2 problem — and a commit indistinguishable in shape from one that pushed cleanly minutes earlier failed twice. **The fault is real and remains unexplained.** The full arm table and the three next hypotheses (pack object count, concurrent pushes to the same remote, client version `2.39.3 (Apple Git-146)`) are recorded on #1624 so the negative is reachable rather than lost.

## Approach

Harden the attempt without pretending to have found the mechanism:

- `_push_claim` retries **once**, and only for the one shape a retry can fix — the ref is **absent** after the attempt. A ref that exists and carries someone else's commit is a genuine compare-and-swap loss; re-pushing the same fast-forward-only refspec cannot change that, so it is never retried.
- The first attempt's stderr is kept (`first_error`) and printed with a `NOTE` when the retry won, because a retry that hides its cause would lose the diagnosability #1615 asked for: the operator sees that it took two attempts *and* what the first one said.
- `PushResult` gains `attempts` and `first_error`, both defaulted, so existing constructions stand.

## Tasks

- [x] One-shot retry, gated on an absent ref after the attempt
- [x] First attempt's error preserved and reported with the retry
- [x] Test arms for the retry, the no-retry-when-it-landed case, and the never-lands control
- [ ] Root-cause the fault itself — deliberately **not** attempted here; the hypotheses are on the issue

## Verification

`bash tests/unit/test_issue_lease.sh` → **36 passed, 0 failed**. New arms, all through the existing `git`-shim harness (a real bare remote, the push intercepted and made to fail exactly as the transport does):

- `land-on-retry` (first attempt vanishes, second lands): exit 0, `OK`, the `NOTE` line present, and the ref present afterwards.
- `land-then-fail` (shape A — the ref already carries our commit): exit 0 **and no `NOTE`** — the retry must not fire when the CAS already succeeded.
- `never-lands` (control): still exits 1 with `could not push claim ref`, and no ref is left behind — the retry does not mask a persistent failure.

**Teeth**: with the retry disabled (`while attempts < 1`), exactly the four recovery checks fail — `retry: expected exit 0 after the retry, got 1` — while all five control/arm checks stay green (32 passed, 4 failed); restoring the line returns 36/36. The new checks are not vacuous.

Normal-path behaviour is unchanged, and that is measured rather than assumed: the eleven real `claim` invocations run during this investigation all took one attempt, so the retry fired zero times outside its arm.

## Context sync

- [x] No `docs/project/*` or `AGENTS.md` change: the claim protocol's documented behaviour (claim, release, status) is unchanged; only a failing attempt is retried.
- [x] `docs/changes/INDEX.md` row added by this branch.

## Notes

- The retry bounds the *frequency* of the shape-B loss; it does not remove it. If the mechanism turns out to be the pack's object count or concurrent pushes, the honest fix would be where the fault actually is, and this retry becomes redundant rather than wrong.
- #1615's read-back is what makes that possible: without a ref-state verdict, a retry would be guessing.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
