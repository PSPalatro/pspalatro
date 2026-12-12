# CHG-1912-golden-anchor-merge-candidate

## The problem

`tests/unit/check_golden_fixtures.py` required every golden's anchor to be an
**ancestor of the integration ref** (`github/main`).

A golden re-recorded on a feature branch names a commit that is an ancestor of
`HEAD` but not yet of `github/main`. It becomes an ancestor of main only *after*
the merge — and a commit cannot name itself, because recording the anchor changes
the commit that contains the record. So the gate was:

- **red** for a correct change, before the merge;
- **green** only once the merge had already happened.

The gate could not be satisfied by the work it was gating. `make pre-merge-check`
was unsatisfiable on a feature branch by construction.

## The fix

A new `--merge-candidate` argument names the commit under test. An anchor that is
not on the integration line is still **accepted** if it is an ancestor of the merge
candidate, and still **fails** if it is on neither. Without the argument the strict
rule stands unchanged, so the relaxation is opt-in.

`make check-golden-fixtures` passes `--merge-candidate $(or $(MERGE_CANDIDATE),HEAD)`,
which is what makes `make test` — and therefore `make pre-merge-check` — satisfiable
on a branch.

An unresolvable `--merge-candidate` is a **failure**, not a pass. If it were
accepted as given, every anchor would look like it was on the line under test and
the gate would pass on anything.

## What did not change

The #1252/#1339 case is the reason the check exists: a golden recorded on a line the
repo does not build from. That still fails, with or without `--merge-candidate`, and
the message now names both lines it checked.

## Proof

`tests/unit/check_golden_fixtures_selftest.sh` gains 4 cases over synthetic repos,
plus 2 asserting that the commit used to test the rejection genuinely sits on
neither line (a child of the line under test, so reachable by neither):

1. an anchor on the line under test is accepted — the #1912 case;
2. an anchor on **neither** line still fails, and the message names both lines;
3. the same branch anchor still **fails without** `--merge-candidate`, which is what
   makes the relaxation opt-in rather than a silent loosening;
4. an unresolvable `--merge-candidate` fails rather than accepting everything.

56 checks pass, up from 47.

### The tests bite

Two mutations, both caught:

- flag accepted then ignored → case 1 fails (expected 0, got 1);
- **named merge candidate accepts any existing anchor** → case 2 fails
  (expected 1, got 0) and the message check fails with it.

The second is the dangerous one: it is precisely the silent weakening this change
must not introduce, and it is the one the teeth case exists to catch.
