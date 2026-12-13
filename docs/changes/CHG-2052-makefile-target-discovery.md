---
type: doc
status: done
area: test
tags: [makefile, build, collisions, test-discovery]
---

# CHG-2052-makefile-target-discovery

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | <agent> |
## Context

`tests/unit/Makefile` assigned **`TEST_TARGETS` twice**. Adding a host suite meant
appending `$(FOO_TARGET)` to one of those two shared lines, so any two branches adding
suites in the same window collided in that file and nowhere else. Five did on
2026-10-02 — #2037, #2039, #2042, #2044, #2048 — and two of them (#2044, #2048) were
on a second rebase round because of it.

The second assignment is #2017's subject too. #2021 fixed the *symptom* (`make test`
went green) by making `check-color-constants` depend on `all`, but left the duplicate
in place, so the collision source survived a fix that made the build look healthy.

The duplicate was also a **silent-drop hazard, not only a merge hazard**. With two
assignments, which list `all:` expanded depended on assignment order, so a suite could
be skipped rather than run with nothing red — the same shape as the unarmed render slot
in 9d1c4194: structure present, nothing consuming it, no red.

The cost is not only wall-clock. An agent that hits an unexpected conflict mid-task is
the agent that reaches for `git checkout` or `PSP_LATRO_SKIP_FAST`, and both have
destroyed work on this project. #2037's owner was blocked on an approval prompt for a
force-push it should not have needed.

## What changed

**Option 1 from the issue: derive the list instead of typing it.** The list is now
generated from the `*_TARGET` definitions the suites already declare and `include`d at
exactly one place.

- `gen_targets_mk.sh` — new. Reads `^NAME_TARGET = value` definitions, sorts them, and
  writes `TEST_TARGETS = $(AE_TARGET) $(AR_TARGET) …` to `targets.mk`. It refuses to
  write an empty list (exit 2), because an empty `TEST_TARGETS` builds no suite while
  every check stays green.
- `targets.mk` — new, generated, committed. Sorted by **variable** name so the file is
  stable and adding a suite produces a one-line diff rather than a reordering.
- `Makefile` — both `TEST_TARGETS` assignments deleted, replaced by `include targets.mk`
  plus a comment explaining why. A `targets` target regenerates; `check-test-targets`
  now depends on it, so a stale list is caught by the gate rather than quietly omitting
  a suite.
- `check_test_targets.sh` — taught to read the included file. See below; this was the
  load-bearing part.

Adding a suite is now: add its own `*_SRCS`/`*_TARGET` block, run `make targets`. There
is no shared line to collide on.

### Why not a bare `$(wildcard test_*.c)`

It is the obvious version of option 1 and it cannot be used here. `check_test_targets.sh`
exists to catch a suite that is *defined but never wired* (#1310, #1550, #1565), and it
does that by reading the `$(..._TARGET)` references out of the list. A wildcard leaves no
references in it, so the checker sees an empty list. **Measured before choosing:**
wildcarding both assignments produced 92 errors — one per suite — each saying the suite
"is never built and never run". A wildcard also cannot express suite *identity*:
`*_TARGET` is what pairs a suite with its own `*_SRCS` and its own build rule, and all
three of those relationships are checked.

Generating `$(X_TARGET)` references rather than bare binary names keeps every existing
check working unchanged, which is why the generator emits variable references and not
names.

## Verification

**The count, measured on `make check-test-targets`:**

| | suites | rc |
|---|---|---|
| BEFORE (`github/main`, its own file) | **95** | 0 |
| AFTER (this branch) | **95** | 0 |

BEFORE was measured by running the checker against `github/main:tests/unit/Makefile`, not
against a remembered number. An earlier attempt measured 92 on this branch and appeared
to show a drop; the cause was that this branch predated #2037, which added
`test_menu_input_dispatch` on main. After rebasing onto current main the comparison is
like-for-like.

The final numbers are **95 = 95**, not the 93 = 93 first measured, because main gained
suites *twice* while this branch was open — #2048 (`ad7c56f7`) and #2044 (`ebca59c7`).
That is the collision happening live, on the very line this change removes, and it is the
clearest argument for the fix: the shared line went from two assignments to **three** by
the time this branch was rebased the second time. Each rebase required dropping another
stale `TEST_TARGETS` line by hand.

The branch was rebased and **both numbers re-measured on that shared base** every time,
so the comparison stays like-for-like. A before/after pair measured on two different bases
is not evidence, and the earlier 92 reading was exactly that error. The final resolution
also had to keep the suites those PRs added — `test_util_cards` (#2044),
`test_menu_input_dispatch` (#2037) and `test_motion_budget` (#2009) — and the set
comparison above is what confirms it.

**Nothing dropped — set-level, not just equal counts.** Two equal counts can hide a
swap, so the resolved *binary names* were compared as sets:

```
BEFORE (github/main's list, resolved to binary names): 95
AFTER  (all: expands to)                              : 95
set-identical: True        DROPPED: NONE        ADDED: NONE
```

**The full lifecycle, including the case that matters most** — a suite added but the list
not regenerated, which is precisely the silent drop #2052 is about:

| step | result |
|---|---|
| add `ZZZ_SRCS`/`ZZZ_TARGET` + rule, list NOT regenerated | **rc 1** — `ZZZ_SRCS (Makefile:574) builds a suite, but $(ZZZ_TARGET) is not in TEST_TARGETS` |
| run `make targets` | 96 suites, rc 0 |
| remove `ZZZ` | 95 suites, rc 0 |

So the failure mode is loud and points at the fix. It did not go quiet.

**The pre-existing guards still bite after the derivation.** Removing `$(MID_TARGET)`'s
build rule while leaving it wired still fails with the #1565 message and a correct
`Makefile:573` location — the `substr($0, …)` rule-detection path, the `defined before
all:` ordering check, and the reverse check are all unchanged in behaviour.

`make test` is green with 95 suites.

Two defects were introduced and fixed during this work, both worth recording because the
first was silent in the worst way:

1. The generator's first draft used `mapfile`, which **macOS bash 3.2 does not have**. It
   died with `mapfile: command not found`, `targets.mk` was never written, and
   `check-test-targets` reported all 92 suites as unwired. That is the *correct* behaviour
   for a missing list — the gate did its job — but the generator now uses a POSIX read
   loop and prints its own error.
2. Rewriting the checker's multi-file read, I transcribed the build-rule block as
   `substr(s, …)` where `s` is unset at that point (it should be `$0`), which made every
   rule lookup empty and reported all 93 suites as having no build rule. Caught by
   running the checker, not by reading it.

A third, smaller one: awk's `NR` is global across the concatenated files, so pairing it
with `FILENAME` printed `./targets.mk:574` for a block that lives in the Makefile. The
messages now carry `FNR`, so a location is the file and line a reader can open.

## Not done

- **The nine `MENU_*` menu sub-pages from #2022 are untouched** — out of scope, and this
  change adds no suites.
- **`targets.mk` is committed.** That is deliberate: `check-test-targets` depends on
  `make targets`, so a clean checkout can regenerate it, but committing it means a
  reviewer sees the list change in the diff instead of discovering it at build time.
  The alternative — gitignoring it — would make the generated list invisible to review,
  which is the opposite of what this issue is for.
- **Option 2 (a per-target `+=` helper) and option 3 (one include per suite) were not
  needed.** Option 1 removes the shared line entirely, so neither is required, and
  neither would survive the checker constraint above as cleanly.
