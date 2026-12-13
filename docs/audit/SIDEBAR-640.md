---
type: doc
status: done
area: project
tags: [sidebar,640]
---

# Sidebar Spec Audit — #640 (sidebar implementation gaps vs spec)

**Auditor:** ui-developer
**Date:** 2026-08-06
**Issue:** #640 — sidebar: sidebar implementation gaps vs spec across all screens
**Scope:** Spec-vs-implementation audit + fix in one pass (blind select, in-game, shop, cash-out).
**Severity:** **blocking** = spec-mandated element missing / wrong geometry in the shipped texture | **minor** = wrong behavior/data or spec deviation | **cosmetic** = polish/size/spacing

Spec: `docs/design/specs/sidebar.md`. Implementation: `src/ui/sidebar.c` + `src/ui/sidebar.h` + baked texture `assets/svg/sidebar_ingame.svg` → `sidebar_ingame.png` (`TEX_GEN_SIDEBAR`).

---

## Summary

| Area | Blocking | Minor | Cosmetic | Verdict |
|------|:---:|:---:|:---:|---------|
| Baked texture (SVG zones 2-3) | 2 | 0 | 0 | **Fixed** — restored to spec coords |
| Missing X separator glyph | 1 | 0 | 0 | **Fixed** — node added to builder |
| Zone 1 header (in-game/cashout) | 1 | 0 | 0 | **Fixed (minimal)** — blind name + target; badge chrome flagged |
| Runtime colors (chips/mult/money/label) | 0 | 4 | 0 | **Fixed** — spec §4 palette |
| Runtime positions (score, pills, label) | 0 | 3 | 0 | **Fixed** — spec §2/§6 |
| Dead code (ud 16/17/27, dup header) | 0 | 2 | 0 | **Fixed** — removed |
| Zone 4 tile/button geometry | 1 | 0 | 1 | **Flagged** — deliberate dev, kept |
| In-game blind badge chrome | 1 | 0 | 0 | **Flagged** — §3 coords conflict with §2 |
| Colored tile icons (issue body) | 0 | 1 | 0 | **Flagged** — not in spec |
| Fallback overlay table (ids 502-524) | 0 | 1 | 0 | **Flagged** — degraded path only |
| Text double-draw shadow | 0 | 1 | 0 | **Flagged** — framework gap |
| **Total** | **6** | **13** | **1** | |

---

## 1. Baked texture — `assets/svg/sidebar_ingame.svg`

The SVG is the source for the single 126×272 baked sidebar texture shared across all phases (spec §7). It matched the spec exactly at `1fbdd5b`, then drifted in the `7ebb83a` refactor ("Update SVG with 22px badge and 20px pills") and in row-height commits. The design-reference SVGs (`sidebar_blind_select.svg`, `sidebar_shop.svg` — not loaded at runtime) kept spec geometry for zones 2-3, confirming the drift was incidental, not design intent.

| # | Severity | Gap | Fix |
|---|:---:|-----|-----|
| 1 | **blocking** | **Zone 2 scorebox wrong size** — `container_score_badge` at 4,79,118,22 (spec: 4,80,118,18); `capsule_score_value` at 62,79,60,22 (spec: 42,83,80,12); white chip glyph at 110,86 (spec §2: 90,84). | Restored to spec. |
| 2 | **blocking** | **Zone 3 pills wrong size** — 20px pills centred at y=130 (spec: 30px bottom-aligned, y=128-158, 2px margin). | Restored to spec. |
| 3 | cosmetic | Zone 4 rects kept as-implemented (see §5 flag A) — the committed design has 30px tile rows + 44px Run Info button. | None (flagged). |

Verified numerically after `make generate-assets`: all zone 1-3 rects match spec §2 exactly (checker script, PASS).

---

## 2. X separator glyph — missing node (blocking)

The update walk handled `userdata 22` (position x=62,y=134) but **no node was ever created** — the builder never adds the "X" label between the chips and mult pills (spec §2 Zone 3 "Center pillar … X glyph", §6 "(x=62, y=115)"). The baked pillar rect is a plain dark rectangle; the X is runtime text.

- **Fix:** added `ui_label("X", COLOR_WHITE, 0.8f)` (ud 22, FONT_ROLE_SMALL) in the builder; update repositions it to (60,138,6,10) — pillar centre x=63, pill row vertical centre (spec pills y=128-158 → 143).

---

## 3. Zone 1 header — in-game/cashout showed blind-select text (blocking)

Spec §3: blind select = "Choose your / next Blind"; in-game = blind name + target score; §7: "In-game phase: blind badge tree nodes render blind name + score". `blind-select.md` and `cashout.md` both document userdata 3/4 as blind name / score.

**Before:** in-game AND cashout rendered "Choose your / next blind" (the blind-select phrase) — wrong during an active run. The `show_blind_badge` flag was a no-op: both branches of the builder produced identical static "Choose your/next blind" text (ud 3/4 vs dead ud 16/17).

**Fix (minimal):** `ui_update_sidebar_data()` cases 3/4 now swap per stage:
- `GAME_STAGE_BLINDS` → "Choose your" / "next Blind" (white, LARGE font)
- `GAME_STAGE_INGAME` (incl. cashout = `INGAME_WON` substage) → blind name (`game_util_get_blind_name` / boss name for boss) + "Score at least N" with the target in `#F24444` (spec §3 target color). Target computed by a new `sidebar_blind_target_score()` — a duplicate of blinds.c's static `blind_chip_target()` (the original is file-scoped; kept in sync deliberately).

**Flagged (needs product decision):** the full §3 badge chrome — `#0055D4` badge bg (4,66,122,88), `#111111` objectives box (8,86,118,110), `chip_small_blind_blue` icon, "Reward:" line — was **not** built: §3's badge coordinates (y=66-154) overlap zones 2-3 and cannot coexist with the spec's own zone table. A 2-line text badge was implemented instead; a full badge needs a geometry decision (recommend: badge in zone 1 y=8-58, name + "Score at least N" + reward, target red bold).

---

## 4. Runtime text colors — spec §4 palette (minor)

| Element | Before | Spec | Fixed |
|---------|--------|------|-------|
| "Round score" label (ud 6) | white | `#A0A0A0` | `COLOR_SIDEBAR_LABEL` |
| Chips value (ud 7) | white | `#8BE9FD` | `COLOR_SIDEBAR_CHIPS_TEXT` |
| Mult value (ud 8) | white | `#FF79C6` | `COLOR_SIDEBAR_MULT_TEXT` |
| Money (ud 11) + shop subtitle | `COLOR_GAME_MONEY` (#F3B958) | `#F3C828` | `COLOR_SIDEBAR_MONEY_TEXT` |

New ABGR constants added to `src/colors.h`. Hands/discards/ante/round values have no spec color → left unchanged (white / gold).

---

## 5. Runtime positions — spec §2/§6 (minor)

| ud | Element | Before | Fixed (spec-derived) |
|----|---------|--------|----------------------|
| 5 | Score value | (73,84) w=20 — capsule-centre of the *old* 42-122 capsule | (100,83) w=18 — right of chip glyph, grows leftward (spec §2: x=100-118 right-aligned; framework centres label text, so true right-align is approximated) |
| 6 | "Round score" | split "Round"(y=82) + "score"(y=90) two nodes | single label (8,84,52,10) matching spec box x=8-60, y=84-94; ud 27 node removed |
| 7/8 | Chips/mult | 1px-wide nodes at (47,132)/(78,132) tuned to the old 20px pills | centred in spec pills (23,137)/(83,137) |

Zone 4 value positions (ud 9-13) were already spec-derived and left untouched.

---

## 6. Dead code removed (minor)

- **ud 16/17**: the `show_blind_badge == 0` header branch — unreachable (all 4 PLAIN hosts pass `show_blind_badge = 1`; shop uses the sign box). Identical text to ud 3/4. Removed builder branch + update cases.
- **ud 27**: second half of the split "score" label. Removed.

---

## 7. Flagged — needs product decision

| # | Severity | Item | Detail |
|---|:---:|------|--------|
| A | **blocking** | **Zone 4 geometry vs spec** | Spec §2: 24px rows @ y=168/197/226, 20px inners, col-1 buttons 38px @ y=168/210. Implementation (deliberate, commits `1c95b12`/`a142775`: "Row 1/3 height increased to 30px … room for title + value"): 30px rows @ y=168/203/233, title labels (Hands/Disc./Ante/Round — **unspecced**), inners 18px @ y=176/205/241, Run Info 44px @168, Options 38px @216. Kept as-implemented (both the shipped SVG and the design-reference SVGs agree). If the spec must win: rows → 24px, titles removed, values centred in 20px inners. |
| B | **blocking** | **In-game blind badge chrome** | See §3 — badge bg/objectives/icon/reward not built; §3 coords conflict with §2 zones. Minimal text badge implemented. |
| C | minor | **Colored tile icons** | Issue body lists "blue hand, red discard, yellow money, orange ante" icons; neither sidebar.md's SVG nor its §4 color table defines them — tiles are grey parent/inner boxes with white values. Needs icon glyph assets + spec colour entries before implementing. |
| D | minor | **Text double-draw shadow** | Spec §1/§7: text shadow `#111111` at [+1,+1]. The framework draws label text single-pass (`graphics_draw_text_center`); `shadow_offset` on nodes is a *box* shadow, not text. Needs a framework change (two-pass text draw). |
| E | minor | **Font sizes** | Spec notation is self-contradictory ("font 11px (`text_size=0.7f` on BODY)"); implementation uses FONT_ROLE_LARGE @ 0.7. No reliable size mapping; left as-is. |
| F | minor | **PICK_HAND hand-type swap** | `case 6` replaces the "Round score" label with live hand info ("Pair Lv1 30+2") during `GAME_SUBSTAGE_INGAME_PICK_HAND`. Unspecced feature, preserved; now replaces the whole label. |
| G | minor | **Options (START) unavailable on cashout** | `game_input_update_pause_trigger()` excludes cashout (`LAYER_CASH_OUT`); Run Info (SELECT) works there (`game_input_update_run_info_trigger()` includes it). Likely intentional (cashout is a brief transition); confirm. |
| H | minor | **ud 2 stake chip** | Unspecced 10×10 blind-coloured marker at (62,84) inside the score capsule (ingame.md calls it "blind info"). Kept. |
| I | minor | **ud 14 hand-level node is dead** | Created with empty text, `case 14` never sets it. Kept (future use). |
| J | minor | **"deck status" metric** | Listed in issue body; sidebar.md has no such metric. Not implemented (no spec definition). |

---

## 8. Test & build results

- `make` — **clean** (EBOOT.PBP built + deployed; no warnings from changed files).
- `make test` — **all suites pass** (63 PASS / 0 FAIL; "All suites passed" banner).
- `make generate-assets` — regenerated `assets/textures_generated/sidebar_ingame.png` from the fixed SVG (gitignored; not committed).
- SVG geometry checker — zone 1-3 rects match spec §2 exactly.
- No host test added: the only cheap testable logic (blind target formula) is a 4-line duplicate of blinds.c's static `blind_chip_target()`; the host-test stub surface (graphics/game stubs + unity includes) is disproportionate. Blind target math is exercised indirectly by the existing blind/scoring suites.

## 9. Files changed

- `assets/svg/sidebar_ingame.svg` — zones 2-3 + chip glyph restored to spec coordinates
- `src/ui/sidebar.c` — header text per phase; X glyph node; "Round score" single label; spec §4 colors; spec-derived positions; dead ud 16/17/27 removed; `sidebar_blind_target_score()` helper
- `src/colors.h` — 5 new spec §4 colors (ABGR)
- `docs/audit/SIDEBAR-640.md` — this audit

## 10. Visual review checklist (for PPSSPP — run by orchestrator)

1. **Blind select**: header "Choose your / next Blind" centred; score box "Round score" (#A0A0A0) + white chip glyph at x≈90 + score right of it; 30px blue/red pills bottom-aligned with white "X" in the pillar; hands/discards/cash/ante/round tiles.
2. **In-game**: header = blind name (white) + "Score at least N" (red #F24444); during hand-pick the label spot shows the live hand type; all lower zones as above.
3. **Shop**: SHOP marquee sign + "Improve your run!" in #F3C828; stat tiles show hands/discards/cash/ante/round.
4. **Cashout**: blind summary header; stats; cash = final wealth.
5. **Score growth**: number expands leftward from the right of the capsule (spec §2) — confirm no overflow past the capsule edge at large scores.
6. **Colors**: chips value #8BE9FD, mult #FF79C6, cash #F3C828, label #A0A0A0.
7. **Buttons**: SELECT opens Run Info on all 4 screens; START opens pause/options on ingame/blinds/shop (not cashout — flag G).
8. **Zone 4 (flagged A)**: confirm the 30px rows + titles + 44px Run Info button still look intentional next to the spec-restored zones 1-3.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
