# CHG-1678-progress-colors

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

The blind progress fill (`src/screen/ingame.c:979-986`) steps GREEN → YELLOW → BLUE as the score
approaches the blind target. Two of the three constants are R/B-swapped against the file's own ABGR
convention (`0xAABBGGRR`, low bytes read right-to-left as `#RRGGBB`):

    YELLOW  0xFFFFFF00u -> #00FFFF  cyan     (was)
            0xFF00FFFFu -> #FFFF00  yellow   (now, comment documents #FFFF00)
    BLUE    0xFF0088FFu -> #FF8800  orange   (was)
            0xFFFF8800u -> #0088FF  blue     (now, comment documents #0088FF)
    GREEN   0xFF00FF00u -> #00FF00  green    (unchanged; symmetric, survives either order)

The pattern says how it happened: all three were written reading the literal as RGB. GREEN survives
that misreading by symmetry (`00FF00` reversed is itself); the other two do not. The intended targets
are not guessed — they are the RGB readings of the original literals, and BLUE matches the reference
(`globals.lua`: `BLUE = HEX("009dff")`, a true blue; the port's progression blue → yellow → green
matches the reference HUD).

This is the same defect class as #1687 (`COLOR_BACK_ORANGE`), one lane later — the fix for one
occurrence did not trigger the check §4 of `docs/audit/WIDGETS-1635.md` asks for across the file.

## Approach

Two literals corrected, and all three progress constants given documented `(#RRGGBB)` hexes so the
`check-color-constants` guard (landed in #1687) judges them from here on: 15 → 18 documented colours,
guard green. The guard cannot catch an undocumented transposition — that is exactly what these two
were — so documenting the hex *is* the class fix, not decoration.

Scope note on the issue title ("missing from sidebar"): the bar is drawn center-screen at y=150 during
the scoring display (`ingame.c:945-990`), gated on `hand_score_display.active` and `blind_score > 0`;
the sidebar spec names no progress bar, so center-screen is the port's design, not a misplacement. At
score 0 only the near-transparent background bar (`0x60000000`) draws, which reads as "missing". This
record claims the colours (provable from the file); bar presence during a real scoring pass still wants
a playthrough screenshot and is left as the follow-up.

## Verification

- Arithmetic decode above (script-checked, not eyeballed).
- `check-color-constants`: 18 documented colours pass on this tree.
- PSP `EBOOT.PBP` builds (recipe below) — the constants feed the PSP draw path, so the build is the
  compile check; no golden covers the bar because the RENDER_TEST warp never enters the scoring display
  (score 0 by construction).
- Only user of all three constants is the fill selection at `ingame.c:981-985` — no other screen can
  change colour from this edit.

## Follow-ups

- Playthrough screenshot during scoring to confirm the bar draws and fills (the presence half of #1678).
- The remaining colour-word candidates from the #1635 sweep (names without documented hexes) still need
  the reference to decide prose-vs-value; this guard deliberately does not attempt those.
