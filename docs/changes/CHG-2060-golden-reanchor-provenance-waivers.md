---
type: fix
status: done
area: project
tags: [goldens, provenance]
---

# CHG-2060-golden-reanchor-provenance-waivers

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`tests/integration/golden/golden.json` carried **five** `provenance_waivers` entries
(#1997), each naming a screen whose pixels were believed correct and whose `game_build`
label was known wrong: `blinds`, `booster`, `cashout`, `run_setup`, `shop`.

Each entry's own text said how to settle it, and all five said the same wrong thing:

> Deferred: re-recording needs a deployed runtime.

Check 8 asks whether the recorded build **could have produced the committed bytes**, and
its failure message for the mislabelled shape names two remedies (#1997's wording):

> Fix the LABEL (re-record, or set game_build to the build that actually drew it);
> do not just re-record

The second remedy needs **no runtime at all**. Each entry also named the commit that
wrote its own bytes — the waiver text is a description of a mislabelling whose correct
anchor is already written down in the entry.

So the five sat waived indefinitely behind a dependency they did not have, and a waived
screen is not a passing golden: check 8 counts them and says so on every run.

## Approach

Re-anchor, per screen, at the commit that last wrote that screen's `.raw`:

| screen | old `game_build` | new `game_build` | commit that wrote the bytes |
|---|---|---|---|
| `blinds` | `v0.14.2-1365-gc09e6f39` | `v0.14.2-1404-g0a276c37` | `0a276c37` |
| `booster` | `v0.14.2-1303-gf8f93c59` | `v0.14.2-1345-gb33567d8` | `b33567d8` |
| `cashout` | `v0.14.2-1410-g7739e6be` | `v0.14.2-1416-gfaaa984d` | `faaa984d` |
| `run_setup` | `v0.14.2-1051-g1153c1d2` | `v0.14.2-989-g4e9d8010` | `4e9d8010` |
| `shop` | `v0.14.2-1356-g38800406` | `v0.14.2-1361-gc5d20c1b` | `c5d20c1b` |

Then `provenance_waivers` goes to `{}` and its note is rewritten to record that the empty
object was reached by re-anchoring, so the next reader does not re-derive the same dead end.

**Not one `.raw` or `.png` was touched.** No pixel changed and no capture ran. This is
the whole point: re-recording these five would have overwritten five correct baselines.

`run_setup` is the interesting one — it was the only screen whose anchor was **not an
ancestor** of its own bytes' commit (the #1719 clobbered-record shape, a later merge
overwrote the record half). Its remedy was the *hardest* of the five by the issue's own
account ("the record half needs restoring from the re-record"). It is also the easiest:
the commit that wrote the bytes is `4e9d8010`, and anchoring there satisfies the same
predicate every other screen now satisfies. The clobber was in the *label*, which is the
only thing being replaced.

## Tasks

- [x] Read what check 8 asks and what remedies it names (#1997)
- [x] Name each waived screen's bytes-writing commit (`git log -1 -- <screen>_frame_120.raw`)
- [x] Confirm each is an ancestor of `github/main` and derive its `git describe` string
- [x] Re-anchor all five `game_build` strings; touch no pixel data
- [x] Empty `provenance_waivers`; rewrite the note to record the re-anchor route
- [x] `check_golden_fixtures.py` rc=0, with check 8 `ok` on all 11 screens and no `WAIVE`

## Verification

| | before | after |
|---|---|---|
| `provenance_waivers` entries | 5 | **0** |
| check 8 verdicts | 5 `WAIVE` + 6 `ok` | **11 `ok`** |
| screens whose record could not have produced their bytes | 5 | **0** |
| `.raw` / `.png` files changed | — | **none** |
| `check_golden_fixtures.py` | rc=0 (waived) | **rc=0 (proven)** |

Every re-anchored screen now prints the strongest form of the honest pass — the anchor
*is* the commit that wrote the bytes:

```
ok   blinds: game_build 0a276c37 is 0 commit(s) behind 0a276c37 — the commit that wrote
these bytes — but nothing that draws this screen changed in between, so the recorded
build could have produced these pixels
```

## Notes

**The drift report now names all nine stale screens as needing a re-record.** Before this
change, five of them carried check 8's settled verdict and were labelled
`pixels honest — do NOT re-record` (#2025). That label was *earned by the waiver*: it is
`unproven`, the list check 8 builds when it defers. Re-anchoring empties the waiver, so
the screen leaves `unproven` and its drift line reverts to the plain
`needs a re-record` (#1600's default).

That is the correct direction, not a regression, and the distinction matters:

- **check 8** compares the anchor to *the commit that wrote the bytes*. It now answers
  `ok` for all eleven, which is the claim this issue set out to establish.
- **check 6** compares the anchor to *`github/main`* and asks what has touched the screen
  since. For these five that is now a real and growing list — `2373cdbb` and `faaa984d`
  both moved `src/ui/sidebar.c`, which four of the five declare as a source.

So the five carry an honest, current anchor **and** a genuine, unanswered drift question.
They need a re-record eventually. What they no longer need is the waiver, and re-recording
them is no longer *forbidden* — it is merely pending a runtime, which is exactly where
#2060's Group A and #1063 sit.

`#2025`'s suppression is keyed on `unproven`, so it stays correct: it suppresses for
whatever check 8 has not proven, which is now nothing.

Group A (`settings`, `ingame`, `runinfo`) is untouched and still needs a re-record. The
issue sequences it with #1063, which owns deployed-runtime work; a runtime **is** present
on this machine (`~/.config/ppsspp/PSP/GAME/PSPalatroBGTest`), so that half is a
capture job, not a blocked one.

## Context sync

- [x] No — change is internal, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]