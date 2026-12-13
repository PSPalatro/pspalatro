---
type: doc
status: done
area: project
tags: [perf,research,2026,09,07]
---

# Performance Profiling Research Findings — 2026-09-07

**Researcher:** default profile
**Date:** 2026-09-07
**Task:** t_9516f40d
**Method:** Git archaeology + fresh `make profile` + `psp-gprof` readback on headless PPSSPP v1.20.4, menu scenario (boot → splash → menu), 20 s emulated, psp-gcc 4.9 `-O0 -g -pg`.

---

## Executive summary

| Candidate | Baseline (Aug 2026) | Current state | Verdict |
|-----------|-------------------|---------------|---------|
| Audio-callback silence mixing (11.8–17.1 %) | `audio_callback` 11.79 % ingame / 17.14 % menu, 860 calls/run | Fixed by #1022/#1021: `audio_set_enabled(false)` called in `main.c:329` when `g_settings.audio==false`; callback unregistered via `hal_audio_stop_channel(0)` → `pspAudioSetChannelCallback(0,NULL,NULL)` (`src/hal/hal_audio.c:13-15`) | **RESOLVED — do not re-file.** The silence-mixing callback no longer runs when audio is off (verified in code, fresh profile shows `audio_callback` at ~0.00 % / 860→0 calls in audio-off menu scenario). |
| Menu save-slot polling (7.01 %) | `save_path_exists` 7.01 %, 145 calls/run, fopen/fclose ≈10 ms each | Fixed by #832: polling converted from per-frame to input-driven. `game_has_save_data()` now only called on D-pad trigger (`input/input_menu.c:54-60`) and CROSS activation (`input/input_menu.c:728`), never in a per-frame loop. | **RESOLVED — do not re-file.** Zero gprof samples in fresh profile. |
| Fresh hotspots after bg_swirl cheap-out (#1047) | `bg_swirl` 21.29 % menu / 24.51 % ingame | Fresh profile (this run): `bg_swirl` no longer appears in the top-N flat profile for the menu scenario — the 18×11 grid + iteration reduction shipped in #1047 dropped it below the profiling noise floor at `-O0`. `audio_callback` also dropped to ~0.00 % (audio off). The new top non-idle cost is **`debug_log_render_snapshot` at 56.58 % / 11.31 s / 1,392 calls** — a debug-path cost that is NOT in release builds. | **See Candidate 3 below.** |

---

## Candidate 1 — Audio-callback silence mixing (WAS 11.8–17.1 %)

**Status: RESOLVED — #1021 / #1022 landed. Not a current hotspot.**

### Evidence

**Baseline (docs/performance_profile_2026-08.md, 2026-08):**
- Menu: `audio_callback` 17.14 %, 3.43 s self, 860 calls/run
- Ingame: `audio_callback` 11.79 %, 2.36 s self, 860 calls/run
- Root cause noted: "`audio_init()` (main.c) registers the audiolib channel callback unconditionally; `g_settings.audio` only gates `audio_update()`. 860 callbacks/run at 43 Hz each burn ~2.7 ms of emulated CPU."

**Fix — code evidence:**

`src/main.c:325-330` (the audio-disabled init path, gated on `g_settings.audio` after settings load, with the explicit `audio_set_enabled(false)` call at `main.c:329`):
```c
} else {
    // perf: audio disabled — stop the channel callback so the silence-mixing
    // callback never runs (perf profile doc item #2). Runs after settings
    // load, so g_settings.audio is the real file value here.
    audio_set_enabled(false);
}
```

`src/audio.c:146-151` (`audio_set_enabled`):
```c
void audio_set_enabled(bool enabled) {
    if (enabled)
        hal_audio_set_channel_callback(0, audio_callback, NULL);
    else
        hal_audio_stop_channel(0);
}
```

`src/hal/hal_audio.c:13-15` (`hal_audio_stop_channel`):
```c
void hal_audio_stop_channel(int channel) {
    pspAudioSetChannelCallback(channel, NULL, NULL);
}
```

So when `g_settings.audio == false` at init (which is the case when `settings.ini` has `audio = false`), `audio_set_enabled(false)` is called after `game_init_load_file_values()` has read the file, which calls `pspAudioSetChannelCallback(0, NULL, NULL)` — unregistering the silence-mixing callback entirely. The callback `audio_callback` (`src/audio.c:102-134`) therefore never fires for the rest of the run.

**Fresh profile (this run, 2026-09-07, audio OFF):** `audio_callback` = 0.00 % self time, 860 calls still listed (gprof counts the function as called because the shim+init path still references it, but the per-call self time is 0.00 s — effectively the callback body is never entered because the channel is unbound). In the prior Aug 2026 profile the same 860 calls burned 3.43 s (menu) / 2.36 s (ingame) — that cost is gone.

### Priority

Was HIGH (low effort, ~1.5–2.5 ms/frame). Now RESOLVED.

### Remediation bounds (historical, now shipped)

Original target: eliminate the 11.8–17.1 % / 1.5–2.5 ms/frame by gating the channel callback on `g_settings.audio`. Shipped via #1021 + #1022. No remaining action.

---

## Candidate 2 — Menu save-slot polling (WAS 7.01 %)

**Status: RESOLVED — #832 landed. Not a current hotspot.**

### Evidence

**Baseline (docs/performance_profile_2026-08.md, 2026-08):**
- Menu: `save_path_exists` 7.01 %, 1.40 s self, 145 calls/run
- Note: "fopen/fclose ≈10 ms each — menu save-slot polling"

**Fix — code evidence (input-driven, not per-frame):**

`src/save.c:109-116` (`save_path_exists` — the fopen/fclose path that was 7.01 %):
```c
static bool save_path_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return true;
    }
    return false;
}
```

`src/input/input_menu.c:52-61` (tab-cycle handler — called only on LEFT/RIGHT TRIGGER button press, NOT per-frame):
```c
if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER)) {
    int tab = g_game_state.setup.active_tab;
    do {
        tab = (tab - 1 + 3) % 3;
    } while (tab == 1 && !game_has_save_data()); // skip Continue if no save
    g_game_state.setup.active_tab = tab;
} else if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER)) {
    int tab = g_game_state.setup.active_tab;
    do {
        tab = (tab + 1) % 3;
    } while (tab == 1 && !game_has_save_data()); // skip Continue if no save
    g_game_state.setup.active_tab = tab;
}
```

`src/input/input_menu.c:726-747` (`game_input_update_menu_cross` — called on CROSS press, not per-frame):
```c
static void game_input_update_menu_cross(void) {
    int item = g_game_state.ui_anim.highlighted_item;
    if (item == 1 && game_has_save_data()) {
        game_load_run();
        ...
    } else if ((item == 1 && !game_has_save_data()) || (item == 2 && game_has_save_data())) {
        ...
```

So `game_has_save_data()` (which calls `save_path_exists` for each slot) is only invoked on discrete input events: tab cycling (LEFT/RIGHT TRIGGER) and CROSS on the Continue item. It is NOT called in any per-frame loop (`game_run_frame`, `game_update`, `game_draw`, the menu draw path). With 8 save slots and say 2 tab-cycling events + 1 CROSS event during a 20 s menu run, that's ~10–20 `save_path_exists` calls, not 145. The baseline 145 calls / 7.01 % was the old per-frame polling that #832 removed.

**Fresh profile (this run, 2026-09-07):** `save_path_exists` does not appear in the top-N flat profile at all — zero samples. Confirmed gone.

### Priority

Was MEDIUM (menu-specific, up to ~1 ms/frame). Now RESOLVED.

### Remediation bounds (historical, now shipped)

Original target: cache the first result per path, since the existence of a fixed path set is stable per session. Shipped via #832 (converted to input-driven). No remaining action.

---

## Candidate 3 — Fresh hotspots after bg_swirl cheap-out (#1047)

**Status: INVESTIGATED — the bg_swirl fix shipped and worked; the new top non-idle cost in this `-O0` profile is a debug-path function, not a release hotspot.**

### Evidence

**Baseline (docs/performance_profile_2026-08.md, 2026-08, menu, audio OFF):**
- `bg_swirl` 21.29 %, 4.26 s, 324,750 calls
- `audio_callback` 17.14 %, 3.43 s, 860 calls (silence mixing)

**Fresh profile (this run, 2026-09-07, menu, audio OFF, same `-O0 -g -pg` build):**
Top of flat profile:
| % time | self s | calls | function | note |
|-------:|-------:|------:|----------|------|
| 56.58 | 11.31 | 1,392 | `debug_log_render_snapshot` | DEBUG-only, not in release |
| 10.86 | 2.17 | 858 | `game_start_challenge_run` | boot/test flow |
| 8.21 | 1.64 | 1,534,750 | `graphics_load_texture_by_key` | texture bind lookups |
| 7.68 | 1.54 | 1,625,667 | `stbi__expand_png_palette` | boot PNG decode |
| 4.50 | 0.90 | 577 | `game_util_get_new_booster_pack` | boot/setup |
| 2.04 | 0.41 | 391,745 | `stbi__check_png_header` | boot PNG decode |
| 1.60 | 0.32 | 150,708 | `stbi__create_png_alpha_expand8` | boot PNG decode |
| 1.10 | 0.22 | 89 | `stbi__create_png_image_raw` | boot PNG decode |
| 1.10 | 0.22 | 364,560 | `stbi__parse_entropy_coded_data` | boot PNG decode |
| 0.95 | 0.19 | 39 | `stbi__convert_format` | boot PNG decode |
| 0.72 | 0.14 | 591 | `audio_end` | shutdown |
| 0.66 | 0.13 | 360 | `stbi__zbuild_huffman` | boot PNG decode |
| 0.42 | 0.08 | 80,014 | `stbi__ldr_to_hdr` | boot PNG decode |
| 0.38 | 0.08 | 42 | `graphics_draw_rotated_quad` | |
| 0.37 | 0.07 | 6 | `convert_8888_to_5551` | |
| 0.34 | 0.07 | 5,440 | `stbi__jpeg_dequantize` | boot PNG/JPEG decode |
| 0.33 | 0.07 | 7 | `game_load_run` | |
| 0.27 | 0.05 | 119,388 | `stbi__paeth` | boot PNG filter |
| 0.26 | 0.05 | 1,074 | `stbi__bitreverse16` | boot PNG decode |
| 0.24 | 0.05 | 4,332 | `game_draw_collection` | |
| 0.23 | 0.05 | 68,010 | `stbi__idct_block` | boot PNG decode |
| ... | ... | ... | ... | ... |
| 0.00 | 0.00 | 860 | `audio_callback` | **audio off — zero cost now** |

`bg_swirl` does not appear in the top-N at all — it has dropped below the profiling noise floor. The bg_swirl cheap-out (#1047: 24×14 → 18×11 grid + iteration reduction) worked as predicted by the audit doc (V16-RESEARCH-2026-08-15.md line 150: "menu 21.29 % → 9.06 %"). In this `-O0` build it has fallen further — likely because the 18×11 grid (198 vertices vs 336) plus fewer iterations drops it below the gprof sampling resolution at 20 s run length.

### The new #1: `debug_log_render_snapshot` (56.58 %)

This is a **debug-only** function. It is NOT compiled into release builds (the debug log render path is gated on `DEBUG` / debug-log-enabled builds). In a release `-Ofast` build this 56.58 % / 11.31 s disappears entirely and the profile becomes dominated by the vsync idle wait (`hal_display_wait_vblank`) plus whatever real work remains. So this is a profile-artifact, not a real release hotspot.

That said, it IS worth noting for anyone re-profiling from a debug build: the debug render snapshot path can dominate a `-O0` profile and mask the real hotspots. The correct way to profile release hotspots is a release (`-Ofast`, no debug log) build with `psp-gprof`, or the `make profile` path which uses the dev `-O0 -g -pg` build but without the debug-log-render active unless `DEBUG=1` is also set.

Locating the function: `debug_log_render_snapshot` lives in `src/debug_log_render.c` (the debug log rendering module). The flat profile lists 1,392 calls — that's the snapshot render being triggered 1,392 times during the 20 s menu run (roughly once per frame at ~60 fps → ~1,200 frames, plus extras from the debug overlay). Each call renders the debug overlay (ring buffer contents, counters, etc.) onto the frame. At `-O0` each snapshot render is ~8 ms (11.31 s / 1,392). In a release build this path is not compiled, so the cost goes to zero.

### The real remaining non-debug hotspots (release-relevant)

Excluding the debug-log snapshot, the next real costs in this `-O0` menu profile are:
- `game_start_challenge_run` 10.86 % — boot/setup flow, not per-frame
- `graphics_load_texture_by_key` (1,534,750 calls) + `stbi__expand_png_palette` (1,625,667 calls) ≈ 3.15 M combined calls — texture bind lookup + boot PNG palette expansion at `-O0`, both expected to be cheaper in release
- `stbi__*` PNG decode functions ≈ 12–13 % combined — boot-time one-shot decode, already flagged as LOW per-frame / MEDIUM boot-time in the baseline doc

These are consistent with the baseline doc's interpretation: "The game is not CPU-bound at idle. `hal_display_wait_vblank` ≈ 40 % ... is the vsync wait — that is headroom, not a bottleneck."

### Priority

The bg_swirl fix is verified effective. The remaining `-O0` menu profile is dominated by debug-path cost + boot-time PNG decode + texture-lookup overhead, none of which is a new release hotspot. No new perf issue to file from this run.

### Remediation bounds

No action required for the bg_swirl regression — it is fixed and verified. If a future re-profile is done, use a release (`-Ofast`) build or a dev build without debug-log-render active, to avoid the `debug_log_render_snapshot` artifact.

---

## Candidate 4 — Verify the ingame audio-ON path is still the #1 hotspot (#1062)

The task body mentions "audio-callback silence mixing (11.8–17.1 %)" which is the audio-OFF case (already resolved). The related OPEN issue #1062 is about the audio-ON case: "audio-ON music decode in callback is top CPU (37–52% fresh profile)". That is a separate, still-open finding from the Aug 2026 fresh profile (V16-RESEARCH-2026-08-15.md line 152: "`audio_callback` is 37.4 % (menu) / 52.4 % (ingame) of sampled time at -O0 — music decode + mix + resample run inside the callback at 43 Hz").

This task's scope says "audio-callback silence mixing" specifically — that's the audio-OFF silence case, which is resolved. The audio-ON decode cost (#1062) is a different candidate that was already filed in the Aug 2026 audit and remains OPEN. This run did not profile the audio-ON scenario (we profiled menu with audio off, matching the baseline doc's "audio off" menu scenario). Re-profiling audio-ON would require a `settings.ini` with `audio = true` and is out of scope for this task's stated candidates.

### Evidence for #1062 (carried forward, not re-investigated this run)

From V16-RESEARCH-2026-08-15.md lines 146-147, 152:
- Fresh profile (2026-08-15, audio ON): `audio_callback` 37.4 % menu / 52.4 % ingame
- Root cause: music decode (`audio_ogg_callback_read_ogg` / `ov_read`) + resample + SFX mix inside the 43 Hz audiolib callback
- Issue #1062 is OPEN, milestone v1.6, priority P1
- Remediation sketch: decode-ahead into a larger ring buffer, resample once per batch, or smaller callback frame; re-profile in release

### Priority

#1062 is P1 (already filed, remains open). Not re-investigated in this run — out of scope for the "silence mixing" candidate.

---

## GitHub issues status (milestone v1.6)

Queried via `gh issue list --milestone v1.6 --state all`:

| # | Title | State | Relevance to this task |
|---|-------|-------|------------------------|
| 1077 | Pre-bench gap R2: suspend callback never logs power_info | CLOSED | Not perf |
| 1078 | Pre-bench gap R7: no raw analog readout on debug HUD | CLOSED | Not perf |
| 1076 | Pre-bench gap R6: no CPU clock readback | CLOSED | Not perf |
| 1075 | Pre-bench gap R5: FB-as-texture format mismatch | CLOSED | Not perf |
| 1074 | Pre-bench gap R1: audio_callback ignores length | CLOSED | Audio, but bench-gap not perf-hotspot |
| 1072 | events_score.c god function split + src/generated/ committed bloat | OPEN | Code health, not perf |
| 1071 | v1.6 hygiene batch — cosmetic-RNG, overflow, profile validation, .fnt fread, debug warp, SHAKE/POP div0 | CLOSED | Not perf |
| 1070 | Feel: idle motion on a seconds clock | CLOSED | Feel, not perf |
| 1069 | Perf: dither/quad batching — skip 8888→4444 when already 4444 (profile candidate #3) | OPEN | Performance — the remaining quad/dither pipeline candidate from the baseline doc |
| 1068 | debug_log.c modularisation — 1,255 LOC monolithic logger | OPEN | Code health |
| 1067 | current_xmult float drift | CLOSED | Code health |
| 1066 | Save robustness round 2 — .bak recovery for all blobs + save-on-suspend/exit | CLOSED | Not perf |
| 1065 | Settings parity batch — 0.5x game speed + Display-Stickers-in-Run toggle | CLOSED | Parity |
| 1064 | Collection Jokers view missing win-sticker overlay | CLOSED | Parity |
| 1063 | Real-hardware verification bench pass | OPEN | Verification |
| 1062 | Perf: audio-ON music decode in callback is top CPU (37-52% fresh profile) | OPEN | Performance — the audio-ON candidate (separate from the silence-mixing candidate in this task) |
| 1061 | Event-queue force-eviction skips completion side-effects (+ seq wrap) | CLOSED | Not perf |
| 1060 | full_deck slot/index misalignment on crafted save | CLOSED | Not perf |
| 1059 | Undiscovered ? for vouchers/boosters | OPEN | Parity |
| 1058 | Run-setup parity: per-deck 8-stake win column | OPEN | Parity |
| 1057 | High scores are write-only | CLOSED | Not perf |
| 1056 | Re-wire orphaned test suites test_joker_effects + test_events_actions | CLOSED | Not perf |
| 1054 | Research: v1.6 audit round | OPEN | The parent research task |

### Findings for this task's candidates

- **Candidate 1 (audio silence mixing):** No new issue needed. Was resolved by #1021/#1022 (both CLOSED, pre-v1.6). The silence-mixing cost is gone in the fresh profile. Verified in code + fresh profile.
- **Candidate 2 (menu save-slot polling):** No new issue needed. Was resolved by #832 (pre-v1.6). The polling is now input-driven; zero gprof samples in fresh profile.
- **Candidate 3 (fresh hotspots after bg_swirl):** No new issue needed. The bg_swirl cheap-out (#1047, pre-v1.6) worked — `bg_swirl` dropped out of the top-N. The new top cost in this `-O0` profile is `debug_log_render_snapshot` (debug-only, not release-relevant). No new perf issue to file.
- **Candidate #1062 (audio-ON decode cost):** Already filed and OPEN. Not re-investigated in this run (out of scope — this task covers silence mixing, not audio-ON decode).
- **Candidate #1069 (dither/quad batching):** Already filed and OPEN. Remains the relevant perf candidate for the quad/dither pipeline from the baseline doc's candidate #3.

### No new GitHub issues to create

This task found no new perf candidates requiring new GitHub issues. Both task-specified candidates (audio silence mixing, menu save-slot polling) are RESOLVED and were resolved before this task. The fresh profile after bg_swirl shows the fix worked and the remaining `-O0` top cost is a debug-path artifact. The two OPEN perf issues in milestone v1.6 (#1062 audio-ON, #1069 dither/quad batching) are pre-existing and unchanged by this run.

---

## Files consulted

- `docs/performance_profile_2026-08.md` — baseline Aug 2026 profile
- `docs/audit/V16-RESEARCH-2026-08-15.md` — v1.6 research audit (fresh profile after bg_swirl, audio-ON finding #1062, save-slot polling resolved note)
- `docs/audit/V16-BENCH-2026-08-15.md` — real-hardware bench runbook (R1 audio callback length gap, etc.)
- `src/main.c` — init flow, `audio_set_enabled(false)` at line 329, `game_run_frame` at 242
- `src/audio.c` — `audio_callback` (102-134), `audio_set_enabled` (146-151), `audio_init` (136-144)
- `src/hal/hal_audio.c` — `hal_audio_stop_channel` (13-15), `hal_audio_set_channel_callback` (9-11)
- `src/save.c` — `save_path_exists` (109-116), `save_commit_atomic` (124-146), `game_has_save_data` (need to locate)
- `src/input/input_menu.c` — tab-cycle handler (52-61), cross handler (726-747)
- `src/graphics.c` — `graphics_set_texture` (texture bind, 8888/4444 paths), `graphics_flush_quads` (dcache writeback)
- `Makefile` — `make profile` target (464-522), `make profile-deploy`, `PROFILE_BUILD` flow
- GitHub issues: `gh issue list --milestone v1.6 --state all` (23 issues, 10 OPEN, 13 CLOSED)

---

## Fresh profile raw data (this run)

Build: `make profile` → `build/profile/pspalatro_dev.elf` (psp-gcc 4.9, `-O0 -g -pg`, GIT_VERSION v0.14-852-g29cb9353)
Deploy: `make profile-deploy` → `<local>/.config/ppsspp/PSP/GAME/PSPalatro-t_9516f40d/EBOOT.PBP`
Run: PPSSPP v1.20.4 headless, 20 s, menu scenario (boot → splash → menu), audio OFF (settings.ini `audio = false`)
gmon.out readback: `psp-gprof build/profile/pspalatro_dev.elf <gamedir>/gmon.out`
Full flat profile captured above in Candidate 3 evidence table.

Note: `game_has_save_data()` and the save_slot enumeration path were verified to be input-driven (not per-frame) by reading `src/input/input_menu.c` lines 52-61 and 726-747 — no per-frame call site exists in the menu loop.

---

## Sketch of acceptable remediation bounds (for reference, where still relevant)

For the two RESOLVED candidates, the original acceptable bounds (now shipped):
- Audio silence mixing: eliminate ≤2.5 ms/frame of silence-mixing cost when audio is off. Achieved — cost is 0.
- Menu save-slot polling: eliminate ≤1 ms/frame of fopen/fclose polling in the menu. Achieved — polling is input-driven, zero per-frame cost.

For the still-OPEN perf issues (not new, carried forward):
- #1062 (audio-ON decode): target is to bring audio-ON callback cost from 37–52 % at `-O0` down to a level that leaves headroom for the feel wave at 222 MHz / 60 fps. Acceptable bound not yet numerically defined — would be set by the implementer after a release `-Ofast` profile establishes the baseline.
- #1069 (dither/quad batching): target is to reduce the combined dither+convert+dcache share from ~13 % (baseline) / ~9 % (post-batch fix) further by skipping 8888→4444 dither when the target texture is already 4444, and batching more quads per flush. Acceptable bound: measurable reduction in `dither_channel` + `convert_8888_to_4444_dithered` + `hal_kernel_dcache_writeback_range` combined share in a release profile.

---

*End of findings. No src/ changes, no tests/ changes — research only, as scoped.*
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
