---
type: change
status: archived
area: project
tags: [chg, bighit,attribution]
created: |
---

# CHG-1537-bighit-attribution

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

Re-checking §3.3 ("Big hit") of the coverage audit against the reference turned up two things, and
they are different in kind — filed as #1537, with the two documentation corrections landed here
because both would otherwise send an implementer to the wrong place.

1. **The counters pulse is genuinely unwired.** The reference pulses the hand-text area's
   `handname` at `0.2` and its `chip_total` at `0.5` when either changes (`common_events.lua:548-556`)
   and plays `chips2` with a `chip_UI:juice_up()` for the chip popup (`:58-62`). On `main` the
   sidebar draws those values (`src/ui/sidebar.c:320-324`) with no pulse anywhere in the path, and
   `src/audio_api.h` has no `chips2`. #1537 carries the port sites and the mechanisms to reuse
   (the joker `pulse_timer` idiom; #1485 as the precedent for adding a numbered SFX variant).
2. **The "blind sprite `juice_up(0.05, 0.02)`" is not a big-hit effect.** The citation
   (`game.lua:2516`) is real, but it sits inside
   `if G.GAME.blind and G.boss_throw_hand and self.STATE == SELECTING_HAND` (`game.lua:2495-2517`) —
   the pre-play warning that the boss will reject the hand being *highlighted*, armed by
   `CardArea:parse_highlighted()` → `G.GAME.blind:debuff_hand(...)` (`cardarea.lua:162-171`). The
   port has no such warning path at all: it decides the boss's verdict at score time
   (`src/events_score.c:1083`, via `boss_triggered`), which is a behavioural difference from the
   reference rather than a missing animation.

The attribution error is mine, from #1478: the citation was carried from the audit into
`docs/animation-requirements.md` row 3 without reading the surrounding `if`.

## What landed

| file | change |
|------|--------|
| `docs/animation-requirements.md` | row 3 no longer claims the blind-sprite juice; it names the counters pulse as unwired (#1537) and points at a new dated correction note below the table that states where the juice actually belongs, with the reference lines |
| `docs/design/animation-coverage-2026-09-15.md` | the §3.3 row keeps its original text and gains a dated `Corrected 2026-09-17 (#1537)` marker, because that file is a *record* of the 2026-09-15 audit — rewriting it silently would hide the error rather than retire it |

## What this does not do

- It does not implement either item; #1537 asks for the split (the pulse with the text-effect work,
  the boss warning as its own issue) since the second is behaviour, not just animation.
- It does not change any code, and it does not touch the audit's *findings* beyond the one row:
  the ranked shortfall (#1486, #1485, #1481) was correct.

## Gate

`PSP_LATRO_SKIP_CPPCHECK=1` — documentation only, no `.c`/`.h` file touched; the clean build, host
suites and memory budget still run. Merged while CI is account-blocked (#1527): the local gate plus
the verification of `main`'s tip (`PRE_MERGE3_RC=0`, golden sweep 8/8) is the evidence, and the
post-merge `ci.yml` run on `main` remains deferred to #1527.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
