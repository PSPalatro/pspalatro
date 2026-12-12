---
type: change
status: archived
area: project
tags: [chg, burst,flow]
created: |
---

# CHG-1509-burst-flow

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1480 landed the per-frame instrument (`frame_end` rows, phase attribution fixed) and
recorded the gap it left open in its own words: the scripted-input driver had been walked
end-to-end, but **no committed script was shown to reach a scoring burst**, so every flow
motion actually lands in was unmeasured. This closes that gap: a case that plays a hand,
plus the first per-frame numbers for the burst — which come out largely *negative*, and
that is the useful part.

## What landed

| piece | why |
|-------|-----|
| `tests/integration/cases/ingame_play_hand.case` | reaches INGAME by input (the #1477 route, so the transition is exercised rather than warped past), waits out the deal, selects cards, plays |
| `[QA_HAND]` marker in `game_move_selected_cards_to_played_cards()` (`src/game.c`) | scoring never moves `sub_stage` — only beating the blind does — so no marker distinguished a scored hand from an idle pick-hand screen. QA-gated (`#ifdef PSP_LATRO_QA_INPUT`), so normal builds are byte-identical |
| `tests/integration/qa_case.sh` excerpt fix | the harness built its excerpt with `grep "\[QA_STAGE\]\|\[QA_SCRIPT\]"`, so **any other marker prefix was invisible to assertions** — the new marker was written to the file and still failed the case |
| `scripts/frame-log-summary.py` | reads `frame_end` rows: per-phase split, worst frames, burst windows. The measurement was previously hand-arithmetic |
| `docs/qa/README.md` §8 | still described the case runner as "Planned" — it has existed for several issues and five sibling cases |

Two traps cost the first attempts, both recorded here because they are properties of the
harness, not of the flow:

- **input is ignored while an automated event runs** (`game_loop.c`: `no_input =
  automated_event_run()`), so presses issued during the deal are logged by the driver and
  then dropped by the handlers. The case waits 900 frames after entering INGAME;
- **selection toggles on CROSS *release***, so a press must be followed by an idle.

## Verification

Two independent runs of the case, hermetic HOME each time, `QA_CASE_NO_KILL=1`:

```
qa_case PASS [ingame_play_hand]: assertions met ([QA_STAGE] 'stage=2 \(INGAME\)')
    + log '\[QA_HAND\] played' + script done.
```

Markers proving the play, from the run's own `qa_markers.log`:

```
[QA_STAGE] stage=2 (INGAME) sub_stage=0 layer=0 prev_stage=1
[QA_HAND] played hand=High card chips=5 mult=1 score=0
```

and the score itself, from the run's `debug.log` (the marker records the play commit,
where the score is not yet computed):

```
f1831 scoring score_start  chips= 5.0 mult=1.0 hand=High card hands_l=3
f1891 scoring card_chips   chips= 5.0
f1933 scoring final_score  chips=15.0 mult=1.0 score=15.0 hand=High card
```

## The burst, measured (and what it does *not* show)

`scripts/frame-log-summary.py` on the kept run (2779 frames, ~46 s of guest time):

| window | frames | total median | p95 | max |
|--------|--------|--------------|-----|-----|
| scoring f1831..f1933 | 103 | **2.527 ms** | 4.184 | 6.654 |
| idle before (f1631..1830) | 200 | 2.592 ms | 4.232 | 5.450 |
| idle after (f1934..2133) | 198 | 2.549 ms | 4.205 | 7.791 |

**The scoring burst is not distinguishable from idle in frame cost on this route.** The
one outlier in the window is frame 1986 at 7.791 ms, of which **6.145 ms is audio** —
a sound, not the animation. Median `draw_us` inside the burst is 1.714 ms against
1.815 ms idle, i.e. the animation added no measurable draw. That is what a host-side
software rasteriser should look like: fill rate is invisible here, so this instrument
caps what it can say about the scoring flow. The measurement is recorded as a baseline
for #1481 knowing its own limit, **not** as a PSP budget (still #1063's hardware run).

Two honest caveats:

- **the burst is not byte-deterministic**: this run scored 15 (chips 15 × mult 1) where the
  exploratory run scored 16, because which cards get selected depends on where the presses
  land relative to the deal. The case asserts *reach* (a hand was played and scored), not a
  fixture — anything asserting a specific hand would flake;
- **the case is manual**, like its five siblings: `qa_case.sh` is not wired into CI, so the
  evidence for it is the two runs above and the documented invocation, not a CI check.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
