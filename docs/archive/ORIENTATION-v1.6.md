---
type: doc
status: deprecated
area: project
tags: [orientation, historical]
---

# Orientation Memo — v1.6 Research Baseline

**Historical** — v1.6 research baseline (2026-09-07). A dated memo: the plan it orientated is spent, and the one story still open from it is #1063.

**Audience:** workers on t_2c4de940 and t_eae90460 (and any follow-on v1.6 threads).
**Companion docs:** `docs/roadmaps/v1.6.md`, `docs/audit/V16-RESEARCH-2026-08-15.md`, `docs/audit/V16-BENCH-2026-08-15.md`.
**Compiled from:** `docs/audit/CODEBASE-GAP-2026-08-07.md`, `docs/roadmaps/v1.5.md`, `docs/animation-requirements.md`, plus the v1.6 roadmap + research audit.

---

## 1. Where we are

v1.5 closed 35/35 of its issues. The board is green. v1.6 is the hardening + verification round: **no new gameplay features**, parity depth + test/CI health + robustness + real-hardware bench + residual feel.

v1.6 filed **17 issues (#1056–#1072)** across 5 workstreams (A test/CI, B parity depth, C code health/robustness, D performance, E verification) plus 1 feel-polishing story. The research audit is the full record; the roadmap is the plan.

### Severity legend (both audits use it)

- **CRITICAL** = crash / data loss
- **HIGH** = wrong behavior / silent regression
- **MEDIUM** = latent risk / parity gap / perf
- **LOW** = hygiene
- P0–P3 = roadmap priority

---

## 2. What v1.5 fixed (so v1.6 workers don't re-audit it)

These are **verified resolved** in the v1.6 audit and were explicitly **not re-filed**:

- Save robustness: clamped counts, validated enums, verify-before-apply, atomic `.bak` write (#851).
- Score arithmetic widened to double/uint64 (#852) — blocks endless (#821).
- Cosmetic RNG separated from gameplay stream (#853).
- Gold-in-hand $3 / Mime on losing hands (#854).
- Power/suspend guard + save-on-suspend (#855).
- Texture re-register leak + event queue cap drops (#856).
- Repo hygiene (#859): committed `main.d`, `test_results.json`, `compile_commands.json`, `.feature-test`, `anim_frames.bin` guard all gone.
- PNG duplication resolved by #879 (single source under `assets/generated/`).
- Audio silence gate (#1021/#1022) — audio-off callback drops from 17% to 4.7%.
- bg_swirl cheap-out (#1047) — menu 21.29% → 9.06%.
- Save-slot polling gone (input-driven now).
- Ceremonial Dagger bounds verified safe.
- Collection count: 12/12 (the "13 unverified" note in feature-parity.md was a miscount).

### Things deliberately NOT done (don't pick them up as gaps)

- `current_xmult` float drift — cosmetic P3, **filed as #1067** in v1.6 (not forgotten, just deferred to a dedicated fix).
- `anim_frames.bin` unchecked fread — deferred with #849 (funded shrink path).
- Hologram soul-float 2×/1.5× exception — **documented in `soul_float.c` header**, deliberately skipped (uncommon non-legendary).
- Daily challenge — not in reference build, out of scope.
- 2× card faces — infeasible (+8 MB), card-quality ceiling is #845 (dithering), not resolution.

---

## 3. v1.5 roadmap structure (5 workstreams, 34 stories, 4 phases)

**A. Feature parity (8):** parity sweep #825, score width #852, determinism #853, economy #854, endless #821, stickers #822, stats #823, collection/unlocks #824.

**B. Game feel (6):** shop buy/sell #838, HUD easing #839, idle motion #840, transitions #841, sub-stage transitions #844, ambient #842.

**C. Visual quality (8):** dithering #845, kill shimmer #846, dead texture loads #847, asset wiring #836, polish batch #837, generator AA #848, funded tier #849, asset/session health #856.

**D. Code health (10):** dead code #829, entity_event dedup #830, hygiene batch #833, repo hygiene #859, save robustness #851, save.c modularisation #832, power/suspend #855, test gaps #857, UI split #831, rendering tests #834.

**E. Verification (2):** real-hardware mem measure #828, CI smoke test #858.

**Phasing:** Phase 0 foundation (parallel, memory-neutral/freeing, de-risks everything) → Phase 1 feature parity → Phase 2 feel → Phase 3 visual quality. 851 must land before 832 (same envelopes). 852 is hard dep of 821. 853/854 ride with 825/821.

---

## 4. The two reference audits that still matter for v1.6

### CODEBASE-GAP-2026-08-07.md (the 08-07 gap audit)

Full record of 15 findings → 9 filed issues (#851–859). Used as the "what v1.5 was supposed to cover" baseline. v1.6 workers should skim §Critical/High/Medium/Test-CI/Repo-hygiene to know what was already filed and what the v1.5 roadmap claimed. The audit's "not filed (intentionally)" list is the canonical list of deferred/cosmetic items.

### animation-requirements.md (the feel spec — 521 lines)

The single tuning target for item animation. Reference is Balatro V0.11 Lua at `<local>/tmp/opencode/balatro_ref`. Two time bases:
- **G.TIMERS.REAL** (wall clock) — motion: idle tilt, juice, hover, shake, text effects.
- **G.TIMERS.TOTAL** (GAMESPEED-scaled) — event queue default, dissolve/explode/shatter particles.

**P0 feel floor** (already shipped in v1.5): idle tilt §1.1, hover §2.1, juice_up primitive §5.1, buy §2.3, sell §2.4, undiscovered `?` breathe §1.2, materialize/dissolve §5.2, shimmer + editions §4.1/4.2.

**Residual feel items (filed in v1.6):** frame-count idle clock → #1070 (spec §6 requires seconds clock; `idle_motion.c` divides per-frame counter by fixed 60 → slows below 60 fps). Vouchers/boosters `?` overdraw → #1059. Collection win-stickers → #1064.

**Reduced-motion convention:** gates animated inputs, not state. `juice_up` never starts, shader tilt sends 0, text effects zero out, screenshake 0. All idle motion MUST be on a seconds clock, never per-frame counters — this is why #1070 exists.

---

## 5. v1.6's 17 issues at a glance

### A. Test & CI (close the #857 gap for real)

- **#1056 (P0, HIGH):** `test_joker_effects` + `test_events_actions` orphaned — dropped from `tests/unit/Makefile` by `b028005` (2026-08-10, an unrelated bg_tune commit), never built/run since. #857's headline coverage is claimed but never executed. Re-wire + guard so `all:` derives from one list.
- **#1057 (P1, HIGH):** High scores write-only — `game_load_high_scores` deleted by #829 as dead code; every boot resets best-hand/round/ante/total/most-money/win-streak. Restore loader + call from boot.

### B. Parity depth (beyond #825's sweep)

- **#1058 (P1, MED):** Run-setup shows one stake chip, not the per-deck 8-stake win column. Reference `deck_stake_column` (UI_definitions.lua:3158). Profile tracks only `max_stake[deck]`, needs per-stake `wins[i]` matrix (save bump). Stats screen under-counts in all_unlocked case.
- **#1059 (P1, MED):** No voucher/booster discovery — `DiscoveriesState` has no voucher/booster arrays; `undiscovered.c:62-68` hard-codes "always discovered"; collection draws padlock not the breathing `?`. Add arrays + save round-trip + `?` overdraw.
- **#1064 (P2, MED):** Collection Jokers view missing win-sticker overlay. `joker_sticker[]` tracked but never drawn in collection (shown in stats sticker page only).
- **#1065 (P2, LOW/MED):** Settings parity — 0.5× game speed (C has 1..4 only), "Display Stickers in Run" toggle (`run_stake_stickers`). Rumble N/A (PSP maps VIBRATION to screen shake).

### C. Code health / robustness (7)

- **#1060 (P1, MED):** `full_deck` slot/index misalignment on crafted save — `save_run.c:272-294` validates per-entry with `continue`, then indexes `full_deck.cards[i] = &all_cards.cards[i]` by file slot while `card_count` counts valid entries → crafted first bad card leaves `cards[0]` NULL/stale. Compact valid entries or track per-entry valid flag.
- **#1061 (P1, MED):** Event-queue force-eviction skips completion side-effects — `entity_event.c:74-95`: on saturation the oldest event is force-completed (`active=false`) skipping juice-restore/explode-restore/show-number-hide → stale juice/alpha on recycled DrawObjects. Also `g_event_seq` (int) wraps ~2^31. Run completion before evicting; make seq wrap-safe.
- **#1066 (P2, MED):** Save robustness round 2 — `.bak` recovery hard-wired to `save.dat` only; collection/highscores/profile blobs use same commit dance but no `.bak` → battery pull resets them. Suspend is "Half A" only — no save-on-suspend, no save-on-exit (`src/main.c:572-580` never saves).
- **#1067 (P2, MED):** `current_xmult` float drift — sidebar ×mult derived from `float current_xmult` accumulated at one site (`automated_events.c:267`); real mult is `double current_base_mult` mutated at 7+ sites. Every mult change outside that one site leaves sidebar stale; 24-bit mantissa diverges past ~1e7. Derive from double or widen.
- **#1068 (P2, LOW):** `debug_log.c` still 1,255 LOC un-split (bigger than 08-07's 1,183). Category-gated event loggers separable from ring-buffer/flush core.
- **#1071 (P3, LOW batch):** cosmetic-RNG residue (`entity_event.c:803` uses `game_util_rand` for juice rotation sign), endless overflow guard (`game.c:35-36` pow→inf→NaN), crafted-profile validation (`save_profile.c:104-107` no name re-termination/numeric clamps), `.fnt` fread unchecked (`graphics.c:228`), debug warp/screenshot in release (`game_loop.c:41-71`), SHAKE/POP ÷0 guard (`entity_event.c:695,720`).
- **#1072 (P3, LOW):** `events_score.c` 1,661-L god function (35 stages / 60 joker cases) + `src/generated/` 381,926 committed LOC bloat. — **Both parts landed 2026-09-19:** the god function was split into per-phase helpers (#1072 Part 1), and the carrays were **moved** out of the tree (#1072 Part 2) — generated into `build/generated/` at build time, nothing committed.

### D. Performance (fresh profile 2026-08-15)

- **#1062 (P1, MED):** Audio-ON is now the #1 CPU cost — `audio_callback` 37.4% menu / 52.4% ingame at -O0 (music decode + mix + resample inside 43 Hz callback). Ideas: decode-ahead ring, resample once per batch, smaller callback frame; re-profile in release.
- **#1069 (P2, MED):** Quad/dither batching — skip 8888→4444 when target already 4444; larger flushes. `dither_channel` now ~11% — top non-idle cost after audio.

**Profile context (from V16-BENCH-2026-08-15.md + research audit Thread 4):**
- `hal_display_wait_vblank` — idle, 45.95% menu / 4.12% ingame (audio on).
- `bg_swirl` — 9.06% menu / 0.26% ingame (shipped #1047).
- `audio_callback` — 4.71% (audio off, boot window) → 52.43% (audio on, ingame).
- `dither_channel` — 11.2% (the #3 candidate, still open).
- Caveat: `-O0 -g` inflates call/prologue cost; use ranking for hotspot detection, not absolute release timing.

### E. Verification (real hardware) — 1

- **#1063 (P1 when hardware):** Real-PSP bench pass. Catalog R1–R7 in `docs/audit/V16-BENCH-2026-08-15.md`. Currently emulator-only. Pre-bench code-gap findings filed separately: #1074 (audio callback length unchecked), #1075 (FB-as-texture 8888/4444 mismatch), #1076 (no CPU clock readback), #1077 (suspend callback doesn't log power_info on normal fire), #1078 (no raw analog HUD).

### F. Feel polish (residual spec rows) — 1

- **#1070 (P2, LOW):** Idle motion on a seconds clock — `idle_motion.c` divides per-frame counter by fixed 60; spec §6 requires `G.TIMERS.REAL`-style seconds so tilt speed never tracks FPS (222 MHz / burst drops).

---

## 6. Git history convention for cross-checking (don't re-file resolved items)

Both audits use the same convention, stated explicitly in the v1.6 research audit method line:

> "cross-check shipped items vs git history (nothing already-done re-filed)"

**Practical meaning:** before filing or claiming a finding, grep the git log for the relevant subsystem + keywords. If a fix landed, verify it in code and mark it "verified resolved — NOT re-filed" rather than filing a duplicate. The v1.6 audit's "Verified resolved this round (NOT re-filed)" paragraph is the template.

**How to tell if a finding was already addressed:**
1. `git log --all --oneline -- <file>` to find commits touching the file.
2. For each candidate, `git show <sha> --stat` / read the commit message for the issue number.
3. If the commit message references the issue (e.g. "Fix #851", "Fix #1256"), and the code change matches the fix described, it's done.
4. If a finding has no issue number in any commit but the code clearly changed, check whether the change actually addresses the root cause (the v1.6 audit does this for Ceremonial Dagger bounds, collection count, save-slot polling, audio silence gate, bg_swirl).
5. When in doubt, re-read the current code at the cited file:line — if the bug is gone, it's resolved even if no issue was formally closed.

**Issue references in commit messages:** recent commits use `Fix #<N>:` / `Perf #<N>:` / `Review #<N>:` prefixes. The PR merges (e.g. `Merge pull request #1268 from scotthawes/issue/1255-stale-docs`) map to GitHub issue numbers. Board cards (PSP-XX) are separate from GitHub issues (#XXXX) — the v1.6 audit maps both (e.g. #1056→PSP-31).

---

## 7. Key file:line anchors for v1.6 workers

**Test/CI:** `tests/unit/Makefile` (orphaned targets, `--allow-multiple-definition` gone, 341 weak stubs), `tests/unit/test_joker_effects.c` (300 L, exists but orphaned), `tests/unit/test_events_actions.c` (364 L, "all 25 AUTOMATED_EVENT_* dispatch" at :166, orphaned), `tests/unit/test_save_load.c` (830 L, full negative-path coverage), `scripts/pre-merge-check.sh` (local gate, no lint step), `.github/workflows/ci.yml` (CI disabled per CHG-1025; local gate authoritative).

**Save/load:** `src/save.c` (commit dance :124-146, `.bak` recovery :150-166, clamp/validate), `src/save_run.c:272-294` (#1060 slot/index gap), `src/save_highscores.c:11-19` ("high scores are write-only here"), `src/save_profile.c:104-107` (crafted-profile validation gap), `src/callbacks.c:24-29` (suspend Half A only), `src/main.c:572-580` (exit never saves).

**Scoring:** `src/events_score.c` (god function, 1,661 L, 35 stages / 60 joker cases; `automated_event_score()` ~1,580 L), `src/game_types.h:916-917` (`double current_base_mult` vs `float current_xmult`), `src/automated_events.c:267` (xmult accumulation site), `src/ui/sidebar.c` (`ui_update_sidebar_data()`, the xMult case) (sidebar display).

**Event queue:** `src/entity_event.c:53` (seq), `:74-95` (force-eviction gap), `:695,720` (÷0 guard gap), `:803` (cosmetic-RNG residue).

**Deck/shop:** `src/game.c` (`game_init_full_deck()`), `src/undiscovered.c:62-68` (voucher/booster always-discovered hard-code), `src/game_shop.c`, `src/input/input_shop.c`.

**Collection/UI:** `src/ui/ui_builders.c:513-790` (collection grid, no win-sticker), `src/ui/ui_builders.c:753-756` (padlock not `?`), `src/screen/stats.c:329+` (sticker page sprite map), `src/ui/ui_run_setup.c:479-507` (post_build_chips_row, single chip), `src/ui/ui_settings.c:350-377` (game speed 1..4, no 0.5×).

**Animation/feel:** `src/idle_motion.c:22,43` (frame-count clock / 60 division), `src/undiscovered.c`, `src/soul_float.c` (hologram exception documented), `src/edition_sheen.c`, `src/juice_math.c`, `src/particles.c`, `src/entity_event.c` (feel suites host-tested).

**Audio:** `src/audio.c:99-118` (callback ignores length, always copies 4096), `:143-316` (decode/mix/resample), `:533-665` (SFX decode), `src/hal/hal_audio.c:5-7` (pspAudioInit defaults).

**Rendering/perf:** `src/graphics.c:978-979` (FB-as-texture 4444 sample), `:1687` (offscreen 8888 draw), `src/quant.c` (the dither path — there is no `dither_channel` file), `src/hal/hal_display.c` (`hal_display_wait_vblank()`).

**Generated bloat:** `src/generated/` — 381,926 LOC / 47 files / ~37 MB committed (atlas tiles are 21,851-LOC files). — **Since removed (2026-09-19, #1072 Part 2):** the carrays are now **moved** to `build/generated/` and produced at build time, so nothing is committed. The figures above are what this audit measured on 2026-08-15.

---

## 8. Open buckets for v1.6 (what's still unresolved)

From the v1.6 roadmap exit criteria (not yet done):

- **Tests actually running:** #1056 re-wire orphaned suites → 56/56 green in `make test`; `all:` derived from one list.
- **High scores survive reboot:** #1057 restore loader.
- **Parity depth:** #1058 per-deck stake column, #1059 voucher/booster discovery `?`, #1064 collection win-stickers, #1065 0.5× speed + sticker toggle.
- **Robustness:** #1060 crafted-save full_deck safety, #1061 queue force-eviction side-effects, #1066 `.bak` for all blobs + save-on-suspend/exit.
- **Drift/hygiene:** #1067 xmult derive from double, #1068 debug_log split, #1071 hygiene batch, #1072 events_score split + generated bloat.
- **Performance:** #1062 audio-on cost down in release profile, 222 MHz holds 60 fps; #1069 dither/quad batching.
- **Real hardware:** #1063 bench pass executed; findings closed or re-scoped.

**Still-open from v1.5 that v1.6 touches:** #857 test gaps (the orphaned suites are the specific gap), #858 CI smoke (disabled per CHG-1025 — local gate substitutes), #834 rendering tests (rides with feel/render work), #855 power/suspend (round 2 in #1066).

---

## 9. What v1.6 workers should NOT spend time on

- Re-auditing save corruption safety, score width, determinism, texture leak, power guard — all verified in code by the v1.6 audit.
- Re-filing #859 hygiene items (gone), PNG duplication (reorganized), audio silence gate, bg_swirl, save-slot polling, Ceremonial Dagger bounds, collection 12/12 count.
- New gameplay features beyond parity depth (explicit non-goal).
- Daily challenge (not in reference build).
- 2× card faces (infeasible).
- CI re-enablement (CHG-1025 policy — local gate is authoritative; #1056's Makefile guard is the substitute).

---

## 10. Quick reference: which thread is which

- **t_2c4de940** and **t_eae90460** are the child tasks spawned from this orientation task. Read their card bodies for the specific sub-scope they were created with.
- The v1.6 roadmap (`docs/roadmaps/v1.6.md`) is the single source of truth for ordering/dependencies.
- The v1.6 research audit (`docs/audit/V16-RESEARCH-2026-08-15.md`) is the full evidence record — every finding has file:line citations.
- The bench runbook (`docs/audit/V16-BENCH-2026-08-15.md`) is for the real-hardware pass (#1063) — human-operator-filled, not a code deliverable.

---

*No src/tests changes were made compiling this memo. It is a read-only orientation artifact.*
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
