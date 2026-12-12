---
type: doc
status: done
area: project
tags: [codebase,gap,2026,08,07]
---
> **Citations are as-of the audit date below.** This is a point-in-time record: several of the
> `file:line` references name code that has since moved or been removed, which is the finding
> being recorded rather than a stale reference. `tools/audit_citations.py` flags them as
> OUT-OF-RANGE for exactly that reason.


# Codebase Gap Audit — 2026-08-07 (roadmap completeness check)

**Auditor:** orchestrator (gap-audit session)
**Date:** 2026-08-07
**Source:** full-repo analysis vs the v1.5 roadmap (docs/roadmaps/v1.5.md, 25 stories at time of audit)
**Method:** three parallel reviews — (1) structural survey (modules/LOC/TODO sweep/test infra/build), (2) deep-risk review (memory safety, corrupt-save paths, overflow, long-session, hardware edges, rules logic), (3) test & CI health audit. RESEARCH ONLY — no implementation code was modified.
**Severity:** **CRITICAL** = crash/data loss | **HIGH** = wrong behavior | **MEDIUM** = latent risk / cosmetic | P0-P3 = roadmap priority
**Outcome:** 9 new stories filed (#851-859) into milestone v1.5; roadmap doc updated (PR #860).

---

## Summary

The v1.5 roadmap covered parity, feel, visuals, code health, and verification well — but the codebase audit surfaced **two critical defect classes not on it** (save-path corruption safety, score arithmetic overflow), a **determinism break** that silently defeats seeded runs, and a set of test/CI/hygiene gaps. All filed. The findings below are the full record; each filed issue holds the actionable subset.

| # | Finding | Sev | Roadmap | Filed |
|---|---------|:---:|:---:|:---:|
| 1 | Unclamped save counts → OOB array access | CRIT | D | #851 |
| 2 | Unvalidated save enums → table/atlas indexing | CRIT | D | #851 |
| 3 | chips×mult wraps in uint32 (4.29e9) | CRIT | A | #852 |
| 4 | Save-load failure ignored; state applied pre-checksum | CRIT | D | #851 |
| 5 | Save write: remove-then-rename window = total loss | CRIT | D | #851 |
| 6 | `current_base_mult` overflow on ×mult jokers | HIGH | A | #852 |
| 7 | Cosmetic RNG consumes gameplay stream → non-deterministic seeds | HIGH | A | #853 |
| 8 | Endless scores truncated by double→int casts | HIGH | A | #852 |
| 9 | Plasma `sqrtf` float overflow UB | HIGH | A | #852 |
| 10 | `float current_xmult` diverges from real mult (display drift) | MED | A | not filed |
| 11 | Texture re-register leaks old handle (heap churn) | MED | C | #856 |
| 12 | No power/suspend handling; no save-on-exit | MED | D | #855 |
| 13 | Gold-in-hand $3 / Mime skipped on losing hands | MED | A | #854 |
| 14 | `anim_frames.bin` unchecked `fread` + CWD-relative path | MED | C | not filed |
| 15 | Event queue silently drops at cap (MAX_EVENTS 40) | MED | C | #856 |

---

## CRITICAL — save-path corruption safety (filed: #851)

Four compounding holes in save.c / load path. Together they turn bit-rot or crafted
saves into OOB memory corruption and total run loss on power-off.

1. **Unclamped counts → OOB array access** — `save.c:314,331,388`: read loops clamp
   (`i < save.joker_count && i < MAX_JOKERS`) but store raw file values:
   `joker_count` (uint16 up to 65535 vs 1024-entry array), `consumable_count` (vs 100),
   `tags.tag_count` (uint8 255 vs `tags[8]`). Consumers iterate to the corrupt count
   (`tag.c:40,81,221`, `util_boss.c:514`, joker scoring) → OOB read/write.
2. **Unvalidated enums → table/atlas indexing** — `save.c:345-350,391-398`: loaded
   `rank/suit/enhancement/edition/seal` and tag `type` never range-checked; consumers
   index `g_tag_configs[tags[i].type]` (`game_shop.c:592`, `blinds.c:612`),
   card-atlas coords, joker effect tables → wild pointer arithmetic.
3. **Checksum verified after state applied, return ignored** — `input_menu.c:208-212` /
   `ui_menu.c:10`: "Continue" only checks `game_has_save_data()` (header-only), calls
   `game_load_run()` discarding the return, forces `GAME_STAGE_BLINDS`. XOR-8 verified
   at end of load, after `g_game_state` already mutated; mid-file corruption →
   partially-applied state played on.
4. **Non-atomic save write** — `save.c:187-188,224-225,709-710`:
   `remove(save.dat); rename(tmp, save.dat)` — PSP FAT rename won't overwrite, so there
   is a window with **no save file**; battery pull there = total run loss. No `.bak`,
   no `sceIoSync` before rename.

Note: XOR-8 checksum (`save.c:443`) is trivially recomputed and old-format files need
none, so crafted saves reach all of the above. Fix: clamp at assignment, validate
enums against `_COUNT`, load into locals + verify checksum before touching
`g_game_state`, and `rename(save.dat → save.bak)` → write tmp → `sceIoSync` →
rename tmp→dest → delete bak on next boot.

## CRITICAL/HIGH — score arithmetic width (filed: #852)

- **chips×mult wraps before promotion to double** — `events_score.c:1172` (also 846,
  1175): both operands `uint32_t` (`game_types.h:911-912`), product wraps at 4.29e9.
  The blind-defeat check at `events_score.c:846` uses the same wrapped product → false
  game-over or false win. Plasma path (1145) casts correctly; main path doesn't.
  Reachable ante ~9-10 with any ×mult build.
- **`current_base_mult` overflows on ×mult jokers** — `automated_events.c:319-322`:
  double→uint32 truncation wraps at 4.3e9; endless x-mult chains exceed this by ante
  ~12 → score collapses mid-hand.
- **Endless scores truncated by double→int casts** — `save.c:104,786-787`:
  `save.max_score = (int)stats.max_score`; `profile.high_score_hand` is `int`. Balatro
  scores reach e30+ → wraps → corrupted stats/profile/high-score table.
- **Plasma float sqrt + overflow UB** — `events_score.c:1145-1148`:
  `sqrtf((float)product)` loses precision above 2²⁴; ~3.4e38 → inf; `(uint32_t)inf` is
  UB (MIPS: platform-defined garbage).

Fix: `score += (double)chips * (double)mult;` at all three sites; widen
`current_base_mult`/`current_base_chips` to double/uint64_t; store
`max_score`/`high_score_hand` as double (save format bump); `balanced =
(uint32_t)sqrt(product)` in double, clamped. Hard dependency of #821 (endless).

## HIGH — determinism + economy (filed: #853, #854)

- **Cosmetic RNG eats the gameplay stream** — `draw_core.c:576-577`
  (`screen_shake_tick` draws 2 values per frame while shaking), `particles.c:56-60`
  (pool-occupancy-dependent draws). RNG position is frame-rate-dependent → identical
  seeds diverge in shop/joker rolls → the seed system (saved at `save.c:410`) is
  silently meaningless. Fix: separate `RngState` for cosmetic effects.
- **Gold-in-hand $3 / Mime retriggers skipped for losing hands** —
  `events_score.c:844-857`: when projected score < blind target, flow jumps straight
  to `DISCARD_DEALT_HAND`, skipping `SCORE_HAND_2`. Real Balatro pays held Gold cards
  every hand regardless of outcome. Fix: always run `SCORE_HAND_2`; gate only the
  win/lose branch.

## MEDIUM — session/asset/power (filed: #855, #856)

- **Texture re-register leaks old handle** — `asset.c:62-66`: overwrite without
  destroy → VRAM/heap leak per occurrence; compounds fragmentation across screen
  transitions (`draw_gameplay.c:397` notes an 8 MB case) on the 11.5 MB heap.
- **No power/suspend handling** — `callbacks.c` has only an exit callback; no
  `scePowerRegisterCallback`: sleep during Memory Stick write is the known corruption
  vector on hardware (compounds save-write finding); no save-on-suspend; exit path
  never calls `game_save_run()` — progress since last checkpoint silently dropped.
- **Event queue drops** — `entity_event.c:77` (`MAX_EVENTS 40`): slot exhaustion only
  DEBUG_PRINTs; dropped arrange/interpolate events leave stale card positions —
  visual desync that looks like logic bugs.
- **`anim_frames.bin` unchecked `fread`** — `draw_ui.c:432-454`: return ignored, short
  read renders uninitialized tail; path is CWD-relative while comment promises archive
  loading. Not filed (covered by roadmap non-goal "deferred anim_frames" + #849);
  flagged here for when the funded shrink lands.
- **`float current_xmult` drift** — `game_types.h:913`, `sidebar.c:262`: 24-bit
  mantissa drifts from uint32 path past ~1e7; sidebar ×mult display mismatch. Cosmetic
  today; landmine if ever used in logic. Not filed (cosmetic, P3).

## Test & CI health (filed: #857, #858)

- **Joker effect implementations untested** — `joker_effect_table.c` (644),
  `joker_independent.c`, `events_joker_table.c`, `util_joker.c` linked into **zero**
  test targets. Highest regression risk per line in the codebase.
- **Event action handlers untested** — `events_actions.c` (935) +
  `events_actions_{tarot,spectral,shop_buy,generic,blind_booster}.c` never linked.
- **No shuffle/RNG determinism tests** — `util_deck.c` (Fisher-Yates) linked nowhere;
  `game_util_rand` (xorshift32) has no determinism/distribution test.
- **No save negative-path tests** — `test_save_load.c` (168 LOC) is round-trip only:
  no bad-magic, bad-checksum, or `SAVE_VERSION` mismatch/migration tests.
- **No CI smoke test of EBOOT.PBP** — `ci.yml` `psp-build` compiles and uploads, never
  boots. TEST_MODE harness (`Makefile:98-100`, `src/test_runner.c`) exists for headless
  emulator tests and is not wired into CI. `tests/visual/test_card_render/` never runs.
- **`merge-gate` omits lint** — `ci.yml:88` needs-list missing `lint`.
- **Integration script broken** — `tests/integration/build_and_run_ppsspp.sh`:
  `$ARCHIVE_NAME` used (lines 22-23) before assignment (line 127) → unbound-variable
  abort under `set -u`; depends on tracked absolute-path symlink.
- **Toolchain supply chain** — PSPSDK tarball re-downloaded every run, no checksum
  verification (pinned `v20260701` — good, but unverified + uncached).
- **37% test ratio** (14,171 test LOC vs 38,160 hand-written src), all 32/32 suites
  pass on macOS host; ASan auto-disabled on Darwin, so the sanitizer path is only
  exercised on Linux in CI.

## Repo hygiene (filed: #859)

- `src/main.d` committed (dev-machine paths; CI works around with `rm -f` — `ci.yml:54`)
- `Balatro V0.11` tracked symlink → `<local>/PSP-latro-1...` (resolves nowhere else)
- `tests/test_results.json` + `compile_commands.json` + `.feature-test` committed
- `assets/anim_frames.bin` (5.0 MB) deploy-adjacent; `.gitignore` misses it — one
  accident from shipping the guaranteed-OOM file (#781)
- `tests/unit/Makefile`: per-target source-list duplication, `--allow-multiple-definition`
  masks ODR bugs, `UIW_TARGET` referenced but never defined, macro redefinition
  warnings (`COLOR_YELLOW` in both `types.h`/`colors.h`)
- `debug_log.c` at 1,183 LOC is larger than most gameplay modules — fold into #829's
  dead-code inventory when it lands

## Structural notes (context, not action)

- Unity build: `main.c` #includes all `.c`; only `src/generated/tex_manifest.o`
  compiled separately (Makefile:28-46)
- ~38k LOC hand-written C; `src/generated/` = 35 texture-array files (~260k LOC
  generated, committed — git tree bloat, diff noise)
- 12 root-level PNG sprites duplicated under `assets/ui_components/` — source-of-truth
  ambiguity
- `.opencode/`, `.openlore/`, `.maestro/`, `openspec/`, `specs/` committed — heavy
  agent-tooling footprint
- Clean areas verified: particle list (fixed 64-slot pool, proper lifecycle), boss
  random-index call sites (count-guarded), settings.ini parse (clamps + re-sanitizes),
  event floater text bounds

---

## Disposition

| Action | Ref |
|--------|-----|
| Filed as issues | #851, #852, #853, #854, #855, #856, #857, #858, #859 (all milestone v1.5) |
| Roadmap updated | docs/roadmaps/v1.5.md via PR #860 (34 stories, phased) |
| Not filed (intentionally) | #10 `current_xmult` drift (cosmetic, P3) · #14 `anim_frames.bin` fread (deferred with #849) · TODO/FIXME markers (voucher discovery ×2 `ui.c:1506,1880`, language overlay `input_menu.c:687`, TTF loader `draw_core.c:255`) · PNG duplication (hygiene) · debug_log.c (fold into #829) |
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
