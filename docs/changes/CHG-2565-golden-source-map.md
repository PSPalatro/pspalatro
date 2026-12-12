---
type: doc
status: done
area: project
tags: [goldens, tooling, tests]
---

# CHG-2565-golden-source-map

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

`tests/integration/golden/golden.json` declares, per screen, the files whose change moves that
screen's frame, and `scripts/golden-fast.sh` derives a run's scope from it. Only half a rule was
enforced: a *declared* name must resolve, but nothing said which files must *be* declared. Measured
on `github/main` (42f62f64): 187 `src/**/*.[ch]` files, 22 declared, no shared-infra list in the
map at all, and **38 `.c` plus 18 `.h` files pulled in by a declared source and owned by nobody** —
including `src/ui/panel.c`, `src/hand_layout.c` and `src/game.c`.

The first count taken for this record was 47 `.c` plus 13 `.h`, and it was wrong in a way worth
recording: the closure scanned `strip_comments_and_strings()` output, which blanks every string
literal, so `#include "hand_layout.h"` reached it as `#include ""` and the *header half of the rule
matched nothing at all*. The `.c` half was unaffected, which is why the hole looked like a tally and
was in fact a dead branch. Review caught it; the guard now scans the raw text for includes and the
resolved path against `src/` as well as the includer's directory.

#2562 measured the consequence: that branch moved `pause` (5,116 px over tolerance) and
`deck_info` (1,819 px), and the scoped comparison skipped both — neither declares any of the three
files, and neither is in the compare path's core set (`menu`, `ingame`, `shop`, `blinds`,
`cashout`). The core set masks the holes that sit inside it, which is why the exposed cases are the
rest. The branch escaped only because adding an uncommitted header tripped `golden-fast.sh`'s
"untracked src file — FULL sweep" backstop: luck, not design, and the same tree compared five
screens once that header was committed.

The README also named six shared-infra files while the script carried four
(`src/draw_stage_bg.c` and `src/bg_tune.c` were prose only), so a change to the stage background
swept nothing.

## Approach

- **The shared list is map data.** `shared_infra` moves into `golden.json` — one definition, read
  by both `golden-fast.sh` (which used to carry its own bash array) and the check. It holds the four
  `.c` files, the two the README claimed but the script lacked, the headers that carry the frame
  constants (`colors.h`, `draw_api.h`) and the screen router's API (`ui/ui_screen.h`,
  `ui/ui_screens.h`), and every file whose owners would be most of the record — a file declared for
  15+ of 25 screens is shared infra by another name, and one word beats twenty rows at the same cost.
- **The guard is a closure, not a hand-list.** A `src/` file is a frame source if a *declared*
  source reaches it: a `.c` whose top-level functions a declared source calls, or a `.h` a declared
  source includes. One hop, deliberately — two would pull in the tree through `global.h`. The check
  fails on anything in the closure that is in no bucket and names the declared source that reached
  it, so closing the gap is a data edit.
- **The classification is derived from the caller evidence**, not from taste: a flagged `.c` is
  declared for every screen that declares one of its callers, and `--propose` prints exactly that
  list. Over-declaring is the safe direction the ticket sanctions — a false positive costs a
  comparison, never a record.
- **`no_frame` is a claim the source refutes.** A file listed there must reference no draw symbol
  and write no card transform (`WRITES_FRAME_RE`). The regexes narrow the claim; they do not prove
  it — `hand_layout.c` writes nothing and calls no draw symbol, so it would pass them while being
  exactly the file the list must not hold. What the regex cannot decide stays a judgement recorded
  in the data, where a reader can see it.
- **`--propose` is the generator.** The check's own evidence function prints the classification, so
  the data was produced by the guard rather than typed beside it, and the next person gets the same
  answer.

## Tasks

- [x] `shared_infra` and `no_frame` in `golden.json`, each with a note saying what it means
- [x] `golden-fast.sh` reads `shared_infra` from the map; an absent list exempts nothing (and is a
      note, not a failure)
- [x] The closure rule and its failure message in `check_golden_fixtures.py`, wired into check 6
- [x] `--propose`: the classification the closure asks for, with each file's callers' screens
- [x] The three known holes filled, plus the 48 other files the closure found (22 declared on
      `github/main` → 70: 58 `.c` + 12 `.h`)
- [x] `no_frame` policed against the source (draw symbols and transform writes)
- [x] The README's map section: the closure rule, the one definition, the six-vs-four correction
- [x] Selftest: a record missing a file from its map fails and names it

## Verification

- [x] `python3 tests/unit/check_golden_fixtures.py` — green on the real record: `ok frame-source
      closure: every file a declared source reaches is owned (30 shared-infra, 9 no-frame)`
- [x] `bash tests/unit/check_golden_fixtures_selftest.sh` — **71 passed, 0 failed**, four of them
      new: a map with a hole fails, it names the hole and the declared source that reached it, the
      committed map passes, and the closure line reports the buckets
- [x] `make -C tests/unit check-check-family` / `check-golden-gate-selftest` / `check_golden_json_style.sh`
      — OK / 59 passed 0 failed / OK, after fixing the three failures this change first caused (see
      Notes)
- [x] The derived scope, measured with the compare path's own set logic: a diff touching
      `src/hand_layout.c` names **10 screens** (core five + `runinfo`, `booster`, `booster_hand`,
      `pause`, `deck_info`) where it named five; `src/ui/panel.c` names 8; `src/game.c` names 10
- [x] `make -C tests/unit run` — exit 0
- [ ] `make pre-merge-check` — the full gate, on the final tree

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — `tests/integration/golden/README.md`'s map section

## Notes

- **Three checks failed on the first cut, and one failure was a design correction.** `golden-fast.sh`
  originally *refused* to run when the record carried no `shared_infra` list, which broke
  `check-check-family`'s clean-checkout control; an absent list must instead mean *nothing is exempt*
  — the strict direction — so it is a note now, and the read moved after the docs-only early exit,
  which needs no scope. `golden.json` is written by the harness (`json.dump(..., indent=2,
  ensure_ascii=False)` + newline + `clang-format --style=file`), and `check_golden_json_style.sh`
  compares the writer's output byte-for-byte: it caught a re-serialisation of mine that escaped the
  em dashes and used the wrong formatter style.

- **The cost is real and named.** A file declared for nine screens (a fan or row change) runs nine
  comparisons where the core set alone would have run five, and a `shared_infra` change sweeps 25.
  That is the price of not missing a screen, and it is bounded: the alternative — the map as it
  was — silently compared five screens for a change that moved three.
- **What the guard still cannot see.** A file reached only through a function pointer or a data
  table escapes the closure (a screen's paint hook is assigned by pointer, though the builder that
  installs it is called directly and is caught). The rule is a net, not a proof; its failure
  direction is the safe one, and the residual is stated here rather than implied.
