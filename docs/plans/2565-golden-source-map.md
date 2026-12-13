# Plan: #2565 — the golden source map is complete, and the check says when it is not

**Current** — the plan being implemented for #2565; once merged it is the record of the decision.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2565
**Parent:** #2555 (goldens and the five acceptance checks)

## Goal

`tests/integration/golden/golden.json` declares, per screen, the files whose change moves that
screen's frame. `scripts/golden-fast.sh` derives a run's scope from it. The map has holes and
nothing says so, so a derived scope is unsound and the safe behaviour is to re-record every screen.

Measured on `github/main` (42f62f64) with the prototype in this plan's Notes:

| | count |
|---|---|
| `src/**/*.[ch]` in the tree | 187 (117 `.c`, 70 `.h`) |
| declared by at least one screen | 22 |
| on the shared-infra deny-list (`golden-fast.sh`) | 4 |
| **pulled in by a declared source, owned by nobody** | **47 `.c` + 13 `.h`** |

And it is not theoretical: #2562's gate compared `menu blinds ingame shop cashout` and skipped
`pause` and `deck_info`, both of which that branch moved by 5,116 and 1,819 px. The core-set
backstop masks the holes that sit inside those five screens; the exposed cases are the rest.

## Approach

**One definition, computed closure, mechanical classification.**

1. **The shared-infra list moves into `golden.json`** (`shared_infra`), because it is map data and
   two tools already read the file. `golden-fast.sh` reads it instead of its own bash array, and
   the README's prose points at it rather than restating it. A file in this list means *every*
   screen can move, so a run sweeps all 25 — the list grows to the headers that carry frame
   constants (`colors.h`, `draw_api.h`, …) and stays short.
2. **The guard is a closure, not a hand-list.** A `src/` file is a frame source if a declared
   source reaches it: for a `.c`, one of its top-level functions is referenced by a declared
   source; for a `.h`, a declared source `#include`s it. The check fails on any file in that
   closure that is neither declared by a screen nor on `shared_infra`, and it **names the file and
   the declared source that pulled it in** — the evidence, so the fix is a one-line data edit
   rather than an investigation. Files nothing declared reaches are exempt by construction, which
   is what keeps this from demanding a 187-entry ledger.
3. **The classification is derived from the caller evidence**, not from taste: a flagged `.c` is
   declared for every screen that declares one of its callers (`util_boss.c` is used by
   `screen/ingame.c`, so it belongs to the screens that own `ingame.c`). Over-declaring is safe by
   the ticket's own terms — a false positive costs a comparison, never a record — so the default
   is to declare, and only a file that can move *every* screen goes on `shared_infra`.
4. **The three known holes are filled first** (`panel.c` → ingame/shop/cashout, `hand_layout.c` →
   the hand screens, `game.c` → the screens whose rows it positions), because they are the ones
   with a measured miss behind them.

## The judgement call — how far the guard reaches

The guard's reach is its closure rule, and the rule is a *net*, not a proof: a file reached only
through a function pointer or a table escapes it (a screen's paint hook is assigned by pointer,
though the builder that installs it is called directly and is caught). Two alternatives were
rejected: **every `src/` file must be classified** (187 entries, most of them unverifiable
judgements, and the ticket's own terms make over-declaring the safe direction), and **a grep for
draw calls** (it misses `hand_layout.c`, a pure-geometry file that is one of the three known
holes). The closure is the only rule that catches the measured cases without inventing a
classification for code no screen reaches.

## Verification

- `python3 tests/unit/check_golden_fixtures.py` — green, and its **selftest**
  (`tests/unit/check_golden_fixtures_selftest.sh`) gains a case where a declared source reaches an
  unowned file: the check must fail and name it.
- `bash scripts/golden-fast.sh --print-only --base <the commit before this branch>` — the derived
  set now names the screens the three filled holes belong to (the ticket's acceptance criterion:
  a diff touching `hand_layout.c` names the hand screens, the booster's included).
- `make pre-merge-check` — the full gate, exit 0 on the final tree.

## Out of scope

- **Scoping the record path** (#2566) and the number-change case (#2567) — both blocked by this.
- **The steering text** (#2568) and the new-file backstop (#2569).
- **Making the derived scope a proof.** A map can say a screen *may* move; only a runtime says it
  did. This ticket makes the map complete enough that the compare path stops missing screens it
  can see, and names what it still cannot.

## See Also

- [[docs/design/specs/panel|Panel build contract]] · the golden README
  (`tests/integration/golden/README.md`) owns the map's prose

## Notes

The counts above come from a read-only prototype run against `github/main` (42f62f64): it walks
`src/**/*.[ch]`, takes each `.c`'s top-level definitions as "what the file offers", and asks
whether any *declared* source references one of them (for `.h`, whether a declared source
`#include`s it). The 47 and 13 are the closure minus the declared set and the deny-list; the
classification of each is then derived from which declared file pulled it in, which is why the fix
is a data edit rather than an investigation per file.

