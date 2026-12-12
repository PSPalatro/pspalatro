---
type: change
status: archived
area: project
tags: [chg, text,fit,followups]
created: |
---

# CHG-1646-text-fit-followups

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1646 is the follow-up list from #1636's text-fit audit: the instances whose fix **moves drawn
pixels**, so each needs a golden re-recorded. This record covers **item 1 only** — the blind card's
objective row:

> "the label's box ends at x=73 while the number's box starts at x=66 — the drawn label reaches
> x≈72.5 and the number starts at x≈73.3, so the pair reads **"Score at least300"** in the committed
> `tests/integration/golden/blinds_frame_120.png`"

Read from the committed frame (not from the description): the small blind card draws
"Score at least300" and the big blind card "Score at least450" — a 0.75px gap where the reference
wants a word space.

## Approach

**Draw the label at 0.85, not 1.0 — the card's own label face.** `src/screen/blinds.c` created
`desc0` at 0.85 in the builder and then overrode it to 1.0 at runtime (`ui_update_blind_select`).
Measured against the shipped metrics: at 1.0 "Score at least" is 61px in its 62px slot, so it ends
flush against the number; at 0.85 it is ~52px, which is the gap #1636 tracked. It is also the only
1.0 face on that card — name 0.95, `desc1`/`reward` 0.85, `chips` 0.9, `or`/`skip` 0.75 — so the
change removes an outlier rather than inventing a new rule.

**The number stays where it is, deliberately.** The alternative the issue offers ("move `chips`'
off_x") fails the other constraint in the same sentence — "the number's box has to stay inside the
score box the baked panel draws around it". `docs/design/specs/blind-select.md` puts Zone 4's
scorebox at x=8..92 with the number's slot centred at 80 (28px wide, x=66..94 after #1636 widened it
about that centre), so sliding the number right by the ~3px a 4px gap needs would push a 4-glyph
target such as `2,000` (22.5px) past x=92. Shrinking the label costs nothing the panel depends on
and leaves headroom for longer targets.

Out of scope, deliberately: **item 2** (sidebar value boxes) touches `src/ui/sidebar.c`, which #1494
holds as `in-progress`; **items 3 and 4** (collection names, and honouring `halign`/`valign` for a
node's text) each need their own decision before a pixel moves — a wider cell changes the grid's
5-column stride and `COLLECTION_ITEMS_PER_PAGE`, and honouring `halign` needs an explicit "unset"
representation plus a pass over every screen. #1646 stays open for them.

## Tasks

- [x] Read the committed golden and confirm the abutment as drawn
- [x] Decide which side moves, against the spec's scorebox geometry
- [x] Change the label's face, leave the number alone
- [x] Re-record the `blinds:1` golden and look at the result
- [x] Host suites and the fixture check green

## Verification

- [x] `tests/unit/test_blind_select` — all tests pass
- [x] `tests/unit/test_text_fit` — `OK: text fit — 31 assertions`
- [x] `make golden-update GOLDEN_UPDATE_ARGS='--screens "blinds:1"'` — recorded, then re-captured
      against the anchor just written and kept (the harness reverts a capture that disagrees with
      its own anchor); `golden distinctness OK: 10 screens, 10 distinct frames`
- [x] The new frame **read back and looked at**: "Score at least 300" and "Score at least 450" with a
      visible gap, at the same face as "Reward: $3"; the boss card's "1,200" (which has no label) is
      unchanged
- [x] `tests/unit/check_golden_fixtures.py` — `blinds` sha256 matches its record, anchor `965250bb`
      reachable from the integration line, **0 commits** since its anchor touched its declared
      sources. The two screens it reports as PRESUMED STALE (`runinfo`, `shop`) are pre-existing and
      not this change's
- [x] Full `pre-merge-check.sh`

Found and filed while doing this: **#1686** — `golden-update.sh` checks for the licensed archive in
the *runtime* dir before the step that deploys it there, so a fresh worktree fails twice even after
applying the Makefile's own remedy #1. The workaround used here (a plain `make deploy` first) is in
that issue.

Not claimed: that items 2–4 are done, or that the collected face is the reference's own size — it is
the size the rest of the card's labels use, which is the rule this change applies.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
