---
type: doc
status: done
area: project
tags: [anim, reconciliation, 2255]
---

# Animation clock reconciliation (2026-10-13)

**Current** — Port rows vs reference rows vs unpacked Lua (#2255; #2272–#2276 declared as deviations below).

Compares the port's clock (`docs/design/animation-timing.md`, 39 value-rows) against
the reference clock (`docs/animation-requirements.md`, 92 rows), with every cited
Lua line checked against the unpacked `Balatro V0.11/game.love` — not against the
reference doc's transcription of it. Answers the diagrams README's open question
("whether the two clocks still agree") and closes #2255.

**What this is:** a dated comparison, not a gate. Values are judgement; rows that
disagree become issues, not fixes. It does not prevent drift — re-run it when the
timing spec moves.

## Method

For each port row: the claimed value, the reference row it derives from, the Lua
cite checked against the unpacked source (2–4 decisive lines quoted in the working
notes at `<local>/tmp/clock_audit.md`, not committed). Verdicts:

- **AGREE** — cite checks out against Lua.
- **DEVIATION** — port prose already declares the difference with a reason.
- **PORT-ORIGINAL** — no reference counterpart can exist (PSP chrome, port mechanisms,
  inventory rows). Correctly unverified by construction; recorded, not flagged.
- **FINDING** — claims fidelity (a reference row exists) but Lua disagrees or the
  number is untraceable → filed as an issue.

## Verdicts by section

**§1 Screen transitions (7 rows).** T2 run-start cover: durations AGREE with Lua
(`wipe_off`: `delay(0.3)` hold, alpha 4→0 over 0.3s, linear — `button_callbacks.lua:3072`;
cover built at `:3028` — the `:3004` cite was the `wipe_on` def line, fixed below); cubic-vs-linear curve is a
DEVIATION with a stated reason. T1/T3–T7 (cuts, #439 pane slides, 0.33s panel):
PORT-ORIGINAL — the reference has no transition spec; durations are Issue #439's
by stated provenance.

**§2 Overlays (4 rows + decision note).** All PORT-ORIGINAL (instant container per
commit `6def387`, 0.15s/0.18s #844 mask, own-root screens, instant run setup) —
mechanism claims with C cites, no reference counterpart. The spring-removal note
is consistent with Lua (the reference spring is a card-kick, never overlay alpha).

**§3 Splash (7 rows).** All PORT-ORIGINAL — PSP chrome, no reference counterpart
by construction.

**§4 In-game (11 rows + #1522 note).** AGREE: all four #1522 focus claims
(`cardarea.lua:456` no-highlighted-X-term; `moveable.lua:424` +5% zoom;
`card.lua:4566-4570` highlight-independent focus cue; `card.lua:4375-4381`
mouse-only tilt) and the compose row. DEVIATION: flat fan (G2), focus/selection
lift hierarchy (G3/G4) — both declared with reasons. DEVIATION (declared #2272–#2275, see timing doc rows): #2272 (joker
pulse 0.5s/15%/raw-sinf vs 0.4s/`juice_up(0.7)`=0.28 amp), #2273 (floater
0.3s/18-frame + 0.5s fade vs 0.94s hold/square-decay), #2274 (fly-in
0.4s/60px slide-up vs 0.6s materialize), #2275 (money 0.3s tween vs Lua's
instant-count + 0.7s hold).

**§5 Menu (4 rows).** M1/M2 PORT-ORIGINAL (PSP chrome). DEVIATION (declared #2276): 1.03x is the menu's own value; 1.05x cites the reference +0.05 zoom.

**§6 Easings (6 rows).** Inventory with C cites; the cubic/quad vocabulary is the
port's design language with no reference counterpart — PORT-ORIGINAL, not flagged.
(E5/E6 "Unused" rows: nothing to verify.)

## Cite slips fixed inline (2026-10-13)

- `animation-timing.md` run-start note: wipe cover built at
  `button_callbacks.lua:3028` (was `:3004`, the `wipe_on` def line).
- `animation-requirements.md`: highlight-cap field is `highlighted_limit`
  (`cardarea.lua:18`).

## Findings filed — all declared as deviations above

- #2272 joker pulse · #2273 score floaters · #2274 shop fly-in ·
  #2275 money tween · #2276 menu hover scales

## See Also

- [[docs/design/animation-timing|Animation timing spec]]
- [[docs/animation-requirements|Animation reference spec]]
- [[docs/architecture/diagrams/README|Diagrams map (open questions)]]
- [[HOME|Back to Home]]
