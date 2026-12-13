---
type: doc
status: done
area: project
tags: [codebase,health,2026,09]
---

# Codebase health — post-v1.5 snapshot (2026-09-07)

Follow-up to `docs/audit/CODEBASE-GAP-2026-08-07.md`, feeding #1054 (v1.6 research).
Method: static measurement only, no behavior changes. All counts re-derivable —
see "Repro" under each finding.

## 1. Test reachability: 73/108 modules (68%)

`src/` holds 108 `.c` modules (top-level + hal/ui/input/screen). 73 are reachable
from `tests/unit/` by Makefile link or textual `.c` include, transitively closed
through unity includes. 49/49 suites pass.

Cold clusters (35):

| Cluster | Modules | Note |
|---|---|---|
| HAL (by design) | hal_audio, hal_display, hal_kernel, hal_pad, hal_power, hal_rtc | hardware abstraction; weak stubs in test_stubs.c stand in |
| Render paths | graphics, graphics_procedural, draw_ui, draw_stage_bg, draw_deck_info, draw_hints, font_legacy_data | host-unfriendly; golden-frame infra (tests/integration/golden) exists but covers menu only |
| Screens | blinds, booster, ingame, shop | screen modules; no host harness |
| UI | ui_builders, ui_cashout, ui_challenges | ui_cashout/challenges have zero coverage despite cash-out logic |
| Debug/log | debug_log shim + core + snapshot, debug_state_dump, dbg_mem | core/snapshot split (#1068) testable in principle |
| Logic (real gaps) | audio, asset, archive, game_loop, input, sidebar, stats, util_cards, callbacks | stats_* touched by recent profile work with no direct tests; sidebar_bake covers carray data, not sidebar.c logic |

Repro: BFS from `tests/unit/Makefile` `(\w+)\.c` links plus `#include "...(\w+)\.c"`
in test TUs, closed through `#include` in src. No such check exists in CI —
coverage today is by convention, and the 08-07 audit's "untested" items were
fixed by hand (#1253), not by a guard.

## 2. Duplicate tile carrays (08-07 "PNG duplication" leftover, concretized)

`tile_hands_42x28`, `tile_discards_42x28`, `tile_round_42x28` are three separate
manifest carrays with byte-identical source PNGs (md5 902625c8…).
~7 KB EBOOT waste + manifest noise. `build_textures.py` could hash sources and
emit one array with aliases. Spec/originals dirs hold further identical pairs
(chips.png, Jokers_0_0.png) — archive originals, lower value.

## 3. 08-07 "not filed" reconciliation

| Item | Status |
|---|---|
| `current_xmult` float drift | FIXED (widened to double) |
| anim_frames unchecked fread | GONE (no fread in draw_ui.c; still deferred with #849) |
| TODO/FIXME markers | ZERO in src/ |
| debug_log.c god file | SPLIT (#1068: core + snapshot + 12-line unity shim) |
| events_score.c god function | SPLIT (#1072 Part 1: 64 helpers) |
| src/generated bloat (37 MB) | UNTRACKED (#1072 Part 2: build-time regen, byte-identical EBOOT) |
| PNG duplication | OPEN (finding 2 above) |
| Joker/event test gaps | WIRED (#1253: test_events_actions, test_joker_effects) |

## 4. Unity snapshot (for v1.6 tracking, no action)

103 `.c` includes in main.c; dev ELF 14 MB; release EBOOT 11 MB; clean release
build ~10 min on M1. No red line crossed, but no tracking exists either.

## Out of scope (blocked threads)

- Parity depth vs reference: no Lua sources available (`Balatro V0.11/` unpacked
  sources absent, <local>/tmp ref gone) — thread 1 needs the unpack step first.
- Real-hardware bench, audio/profiler work: need hardware / ears / working
  psp-gprof pipeline (see #1062, #1063).
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
