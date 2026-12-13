---
type: change
status: done
area: tooling
tags: [chg, tooling, leases, dispatch, verification]
created: |
---

# CHG-1990-lease-refuse-already-landed

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`issue-lease.sh claim` takes a ref CAS and answers *is anyone working this right
now*. It never asked *is this already done*. So the queue handed out solved work:
six seeded issues in a row reached an agent whose fix was already on
`github/main`. Only #1912 was still open, so it was the one that cost a dispatch —
but four near-misses in five is a rate, not bad luck.

The two existing nets each cover a different hole, which is why the gap survived:
the lease covers concurrent duplicate work, and `verify-fix-sha.sh` covers a fix
cited on the wrong line. Nobody covered "did it land at all".

Two things make this worth doing carefully rather than quickly.

**A sha cannot be grepped for.** A squash-merge or rebase mints a new commit id
carrying the same patch, so a sha in an issue body goes stale the moment the work
lands by any route but a fast-forward. `verify-fix-sha.sh` already answers this
with `git patch-id --stable`, and this change follows that discipline rather than
inventing a second answer: a cited sha counts as landed when its **patch** is on
the line.

**The instance that prompted the issue names no sha at all.** #1912's body cites
no commit. A sha-only check therefore reads it OPEN and hands out exactly the
same solved work again — the gate would have missed the very case it was filed
for. Measured on `github/main` @ `f138a66f` while building this:

| issue | sha probe alone | with the change-record probe |
|---|---|---|
| #1912 | OPEN — "no fixing commit named" | **LANDED** — `CHG-1912-golden-anchor-merge-candidate.md` |
| #1990 (this one) | OPEN | OPEN — no record yet |
| #1947 | OPEN | **LANDED** — `CHG-1947-scaffold-frontmatter.md` |

The working signal is the change record: `CHG-<issue>-*.md` is addressed by issue
number, so it survives any rebase or squash of the work it describes. It is read
from the **tree** (`git ls-tree`), never the working copy — an uncommitted local
record must not read as evidence of a landing.

## Approach

`scripts/lib/fix_reachability.py` (new) answers one question with three verdicts:

- **LANDED** — the fix is provably on the line. A caller may refuse.
- **OPEN** — provably not covered, or the issue names nothing to check.
- **UNKNOWN** — could not be established. Never refuses.

**Fail open, always.** Only a proven LANDED refuses a lease. UNKNOWN grants and
says so loudly, because refusing on an input you cannot read blocks real work
behind a verification failure nobody can see — and #2002's lesson is precisely
that an unreadable input must never read as *yes, already done*. The asymmetry is
deliberate: granting wrongly costs a dispatch, refusing wrongly strands an issue.

Probes, in order:

1. Fix-claim shas from the issue body and comments, narrowed to *claim* language
   (the `verify-fix-sha.sh` regex, so a sha quoted as evidence is not a claim).
   Each is checked as an ancestor, then by `patch-id` — so a rebased or squashed
   cite is not cried wolf on.
2. With no claim, the change-record probe above.
3. Anything unreadable — gh missing, issue unreadable, ref unresolvable or
   shadowed — is UNKNOWN.

Ref resolution follows `scripts/lib/mainline.sh`'s #1470 rule: never hand git a
short name, and a name with a remote component but no `refs/remotes/` entry is
UNKNOWN rather than answered by a local branch wearing that name.

`cmd_claim` calls it and refuses with a **new exit code 3**
(`EXIT_ALREADY_LANDED`), distinct from `EXIT_NOT_OWNED` on purpose: "someone else
holds the lease" is a *retry later* answer, "this is already solved" is a *do not
start* answer. An agent burning a dispatch on the wrong one is the bug.

`LEASE_REACHABILITY=0` disables the gate for an operator who knows better, and
the refusal message names that escape hatch rather than failing mysteriously.

**Not re-implemented:** the open-PR skip (#1980, `f5724d2c`) already in
`dispatch.py`. That covers work with a PR open; this covers work solved with no
PR, or solved and merged while the issue stayed open. They are complementary and
neither subsumes the other.

## Tasks

- [x] Resolve by content, not sha — `patch-id --stable`, following
      `verify-fix-sha.sh` rather than duplicating its answer
- [x] Add the change-record probe, after measuring that a sha-only check reads
      #1912 OPEN — the exact instance the issue was filed for
- [x] Fail open on every uncertain path, and say so when the gate is disabled
- [x] New exit code 3, distinct from "claimed by another"
- [x] Ref resolution that never lets a local branch stand in for the mainline
- [x] `LEASE_REACHABILITY=0` override, named in the refusal message
- [x] Control test asserting **both** directions, plus a mutant that fails
- [x] Wire into `make run` and `.PHONY`

## Verification

- `make check-lease-reachability` — **rc 0**, 13 checks
- `make pre-merge-check` — **rc 0**
- `make check-docs`, `scripts/doc-status.py --check`, `scripts/check-chg-record.sh` — **rc 0**

**Both directions are asserted, and that is the point.** A test proving only
"refuses a landed issue" passes just as well against a claim that refuses
everything; one proving only "grants an open issue" passes against today's code.
The control also builds a mutant with the gate removed and asserts it does *not*
refuse, so direction 1 has teeth.

Two real defects surfaced while building it, both found by the fail-open cases
rather than by reading the code:

- **An unresolvable ref reported LANDED.** The resolver fell through to
  `refs/heads/main` for any unresolvable name, so a checkout with no remote
  judged the mainline through a local branch — the #1470 bug in another guise.
  Now UNKNOWN.
- **`gh`'s stderr was discarded**, so a stub failing for its own reasons was
  indistinguishable from a missing `gh`, and the control failed open *for the
  wrong reason* — a passing-looking suite that never exercised the gate. The
  failure tail is now passed through.

Not run: no PSP build (no code under `src/` changed); the change is
`scripts/` + `tests/` only.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

The issue's cheaper half — "if the issue is CLOSED, never propose it" — is **not**
implemented here. It would have caught four of the five instances and belongs in
`dispatch.py`'s candidate filter alongside the open-PR skip, which is a different
predicate on a different list. Doing it in the lease would mean a `gh` call on
every claim to answer a question about proposals, not about ownership. Worth its
own change; this one closes the case a lease can actually judge.

The patch index is bounded to the last 500 non-merge commits, as in
`verify-fix-sha.sh`: this runs inside a claim, which is on the dispatch path, and
an unbounded `git log -p` would make every claim pay for a full repatch. A fix
older than that window still reads LANDED if its sha is an ancestor — the
window only bounds the *patch* fallback.

Refs: #1980 (open-PR skip, not reimplemented), #1912 (the instance), #1470
(mainline resolution), #2002 (fail open), #1339 (landed means merged).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]