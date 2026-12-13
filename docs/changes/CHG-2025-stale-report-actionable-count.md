---
type: fix
status: done
area: project
tags: [goldens, provenance, reporting]
---

# CHG-2025-stale-report-actionable-count

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |

## Context

`check_golden_fixtures.py` reported **9 of 11 screens as PRESUMED STALE**, every line
shaped identically. Filed as #2025 on the reading that four of them (`settings`, `menu`,
`ingame`, `runinfo`) carried no `provenance_waivers` entry and so were unactionable.

That reading was wrong, and reading the mechanism rather than the output is what showed
it. **Check 8** (added by #1997) asks whether the recorded build *could have rendered
these bytes at all* — it needs no runtime and no pixel. For all four it answers `ok`:

```
settings: game_build 965250bb is 1 commit(s) behind 9c1f6237 — the commit that wrote
          these bytes — but nothing that draws this screen landed in between
```

Nothing touching the declared `sources` moved in the window, so the anchor is merely old
and **the pixels are current**. The four were never problems.

## The real defect

The two cases call for **opposite** actions, and the source says so directly:

> re-record the first, and *do not* re-record the second — re-recording it would
> overwrite a correct baseline and destroy the evidence that it was correct.

So a bare `9 of 11` reads as nine problems when the actionable number is **four** — and
re-recording the other five on that reading would have destroyed five good baselines.

A reader cannot tell which is which without knowing check 8 exists and cross-referencing
`provenance_waivers` by hand. I made that misreading myself, which is the evidence for
the defect being real.

## Approach

Carry check 8's verdict onto each screen's own line, and put the split in the summary.

- A stale screen whose name is in `unproven` prints
  `PRESUMED STALE, but check 8 already settled it (pixels honest — do NOT re-record)`
  and suppresses its commit list and re-record command, which would be actively
  misleading advice for it.
- Any other stale screen prints `PRESUMED STALE — needs a re-record` and keeps both.
- The summary gains one line: how many are settled, how many need a runtime.

`unproven` is the list check 8 already builds for its own `WAIVE` report, so this is a
reuse rather than a second computation of the same question.

## Tasks

- [x] Determine what check 8 actually says about the four unbacked screens
- [x] Correct #2025 on the issue, with the check-8 lines as evidence
- [x] Label each stale line with its check-8 verdict
- [x] Suppress the re-record command for a settled screen — it is the wrong advice
- [x] Add the settled/actionable split to the summary
- [x] Run the 67-case selftest

## Verification

| | before | after |
|---|---|---|
| actionable count in the output | not stated | **stated: 4 of 9** |
| a settled screen's line | identical to an actionable one | names its own verdict |
| a settled screen's re-record command | printed | suppressed |
| `check_golden_fixtures.py` | rc=0 | **rc=0** |
| `check_golden_fixtures_selftest.sh` | 67/67 | **67/67** |

Output now reads:

```
booster   3 commit(s) since its anchor touch its declared sources — PRESUMED STALE,
          but check 8 already settled it (pixels honest — do NOT re-record)
settings  4 commit(s) since its anchor touch its declared sources — PRESUMED STALE — needs a re-record
...
NOTE of those 9, check 8 (#1997) already settled 5 as pixels-honest (do NOT re-record)
and 4 still need a re-record.
```

## Notes

The mutation here is not a code mutation but a reader: a person acting on the old output
would re-record five correct baselines. That is why the suppressed re-record command
matters more than the label — the old line told them to do the destructive thing, in
plain text, with a copy-pasteable command.

#2025 stays open: the four genuinely-unactionable screens still need a determination
(which needs a deployed runtime), and this only made the report honest about which is
which.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]