# Golden audit 2026-09-21 — visual + gate round

Method: committed goldens vs specs and code, pixel-sampled from `.raw`
frames (viewers render PNG transparency as black — sample, don't eyeball),
verified by instrumented RENDER_TEST captures on clean detached worktrees.
Two filed halves were retracted after capture proof; they are recorded below
so nobody re-derives them.

## Per-screen verdicts (10 anchored screens)

- title: LocalThunk logo an orange rect, Playstack fine → #1751, LANDED
  (archive decode of the 1390px source returns NULL; pre-scaled 512x206
  runtime PNG keyed by filename).
- menu: conformant (spec version top-right, button colors match).
- run_setup: Back label into icon → #1753, LANDED (U+2190 drew as 3
  byte-cells in the 1-bit font; ASCII `<` fits).
- blinds: reward/button and name/art collisions → #1754, sibling-owned
  (clear-river-0782, active lease — stepped aside).
- ingame: tooltip-over-hand and deck-clip both claimed → #1756, RETRACTED
  (tooltip region 0px different from golden; deck count has a clean gap;
  flip prototyped, never fired, reverted uncommitted).
- shop: 0/5 ghost clipped → #1755, LANDED (stale direct-drawn copy beside
  live tree labels; deleted). Goldens left for #1747's lane.
- cashout: conformant. credits: conformant (no-dim backdrop noted, not filed —
  reference unverified). runinfo: Back icon → #1753. settings: Button-Pos
  carousel over label → #1752, LANDED (min_w 80→104); tab-collision half
  RETRACTED (tabs pixel-identical).
- pause/booster/game-over/collection: no anchors at all → #1757 tracking.

## Gate + hygiene findings

- `make test` red on main at check-golden-fixtures (blinds + shop pairs);
  shop owned by #1747, blinds second instance noted on #1747's thread.
- ~1500 `-Wmacro-redefined` (COLOR_YELLOW x3, COLOR_DARK_GREY_2 x2) hiding
  real `-Wswitch`/`-Wunused` notes → #1758.

## Retraction log (do not re-file)

- #1756 deck half: antialiased border misread as overlap; 4x zoom + pixel
  scan show a clean gap.
- #1756 tooltip half: downscaled-view misread; native crop + 0px diff prove clear.
- #1752 tabs half: red underline + small type misread at 1x; native crop clean.
- Hand-rolled PNG alpha stats: wrong (filters 3-5 unhandled) — use PIL.
  Committed sidebar PNGs are ~100% opaque, not blank.
- Starvation theory for #1673 (MAX_TEXTURES 96): refuted by 160-slot
  capture matching the golden byte-close; reverted.

## Reusable techniques

- Game debug log in hermetic runs: pre-create
  `build/golden-home/.config/ppsspp/PSP/GAME/PSPalatro/` — ms0 writes land
  there, not in real HOME. Temp `debug_log_event`s (correct `_i` suffixes)
  proved overlay handles valid (#1673) and archive decode NULL (#1751).
- Harness takes `--golden`/`--workdir` FLAGS; env assignments are reset at
  startup (lines 73-78) — inline env silently does nothing.
- Shared `~/.config/.../PSPalatro/debug.log` is last-writer-wins across
  sessions; useless for attribution.
- `make test` reds reproduce on detached `github/main` worktrees; never in
  shared checkouts.

## Same-session wider work (for the record)

Landed 1697 (CI-guard after disable), 1699 by hand from SIGKilled lane
(empty-tree lease commits), 1686 (golden-update deploys up front), 1673
triaged-healed with #1717 theme follow-up, 1624 closed on both landings,
1646 row completed against sibling PR, 1698 duplicate closed, 1674 stood
down as superseded by #1735. Open threads: #1754 (sibling), #1757, #1758.
