---
type: change
status: archived
area: project
tags: [chg, golden,update,args]
created: |
---

# CHG-1602-golden-update-args

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1602 |

## Context

The previous landing (#1534, `CHG-1534-golden-anchor-ledger.md`) printed a re-record instruction and wrote it into two documents:

    make golden-update GOLDEN_SCREENS="settings:6"

That invocation is a **no-op**. The Makefile's recipe is `bash scripts/golden-update.sh $(GOLDEN_UPDATE_ARGS)`, so a trailing `GOLDEN_SCREENS=` assignment never reaches the script; `SCREENS` stays empty and the script falls back to `GOLDEN_ALL_SCREENS`. Executing the printed instruction produced `=== golden-update [menu] (keeping 3 file(s) as the previous anchor) ===` — the default order, starting at the first screen — and the run was killed before it wrote anything (`git status` on `tests/integration/golden/` clean), so it cost a capture rather than half the goldens.

The command was inherited from #1534's own body, which gave it in the same ignored form, and was never executed before being copied three times. The guard was right; the instruction attached to it was wrong, and it failed *quietly in the wrong direction* — the one shape that costs golden frames.

## Approach

- The ledger line the fixtures checker prints is now **derived from the Makefile**: it reads the variable the `golden-update` recipe forwards (`bash scripts/golden-update.sh $(VAR)`) and builds `make golden-update VAR='--screens "<screen>:<index>"'` from it, naming `VAR` explicitly rather than assuming. If the recipe cannot be read, it prints the direct `bash scripts/golden-update.sh --screens "…"` form instead of guessing a variable that may not be forwarded.
- Both written copies are corrected: the `AGENTS.md` golden bullet and the #1534 record's re-record line, the latter with a note saying what the first form did and that it was caught by executing it.
- The screen list still comes from `GOLDEN_ALL_SCREENS` in the Makefile, and the per-screen index in the printed command is the one the sweep uses, as before.

## Tasks

- [x] Derive the printed re-record command from the Makefile's `golden-update` recipe
- [x] Correct `AGENTS.md` and the `CHG-1534` record
- [x] Prove the printed form selects one screen, by executing it in dry-run
- [ ] Nothing enforces this: a document quoting a command can still be wrong. The cheap discipline — `make -n` the quoted command before landing it — is stated here, not enforced (#1602)

## Verification

- `make -n golden-update GOLDEN_UPDATE_ARGS='--screens "settings:6"'` → `… bash scripts/golden-update.sh --screens "settings:6"` — one screen. For contrast, `make -n golden-update GOLDEN_SCREENS=settings:6` → `… bash scripts/golden-update.sh` with no `--screens`: the form that was printed, and the reason it re-recorded everything.
- `python3 tests/unit/check_golden_fixtures.py` prints the derived form:
  `re-record with `make golden-update GOLDEN_UPDATE_ARGS='--screens "title:4"'`` — naming the oldest anchor rather than a fixed screen.
- The checker's other verdicts are unchanged: rc 0 on the committed fixtures, anchors judged, gate parameters matched.
- The one place a command is *executed* rather than quoted is the re-record this issue's sibling item waits on; that run now carries the corrected invocation, and its log says so before it starts.

## Context sync

- [x] `AGENTS.md` — the golden bullet's re-record command, with the reason a bare `GOLDEN_SCREENS=` is wrong
- [x] `docs/changes/CHG-1534-golden-anchor-ledger.md` — the same correction, with the incident noted
- [x] The checker's own comment explains why the variable is read rather than hardcoded

## Notes

- The class worth remembering: an instruction is part of the guard. `check-golden-fixtures-selftest.sh` proves the *checker's* verdicts bite, and nothing proved the *command* it tells a reader to run — a `make -n` would have. That is the gap #1602 leaves open rather than papering over with a text assertion on my own output.
- The `golden-record` target *does* take `GOLDEN_SCREENS` (`make golden-record GOLDEN_SCREENS="settings:6"`), which is where the wrong form plausibly came from: the internal recorder's variable, not the updater's.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
