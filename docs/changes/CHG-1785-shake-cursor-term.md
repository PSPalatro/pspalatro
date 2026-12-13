# CHG-1785-shake-cursor-term

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1785: the reference shake offsets include a cursor-follow term
(`common_events.lua:1144-1145`) the port drops. Confirm deliberate and
cite from the spec, or substitute PSP-appropriate drift.

## Verdict

DELIBERATE. Docs-only change: decision recorded in spec §5.6, no code
touched.

## Evidence

- Reference term, verified against the local copy:
  `(eased_cursor_pos − room_center)·0.01` — and the eased cursor blends
  toward center as shake_amt → 0, so the term vanishes at rest anyway.
  Maximum effect ≈ ±2.4px x / ±1.4px y at full shake: subtle parallax,
  not structural motion.
- The PSP has no pointer or cursor state; a D-pad-focus substitute would
  invent behaviour the reference never has — the wrong direction for a
  parity-queue item.
- Everything else in the pair is exact (T.r, both sine pairs, decays,
  VIBRATION chain) and `test_shake` is green.
- Spec §5.6 (`docs/animation-requirements.md`) already named the cursor
  term in its formula; added the explicit deliberate-omission bullet
  citing this issue.
