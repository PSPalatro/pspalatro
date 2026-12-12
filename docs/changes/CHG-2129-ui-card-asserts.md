---
type: doc
status: done
area: project
tags: [tests, harness, ui]
---

# CHG-2129-ui-card-asserts

## A green that could not be earned, and the gate that stops the next one

| Field | Value |
|-------|-------|
| Created | 2026-10-08 |
| Last updated | 2026-10-08 |
| Owner | build agent |

## Context

`tests/unit/test_ui_card.c` printed 21 `PASS:` lines and asserted nothing. Its
header called it a smoke test — *"verify no crash"* — but `make test` decides a
suite's verdict from its exit code alone, so it printed PASS in the same column as
suites that do assert. The only match for `assert` in the file was the
`#include <assert.h>`.

The proof that this was not a weak test but a green light wired to nothing:
deleting the **entire body** of `ui_draw_card()` — the routine that draws every
card in the game, face-up, face-down, with enhancement, edition and seal layers —
left the suite green. `src/ui/ui_card.c` is the highest-value place for that to
have happened, because every card on screen goes through it.

## Approach

Two separable halves, per the issue.

**Half 1 — make it assert.** The graphics primitives in `test_stubs.c` are weak
no-ops, so "did not crash" was all the old suite could ever have measured.
Recording what was drawn needs strong overrides of those primitives, which is the
same trick `test_card_batch.c` uses for its bind log. The rewrite overrides each
primitive to log its call, and every case asserts on the recorded geometry,
colour and **call order**:

- face-up default: background box and radius, rank offset/size/font role, suit
  letter centred, no outline/overlay on a base card, both layer calls delegated
  with this card's own box
- face-down: card back rather than the face, no rank or suit text, no badge/seal,
  and the two outlines nested — 12×12 outer before 6×6 inner
- selected: gold ring 1px outside the face, 2px thicker, on the untextured path,
  with the unselected card as its own control (no ring at all)
- debuffed: overlay matches the face box and is the **final** draw call, so it
  lands on top; a merely-selected card draws no tint, and vice versa
- every suit, edition, seal and enhancement: colour per suit, edition border
  colour and thickness, the seal/badge argument forwarded, and the stone card's
  `STONE` label in place of a rank and suit
- plus `ui_draw_card_back` / `_placeholder` / `ui_draw_panel` / `_button` /
  `_progress_bar` from the same link set

Order is asserted, not just counts, because a suite that counted calls would pass
on an implementation that drew the layers back-to-front.

`PASS:` is now printed only *after* that case's checks have run, so it cannot be
emitted by a case that asserted nothing — the #2129 convention, kept and bound to
the checks. `main` returns `g_failures ? 1 : 0`, so the exit code is the verdict.

The font handles in the weak stub array are all 0, which would make every
`FONT_ROLE` assertion vacuous (`0 == 0`), so the two roles the card path uses get
distinct handles in `main`. Same for the 9-slice slots: both start absent so the
procedural path is what the cases see unless they say otherwise.

**Half 2 — stop the vacuous green.** A suite that cannot exit non-zero cannot
report coverage. `check_suites_can_fail.sh` reads every `tests/unit/test_*.c` with
a `main` and requires one mechanism that can make the process exit non-zero: a
live `assert()`, a Unity fixture, an explicit `exit()`/`abort()`, or a return whose
expression is not the literal 0.

The escape hatch is a declaration, not a loophole: a file carrying
`SMOKE-ONLY: <what a failure is>` is exempt, and the format requires the text, so
the #2129 file cannot be silenced by writing the bare word on its own line.

## Tasks

- [x] Record draw calls via strong primitive overrides; assert geometry, colour,
      count and order
- [x] `PASS:` only after that case's checks; `main` returns the failure count
- [x] Distinct font/9-slice handles so the FONT_ROLE and texture branches are not
      `0 == 0`
- [x] `check_suites_can_fail.sh` + a 10-case selftest, both wired into `run`
- [x] Sweep the tree for the same shape; fix what is in scope, report the rest

## Verification

- [x] `test_ui_card` green — 401 checks, rc 0
- [x] **Mutation test, the acceptance gate:** `ui_draw_card()`'s body replaced by
      an immediate return → `RC=1` with failures naming the missing face, border,
      badge, seal and label. Restored byte-for-byte → `RC=0`. The binary is deleted
      before each rebuild, because the mutant and the restored file can land on the
      same whole second and `make` then reports the target up to date and the
      "restored" run silently re-runs the mutant binary.
- [x] All 84 built suites run, 0 failed
- [x] `check-suites-can-fail` OK — 84 suites, 1 declared SMOKE-ONLY
- [x] `check-suites-can-fail-selftest` — 10 cases
- [x] **Control:** the gate run against the original `test_ui_card.c` from HEAD
      fails and names the file. A gate that has only ever passed is not a gate.
- [x] `check-doc-index` — 125 documents; `check-test-targets` and its selftest OK

## Context sync

- [x] No — change is internal to tests/ and docs/

## Notes

**The gate was wrong twice before it was right, and the selftest is why that is
knowable.** Its first cut read `main`'s body alone, so the commonest harness in
this tree — a `CHECK` macro *defined above* `main` that does `return 1` — made
three genuinely asserting suites (`test_draw_gameplay`, `test_ingame_screen`,
`test_shop_screen`) read as vacuous. Widening the rule to fix that made it match
`return 0` too, so it then blessed the whole tree including the shape it exists to
reject, and a suite whose *helper* returns a string (`return "Small Blind"`) bought
a clean bill. The expression is now extracted and judged on shape: a non-zero
integer literal, or a token naming a failure count. Two of those three defects were
only visible by running the gate against the tree rather than a fixture.

**The sweep found two more vacuous suites, and they are not the same defect.**

- `test_run_setup_def` — a crash repro for #1515 that printed the tree and
  returned 0. Asserted the two post-conditions that separate "did not crash" from
  "produced a tree": the root is non-NULL, and the walk finds more than the root.
  The node count is a floor, not an equality — the screen legitimately grows rows,
  and a pinned total would turn a layout addition into a red suite nobody can act on.
- `test_blind_select` — **declared SMOKE-ONLY rather than fixed, because it cannot
  be.** All five cases call `ui_blind_select_draw()`, which resolves to the weak
  empty stub in `test_stubs.c`: `src/ui/ui_blind_select.c` was replaced by the
  tree-based `src/screen/blinds.c` (`main.c:79` records the removal), so the symbol
  survives only as a declaration in `ui_screens.h`. The cases printed OK over a
  function whose body is a single `ret`, so not even "does not crash" was under
  test. The real screen is reachable — a probe links `blinds.c` + `ui.c` +
  `sidebar.c` once ~13 more `game_util`/`game_state` symbols are provided
  (`game_util_get_blind_name`, `ui_sort_layer_walk`, `g_scoring_root`, …) — but that
  is its own change, so the suite stays wired with its gap named rather than
  quietly deleted or quietly counted.

**The gate also refuses to bless a tree that has lost `assert()`.** If any CFLAGS
in `tests/unit/Makefile` define `NDEBUG`, `assert()` compiles to nothing and every
suite relying on it has no verdict left. That is a checked precondition, not an
assumption — one CFLAG on a branch would otherwise turn the whole suite set
vacuous and this gate would report OK about it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]