# CHG-2018-chg-record-requires-filled-sections

## What

`scripts/check-chg-record.sh` gains a **structural** rule alongside the two existing
token rules: every section `TEMPLATE.md` requires — `## Context`, `## Approach`,
`## Tasks`, `## Verification` — must hold real content. A section whose body is
empty, or holds only HTML comments, list markers, horizontal rules or fences, now
fails with the section named.

`tests/unit/check_chg_section_selftest.sh` is the control, 7 cases.

## Context

`check-chg-record.sh` spotted an unfilled scaffold only by matching two literal
strings: the scaffold's placeholder id token, and its unfilled-task token. Both are
token checks, so both stop firing the
moment an author rewrites the H1 and the bullets — nothing is left to match. #2018
measured that on `CHG-2009-draw-work-budget.md`: `## Context` held 0 chars and the
gate returned 0, because neither token was present. The gate never referenced
`## Context` or `## Approach` at all, so an agent that ran `chg-new.sh` and then
wrote its own H1 and its own bullets produced a record the gate could not
distinguish from a finished one.

## Approach

Add a **structural** rule beside the two token rules rather than replacing them. For
each section `TEMPLATE.md` requires — `Context`, `Approach`, `Tasks`,
`Verification` — extract the body, strip HTML comments, horizontal rules, fences and
list markers, and require non-whitespace content. A section that is empty, or holds
only `<!-- TODO -->`, or only `-` and `***`, fails with the section named.

It runs inside the existing `SEEN_IDS` loop, which already collects only the records
a branch added or modified, so the rule stays branch-local and historical records do
not make the gate red on main. The two token rules stay: they still catch the literal
output of `chg-new.sh` before anyone edits it, which is the cheaper message.

## Why

The rules as they stood:

```sh
if grep -q "<the scaffold's placeholder id token>" "$file"; then fail ... fi
if grep -q "<the scaffold's unfilled-task token>" "$file"; then fail ... fi
```

(Literal forms elided: a record that quotes them to explain this rule trips its own
token check — which is the rule working, not a loophole.)

Neither is structural. Both stop firing the moment an author rewrites the H1 and the
bullets, because then no token survives to match — and that is not one agent's lapse,
it is what a token check does by construction.

#2018 measured it on `CHG-2009-draw-work-budget.md`: `## Context` was 0 chars and the
gate returned 0, because both tokens were absent. The gate never referenced
`## Context` or `## Approach` at all; there was no section-emptiness logic of any
kind.

## What it found on main, which is the larger result

Re-measured rather than taken on trust, and the scope is bigger than the issue's one
example. Sweeping all 351 records on main with the same extraction the gate uses:

- **10 records** have at least one empty required section
- **22 empty sections** in total — 9 `Approach`, 6 `Context`, 5 `Tasks`, 2 `Verification`
- **the existing token rules catch exactly 1 of the 10**

So nine records on main are unfilled scaffolds that the gate is structurally unable to
see. The worst are not partially written — `CHG-1962-chg-scaffold-residue-sweep.md`
has empty `Context`, `Approach` **and** `Tasks`, and `CHG-1993`, `CHG-1999`,
`CHG-2000` and `CHG-2023` are in the same state.

These are not filled here. They are reported, because filling ten historical records is
its own piece of work and doing it inside a gate change would hide it.

## Why this does not make the gate red on main

`SEEN_IDS` accumulates only the records a branch **added or modified** (the `done`
loop at check-chg-record.sh:230), so a historical empty record only bites when a
branch touches it — which is the right moment to demand it be filled. This is the same
branch-local shape as #1979's duplicate-id check, and for the same reason.

A consequence worth stating plainly: **`main` here is a ref, not a line.** Running the
gate with a base of the local `main` reports every record on main as modified and the
new rule fires on all 22. With `github/main` the diff is empty. That is the repo's
known mainline hazard (see AGENTS.md, `make check-mainline-checkout`), not a defect in
this rule — but it is the first thing to check if the gate suddenly goes red on
unrelated records.

## The seven cases, and what each is for

| case | record | pre-fix gate | fixed gate |
|---|---|---|---|
| 1 | `## Context` with no body at all (the #2018 case) | **passes** | fails |
| 2 | `## Approach` holding only `<!-- TODO -->` | **passes** | fails |
| 3 | `## Tasks` holding only list markers and rules | **passes** | fails |
| 4 | fully filled record | passes | passes |
| 5 | empty section, **no scaffold token anywhere** | **passes** | fails |
| 6 | empty section bounded immediately by the next heading | **passes** | fails |
| 7 | all 351 real records on main | — | 22 empty, pinned |

Case 4 and case 7 are the controls that stop the rule being vacuous. Case 7's count is
pinned at 22 so the sweep is both a control (the rule is not flagging everything) and
a tripwire (a new empty record appears as a changed number).

## Teeth

Run against the pre-fix gate (`db738a09:scripts/check-chg-record.sh`), cases 1, 2, 3, 5
and 6 all **pass records they should refuse** — the gate prints
`✅ change record ok` on a scaffold whose required sections are empty. That is #2018's
hole reproduced in a fixture, not asserted from the issue text.

## Tasks

- [x] Re-measure the claim on `CHG-2009-draw-work-budget.md` rather than trusting it
- [x] Add the structural section check to `check-chg-record.sh`
- [x] Write `tests/unit/check_chg_section_selftest.sh` with a control per rule
- [x] Prove the teeth against the pre-fix gate (`db738a09`)
- [x] Sweep every record on main and pin the count
- [ ] Fill the ten historical records this found — separate issue, deliberately not here

## Verification

`tests/unit/check_chg_section_selftest.sh`, 7 cases, all passing. Driven against the
pre-fix gate it fails cases 1, 2, 3, 5 and 6 — five records with empty required
sections that the old gate certifies as
`✅ change record ok`, which is the hole reproduced rather than asserted.

Case 7 sweeps all 351 records on main through the same extraction: 22 empty required
sections across 10 records, pinned so a future change to that number is deliberate.
Measured counts: 9 `Approach`, 6 `Context`, 5 `Tasks`, 2 `Verification`.

`bash scripts/check-chg-record.sh github/main` on this branch: **exit 0**. With the
local `main` instead it reports all 22, because a stale local ref makes every record
look modified — the repo's known mainline hazard, recorded above so the next person
who hits it does not file it as a defect in this rule.

The pre-existing `check_chg_scaffold_selftest.sh` was re-run and its scaffold cases
still pass; the new rule is additive and does not change what that test drives.

## One ordering bug found by writing the cases

Stripping list markers before horizontal rules turns the line `***` into `**`, which
no longer matches the rule pattern, so a section holding only rules read as content
and case 3 passed when it should have failed. Rules and fences are now removed
**first**. Caught by case 3 rather than shipped.

## What this does not do

It does not check prose quality, and it does not require a section to *exist*. A record
with no `## Verification` heading at all passes — 289 of the required headings are
absent across main, and requiring them would be a much larger corpus migration. It
checks the sections that are there.

It also does not retire the two token rules. They still catch the literal scaffold
output of `chg-new.sh` before anyone edits it, which is the cheaper message.
