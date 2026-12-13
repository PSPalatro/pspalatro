---
type: change
status: done
area: test
tags: [chg, tests, audio, test-honesty, mutation]
created: 2026-10-02
---

# CHG-2072-audio-links-real-source

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`tests/unit/test_audio.c` still did not link `src/audio.c`. After #2068 removed
the four copied OGG callbacks, the file continued to run its remaining cases
against **local models** of four more production functions:

```c
void audio_stop(void)                          { ... }   /* model */
void audio_play_ogg(int, float)                { ... }   /* model */
void audio_play_sfx(int, float)                { ... }   /* model */
void audio_play_sfx_pitched(int, float, float) { ... }   /* model */
```

## The models had already drifted — this is why it was worth doing

Before touching the link line I diffed each model against its source. Three of the
four had **already diverged from the code the game runs**:

| Model | Real source | Drift |
|---|---|---|
| `audio_stop` | `src/audio.c` | identical |
| `audio_play_ogg` | `src/audio.c` | formatting + an explicit `(float)` cast only |
| `audio_play_sfx` | `src/audio.c` | **missing the whole emitter-label mechanism** |
| `audio_play_sfx_pitched` | `src/audio.c` | **missing it too, and inlining a body that no longer exists there** |

#1964 refactored the SFX entry points so each reads its *own* caller's return
address (`SFX_EMITTER_LABEL` in its own frame) and delegates to a shared
`audio_play_sfx_pitched_from(sfx_id, volume, pitch, emitter)`. The real
`audio_play_sfx` is now three lines:

```c
char emitter[16];
SFX_EMITTER_LABEL(emitter);
audio_play_sfx_pitched_from(sfx_id, volume, 1.0f, emitter);
```

The model was still the pre-#1964 twenty-line inlined body. So the suite had been
asserting **behaviour the game no longer had** — and passing, because a copy
cannot fail when the source changes. That is #2068's hazard realised in a file
#2068 did not touch, and it is the strongest argument for the general rule:

> **A test of a copy is a test of the copy.**

## Approach

Link `src/audio.c` into the `AUD` suite and delete the four models. Every
function the suite calls is now the production one.

**The link work was smaller than #2068 predicted.** The issue expected
`pspAudioChReserve` and friends to need stubbing. It does not: `src/audio.c`
reaches hardware only through `src/hal/hal_audio.h`, and the one HAL symbol
`audio.c` calls directly (`hal_audio_stop_channel`) is a one-line stub. The 12
undefined symbols resolve to: the seven `ov_*` Vorbis entry points, the five
`archive_*` stream functions, and `g_debug_info`. All are weak stubs in the suite
and **none is reached** — every case drives `audio_play_sfx` and friends directly,
with no decoder and no archive.

The `-Istubs` flag comes from the existing `stubs/vorbis/vorbisfile.h` shim, the
same one `test_audio_ogg_bounds` uses. Without it `audio.c` cannot be *compiled*
on the host at all, which was the root reason it was untestable from the start.

### The one remaining copy, and its guard

`struct audio_buffer` is private to `src/audio.c` — no header declares it — so the
cases that inspect `g_audio_buffer` still reproduce it. That is a copy, so it is
guarded rather than trusted, following the `OggFile` precedent from #2063:

`test_audio_buffer_layout_is_what_we_assumed()` cross-checks the local
reproduction against the **real** `g_audio_buffer` in both directions with distinct
sentinel values, plus the total size. A field inserted ahead of the ones the cases
read now fails the suite instead of silently shifting every offset.

## Tasks

- [x] Add `../../src/audio.c` to `AUD_SRCS`; add `$(AUD_TARGET): CFLAGS += -Istubs`
      next to the definitions (a rule written earlier expands to an empty target
      and make silently falls through).
- [x] Delete the four model definitions and the `g_audio_buffer` /
      `g_sfx_samples` / `g_sfx_sources` definitions they needed.
- [x] Stub the 12 link-time symbols weakly, each with a comment saying why it
      exists and that no case reaches it.
- [x] Add the `struct audio_buffer` layout guard.
- [x] Rewrite the file header: this suite links the real translation unit, and the
      drift history is the reason.
- [x] Fix the suite's own banner and OK lines, which still claimed the callbacks.
- [x] Mutation-check every branch the suite now covers. 14 mutants, all killed.

## Suite count: 99 → 99, unchanged

`make -C tests/unit check-test-targets` reports `OK — 99 suites, every one wired`
before and after. `targets.mk` is generated (#2052) and came back byte-identical —
no suite was added or removed, so there was nothing for it to record.

Cases went **18 → 22**. Nothing was deleted in this change; four model definitions
became calls to the real functions, and four new cases were added because three
mutants initially survived (below).

## Three mutants survived the first round

Converting the models to the real functions exposed real gaps rather than
confirming coverage, which is the point of doing it this way round:

- **M1, the `sfx_id` range guard, survived.** `audio_play_sfx_pitched_from` checks
  `sfx_id < 0 || sfx_id >= SFX_COUNT` before indexing `g_sfx_samples[sfx_id]`, and
  nothing pinned it. What it prevents is an out-of-bounds read of a 32-entry table
  by an arbitrary int. My first attempt at a case still let M1 through, because
  with `g_sfx_samples` zeroed the adjacent `!loaded` guard refuses an out-of-range
  id anyway and masks the deleted range check. **Fixing that meant loading every
  slot in the table**, so the range guard is the only thing left that can refuse.
  A test that passes for the wrong reason is worse than no test.
- **M11, `src_buffer_size`, survived.** `test_play_ogg_speed` asserted only `speed`.
  `src_buffer_size` is the second half of `audio_play_ogg`'s contract — it is how
  much PCM the decoder is asked for, and it must track the clamped speed and stay a
  whole number of 4-byte frames. Now pinned, including the truncation itself (M14).
- **M12, `read_pos`, survived.** A fresh play must start at 0; a voice keeping a
  stale position starts mid-sample or past its end.

## Mutation table — 14 mutants, all die

Each applied to `src/audio.c` in a scratch copy, compiled against the real suite.

| # | Mutation | Result |
|---|---|---|
| M1 | `sfx_id` range guard deleted | **FAIL** |
| M2 | settings gate dropped | **FAIL** |
| M3 | steal the first slot, not the quietest | **FAIL** |
| M4 | lower pitch clamp (0.25) removed | **FAIL** |
| M5 | upper pitch clamp (4.0) removed | **FAIL** |
| M6 | volume clamp removed | **FAIL** |
| M7 | NaN/invalid-pitch guard removed | **FAIL** |
| M8 | `audio_stop` does not reset `ogg_id` to -1 | **FAIL** |
| M9 | `audio_play_ogg` upper speed clamp removed | **FAIL** |
| M10 | `audio_play_ogg` lower speed clamp removed | **FAIL** |
| M11 | `src_buffer_size` not recomputed below native | **FAIL** (survived round 1) |
| M12 | `read_pos` not reset on a fresh play | **FAIL** (survived round 1) |
| M13 | unloaded-sample guard dropped | **FAIL** |
| M14 | the `* 4` frame-alignment truncation dropped | **FAIL** |

## Verification

- [x] `make -C tests/unit test_audio` — links `../../src/audio.c`, no new warnings
      (the three reported are pre-existing in `src/audio.c` and appear identically
      in the `test_audio_ogg_bounds` build).
- [x] `./test_audio` — 22 cases, all PASS.
- [x] `make -C tests/unit all` — all 99 suites green.
- [x] `make -C tests/unit check-test-targets` — 99 suites, all wired.
- [ ] Visual verification — not applicable; no rendered output changes. The SFX
      behaviour asserted is unchanged, only where the assertions run.

### Could not verify

`make -C tests/unit test_audio` is the only place `src/audio.c` is compiled for
this suite, so the decode/mix paths (`audio_update`, `audio_callback`,
`audio_load_all_sfx`) compile and link here but are **not executed** by any case —
their `ov_*` and `archive_*` dependencies are stubs returning failure. That was
already true of `test_audio_ogg_bounds` and is unchanged here. Exercising the mixer
would need a real decoder and a deployed runtime.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **`src/audio.c` is unchanged.** Only the test and its link line moved. Every
  assertion now runs against production code, so nothing about the game's
  behaviour changed here.
- The `ov_*` / `archive_*` stubs are weak, and each is commented with why it exists.
  A reader should be able to tell "this is a hole I chose" from "this is a hole I
  did not notice" — the comment says which paths are affected (decoding, archive
  streaming) and that no case reaches them.
- The issue predicted this needed `pspAudioChReserve` stubbed. It did not, and
  saying so matters for sizing the next one: `src/hal/hal_audio.h` already keeps
  the PSP channel API out of `audio.c`, which is why the seam was one line rather
  than a stub library.
- The three copies the #2068 sweep found are **still there** and still unfixed:
  `test_input_rail.c:124` (`ui_sort_layer_walk`, verbatim),
  `test_bg_tune.c:25` (`bg_tune_for_state`, **already drifted**),
  `test_graphics.c:29` (`convert_8888_to_4444`). This change is the same remedy
  applied to one file and is the template for the others: link the source, delete
  the model, then mutate to find out what the model had been failing to tell you.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/CHG-2068-drop-copied-audio-callbacks|the deletion half of this pair]]
- [[docs/changes/INDEX|Change Index]]
- [[HOME|Back to Home]]