---
type: change
status: done
area: test
tags: [chg, tests, dispatch, hermetic, tooling, controls]
created: |
---

# CHG-2076-dispatch-controls-hermetic

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2076 reported that `tests/unit/dispatch_open_pr_control.py` "asserts against live
issue numbers, so it fails as those issues close", citing #1964 and #1965 both
being CLOSED. It quoted a real gate failure:

```
FAIL: #1965 has no open PR and must still be dispatched
make[2]: *** [check-dispatch-open-pr-guard] Error 1
```

and proposed rewriting the control to inject a synthetic issue set, the way
`check_dispatch_leases.py` builds fixture claim refs.

**The symptom reproduces; the cause does not.** That distinction is the whole of
this record.

## The control is hermetic already

`dispatch_open_pr_control.py` never reads the issue tracker. `fake_run` replaces
`dispatch.run` wholesale and answers from a dict the test itself builds:

```python
PR_BODIES = {1972: "Fixes #1964\n\nAlso closes #1968 in the same change.\n"}
issues = [{"number": 1964, ...}, {"number": 1965, ...}]
```

Every issue number in the file is a literal inside that fixture or an assertion
reading its result. Three checks establish there is no path from the live tracker
to the assertions:

1. **With `gh` and `herdr` replaced by scripts that exit 9**, all four dispatch
   controls still pass and invoke neither tool. stderr is empty — nothing tried.
2. **Run from a bare temp directory with no git repository at all**, the open-PR
   control still passes. The control stubs `repo_root` to `<local>/tmp`, so it has no
   path to the real repo or its remotes.
3. **The only `gh`/`herdr` mentions in the file are string comparisons inside
   `fake_run`** — `cmd[:3] == ["gh", "issue", "list"]` — i.e. the interceptor
   matching what `dispatch.run` was about to be called with.

So #1964 and #1965 being closed cannot change the outcome. They are literals.

## What actually produces the reported failure

Reverting the #1980 guard in `scripts/dispatch.py` — `open_prs` back to
`return []` — reproduces the quoted output **byte for byte**, all three lines:

```
PROPOSED=[1964]
COVERED_SKIPPED=[]
FAIL: #1964 has open PR #1972 but was still proposed to an agent
FAIL: the skip was not reported -- a silent skip is indistinguishable from a filter that matched nothing
FAIL: #1965 has no open PR and must still be dispatched
```

That is the reverting control working: it bites on real code drift in
`scripts/dispatch.py`, not on the passage of time. On current `main` the control
passes and has never stopped passing for the stated reason.

The three siblings #2076 listed as unchecked are hermetic too — all three
intercept `git ls-remote` as well as `gh`
(`dispatch_settle_control.py:73`), so a lease ref appearing on the remote cannot
move them either.

## What this PR adds

`tests/unit/check_dispatch_controls_hermetic.py`, wired into `run` and `.PHONY`:

- all four controls pass with no live `gh`/`herdr` reachable;
- the open-PR control passes from a bare directory with no repository;
- the control's source contains no `subprocess`/`os.*` call naming `gh`,
  `herdr` or `git` — so the coupling cannot be reintroduced silently.

The third check matches a **call shape**, not the bare words. That detail is the
one worth keeping: my first version stripped string literals before scanning for
`gh`, and it **passed** a mutation that added a live `subprocess.run(["gh",
"issue", "view", ...])` — because stripping the literals removed the evidence.
`fake_run` legitimately compares command lists containing `"gh"`, and the module
docstring discusses the bug in prose, so a token scan is the wrong tool either way.

## Two bugs I introduced and caught

Worth recording because both produced a green result while asserting nothing.

1. **`fail = True` inside a check function is a local, not the module global.**
   Every check printed its own `FAIL` and the process still exited 0 — a guard
   whose exit code could not move. The first version of this guard was therefore
   incapable of failing, and it "passed" the live-`gh` mutation below. Fixed by
   having each check return a bool and `main` aggregate, so there is nothing to
   shadow.
2. **The leak check scanned for the wrong thing** (point 1 above). Replaced with
   a call-shaped pattern that matches `subprocess.*`/`os.*` and then inspects the
   balanced-paren argument text.

Both were found by mutating the thing under test and reading the exit code,
which is the only reason the table below is evidence.

## Mutation table

Four mutations, each adding live tool use to `dispatch_open_pr_control.py`,
rebuilt and re-run each time. The control was restored and verified byte-identical
after every one.

| # | Mutation | Verdict |
|---|---|---|
| M1 | `subprocess.run(["gh","issue","view",...])` in the control | CAUGHT (rc=1) |
| M2 | `subprocess.run(["git","ls-remote","--heads","github"])` | CAUGHT (rc=1) |
| M3 | `os.system("gh pr list --state open")` | CAUGHT (rc=1) |
| M4 | `subprocess.run(["herdr","agent","list"])` | CAUGHT (rc=1) |

**4 of 4.** Baseline exits 0; every mutant exits 1.

## Tasks

- [x] Reproduce the reported failure, or establish it does not reproduce
- [x] Determine whether the control reads live issue state
- [x] Check the three siblings #2076 left unchecked
- [x] Find the mechanism that actually produces the quoted output
- [x] Add a guard holding the hermeticity property
- [x] Prove the guard bites: 4 mutations, all caught
- [x] Wire into `run` and `.PHONY`
- [x] Leave `dispatch_open_pr_control.py` byte-identical

## Context sync

- [x] Yes — CHG-1980 (`dispatch-skips-issues-with-an-open-pr`) is the change that
      introduced this control; the distinction between "a control failed" and "a
      control regressed to a live fixture" belongs beside it, since #2076 read
      one as the other.

## Notes

No existing document describes the dispatch controls' fixture strategy. This one
now does, and the three findings above are what it is for.

`dispatch_open_pr_control.py` is **not modified** — the finding is that it needed
no change. The only edit to a pre-existing file is three lines in
`tests/unit/Makefile` wiring the new guard into `run` and `.PHONY`.

## See Also

- [[docs/changes/CHG-1980-dispatch-skips-issues-with-an-open-pr.md|CHG-1980 — the guard this control pins]]
- [[docs/changes/INDEX|Change Records]]
- [[HOME|Back to Home]]