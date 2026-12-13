# CHG-2114-feature-parity-save-version

**The parity table advertised a save version the code had moved past — and a check now catches the class**

**Issue:** #2114 · **Status:** complete · **Date:** 2026-10-03

## What was wrong

`docs/feature-parity.md:44` stated `SAVE_VERSION 13, min 8 (game_types.h:1546)`. The code said 14 at `:1610`.
Both halves were stale: the number, and the line it cited — `:1546` holds `// gate on clearing a stake on
any deck).`, a comment about stakes rather than the declaration.

That mattered more than a wrong line number. `SAVE_VERSION` gates save-file compatibility, and
`game_types.h:1602-1609` documents the v13→v14 change in prose, so a reader asking "can this build load
my save?" was reading a number the code had abandoned.

## Why no existing rule caught it

Every rule in `check-doc-index.py` passed. The path resolved, the line was inside the file, the document
was indexed and marked. None of them could see the sentence was **false**, because a bound check asks
"is this line in range?" and this defect is "is this line what the document says it is?"

## The fix

**Corrected facts** — `feature-parity.md`: `SAVE_VERSION 14, min 8 (game_types.h:1610)`.

**A second instance of the same class, unreported by the issue and found by the new check:**
`docs/ARCHITECTURE.md` quoted `#define SAVE_VERSION 6` in its SaveData block, and cited
`struct SaveData` at `game_types.h, 1129-1162` — the struct is at `1639-1691`. Both corrected.

**The class, closed** — new rule 9 in `scripts/check-doc-index.py`: a version constant a document
*states* must equal the `#define` it names. Narrow on purpose — it fires only on the explicit
`NAME <number>` spelling, so prose that merely mentions a constant is left alone.

## The check that could not see the defect

The first version of the rule required backticks, and **passed the file the issue is about**: the parity
table writes `SAVE_VERSION 13` bare in a table cell. It was fixed to make the backticks optional, and
that is recorded here because a rule that cannot see its own motivating defect is worse than no rule —
it reports the class closed while the instance is live.

## Verification

Three selftest cases drive it against throwaway corpora, never this tree:

| case | expected |
|---|---|
| document quotes `SAVE_VERSION 13`, header defines 14 | **fails** — the defect |
| same cell quoting 14 | passes — so 40 is the defect, not the spelling |
| prose mentioning `SAVE_VERSION` with no number | passes — the rule stays narrow |

`check_doc_index_selftest.sh`: 43 cases, each rule biting, clean corpus passing.
`check-doc-index.py` on the real corpus: 125 documents reachable, clean.

## Rescue provenance

This record's work reached `main` from `rescue/2114-feature-parity-wip`
(`b6b588ebc2`, 2026-10-03). Its commit message is the only record of where the work came
from, so it is preserved here before the branch is pruned (#2450).

```
PRESERVATION COMMIT — NOT FOR MERGE AS-IS

WIP rescued from d3's worktree after all agent sessions were closed on 2026-10-03.
The work for #2114 was uncommitted in a disposable worktree with no commit and no
remote: nothing but this disk held it. Copy-only; the fast pre-commit lane was NOT
run to green, because it is not the deliverable here.

Disposition: this belongs to d3. Restore it by checking this branch out in
<local>/.herdr/worktrees/PSP-latro-1/<agent>, or by cherry-picking it onto a fresh cut from github/main and finishing
it properly (gate, record, PR). If #2114 is closed instead, delete this branch
rather than land it.
```

Rescued from agent <agent>'s worktree (`<agent>`); uncommitted, with no commit and no
remote. The commit carried this record, its INDEX row, and the doc-index rule with its
selftest — `docs/ARCHITECTURE.md`, `docs/feature-parity.md`,
`scripts/check-doc-index.py`, `tests/unit/check_doc_index_selftest.sh` (6 files,
+148 / −4). No measurement is recorded in the message.

## What remains unpinned

The rule covers `SAVE_VERSION` only. `CONSTANT_SOURCES` is a one-entry map, and adding a constant is
one line — but each addition is a decision about which documents assert which value, not a mechanical
extension. The citation drift the issue also asked about was swept by hand: of 33 `file:line` citations
in the parity table, two were stale (`game_types.h:1546`, `util_boss.c:183`) and the rest resolve to
plausible code. `util_boss.c:183` pointed at a blank line while line 34 of the same document already
cited the same table correctly as `util_boss.c:158-162`; corrected to match. The remainder were not
machine-verified for *meaning* — that would need the semantic check this rule is a first step toward.
