# CHG-1754-blind-overlap

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1754: blind cards had text colliding with widgets — Big Blind's
`Reward: $4` over the red `Select` button, `Extra large blind` across the
boss chip sprite — per pixel refs against the committed golden.

## Verdict

NOT_REPRODUCIBLE on current main. No code changed.

## Evidence

- Re-verified against the current golden (`d9c928…`, re-recorded by #1761
  with the bottom rail on-canvas): vision read of all three cards shows
  no shared pixels between text and widgets — Small's reward sits above
  its red Skip with a gap; Big's greyed reward sits above grey `or` (no
  red button in its state); The Wall's title/chip/description/`Reward: $6`
  stack cleanly; the SELECT/SKIP bottom rail sits below the cards,
  touching nothing.
- The issue's pixel refs (overlap at y≈200–210) describe captures
  superseded twice over (#1674, then #1761) — not the current golden.
- Structure: builder rows are disjoint by construction
  (`src/screen/blinds.c`: reward row 140–150, skip row 169–191) and the
  update path never repositions nodes.
- A live gate on the previous golden passed byte-exact (0 pixels over),
  proving the render path deterministic; the current golden carries its
  own lane's byte-exact PASS (#1761).

## Notes

- The environment fought back: shared-runtime stale dumps (#1780), two
  OOM kills, and a missing-`ICON0.PNG` fresh-worktree gotcha (copied from
  `assets/`, untracked). Device-side probes (since reverted) confirmed
  the warp lands at frame ~17, stage stays BLINDS, blinds tree builds and
  the menu tree is destroyed — the render path was never broken.
- Host transition probe (`anim_update` + `game_transition_advance` over
  200 frames) settles MENU→BLINDS at frame ~30; deleted after use, not
  committed — the existing `test_game_state.c` covers the warp contract.
