---
type: change
status: done
area: test
tags: [chg, tests, audio, test-honesty, tech-debt]
created: 2026-10-02
---

# CHG-2068-drop-copied-audio-callbacks

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`tests/unit/test_audio.c` covered the four OGG callbacks by **copying them out of
`src/audio.c`** — its own header said "Callback implementations (inlined from
audio.c)". `cb_read` / `cb_seek` / `cb_tell` / `cb_close` at lines 25-56 were
duplicates of `audio_ogg_callback_read_ogg` and friends.

The general form, which is the part worth keeping:

> **A test of a copy is a test of the copy.**

A copy agrees with the source by construction, so it cannot fail when the source
changes, and it cannot fail when the source is broken. Every claim a suite makes
about coverage has to be about the real translation unit.

This was not hypothetical. #2063 reported `audio_ogg_callback_read_ogg` as
untested — true of `src/audio.c` — while `test_audio.c` was simultaneously
carrying eight cases with the same names asserting a copy of the same logic. That
was my own finding, and it was partly an artefact of the copy: I read the tree,
saw no real coverage, and reported it. The report was correct about the code and
a reader would have drawn the opposite conclusion from the suite listing. That
gap is the harm, and it is why the copies had to go rather than be relabelled.

Meanwhile `tests/unit/test_audio_ogg_bounds.c` (from #2063) links the **real**
`src/audio.c` via the `tests/unit/stubs/vorbis/vorbisfile.h` shim and asserts the
real functions — so these eight cases were redundant *and* dishonest.

## Approach

Delete the four copies and the eight cases that call them. Keep everything else.

The header comment was rewritten, not merely trimmed, because a file that used to
lie about its coverage should not be left ambiguous about what it still covers:

- **REAL** — `audio_mix_clip`, `audio_sfx_step_fp` and `audio_sfx_path` are
  `static inline` in `src/audio_api.h`, so this test compiles the production
  definitions themselves. Those cases cannot drift.
- **MODEL** — the SFX/mixer cases run against local models. Labelled as models in
  both the file header and at the definition site.

## Tasks

- [x] Delete `cb_read` / `cb_seek` / `cb_tell` / `cb_close` and the `struct OggFile`
      copy they need.
- [x] Delete the eight cases: `test_read_basic`, `test_read_clamps`,
      `test_seek_set`, `test_seek_cur`, `test_seek_end`, `test_seek_clamps`,
      `test_tell`, `test_close`.
- [x] Remove their call sites from `main()`; rename the banner lines so the suite
      does not still claim "audio callbacks".
- [x] Rewrite the file header to state what is real and what is a model, and say
      where the real callback coverage lives.
- [x] Keep every other case untouched. No renames, no deletions beyond the eight.
- [x] File the model→real migration as a separate, correctly-scoped issue (#2072).
- [x] Audit the rest of `tests/unit/` for the same shape.

## The suite count does not drop — and that is the point

**99 suites before, 99 after.** `make -C tests/unit check-test-targets` reports
`OK — 99 suites, every one wired` on both sides of this change.

The count does not move because nothing was deleted at suite granularity: the four
callbacks were eight *cases* inside `test_audio`, and the suite itself remains,
still carrying its 17 remaining cases. What shrank is `test_audio` from **25 cases
to 17**.

Stating this explicitly because the opposite inference is the reasonable one. A
reader who sees a suite lose eight cases and finds nothing added will conclude the
tests were deleted. They were not — the coverage **moved** to
`test_audio_ogg_bounds.c`, which asserts the same four callbacks with a stronger
contract: the deleted copies had no case for `cur_ptr` outside the buffer (the
actual #2063 hazard), because a copy of the pre-fix read could not have carried one
without failing.

## The sweep: what else in `tests/unit/` copies production code

I audited all 99 suites. Method: parse every `*_SRCS` block to learn which `src/`
files each suite links, then find test files that **define a function with the
same name as one in an unlinked `src/` file**, and keep only those whose local body
carries real logic (≥2 statements) rather than being a no-op link stub.

The raw sweep returns 159 name collisions across 33 files. **Most are legitimate**
and the sweep is not the finding — the discriminator is: does the local body
duplicate the *decision* logic, or merely record/neutralise the call?

Discarded as legitimate instrumentation: ~140 draw-call shims
(`graphics_draw_quad`, `graphics_draw_9slice`, `game_item_tile`, …) that record
arguments or draw nothing. A suite that links `draw_gameplay.c` cannot use the real
graphics layer, and a call-recording shim is how you observe it. Same for
`test_stubs.c` itself (excluded from the sweep) and for seam overrides that
deliberately replace a weak stub.

**Three genuine copies of production logic, in three suites, none linking the
owning file:**

| Test | Copies | Real source | State |
|---|---|---|---|
| `test_input_rail.c:124` | `ui_sort_layer_walk` | `src/ui/ui_builders.c:185` | **verbatim, identical** |
| `test_bg_tune.c:25` | `bg_tune_for_state` | `src/draw_ui.c:480` | **ALREADY DRIFTED** |
| `test_graphics.c:29` | `convert_8888_to_4444` | `src/quant.c:28` | drifted (same result, different code) |

**The `bg_tune` one is the finding.** The copies differ on exactly one line:

```c
// tests/unit/test_bg_tune.c:30 — the copy
BgTune tune = bg_tune_felt();

// src/draw_ui.c:483 — the source
BgTune tune = g_bg_tunes[stage];
```

The real function indexes a **per-stage table**. The copy returns one hardcoded
tune. So `test_bg_tune.c` asserts `felt.contrast == 1.0` against a function that,
in the game, would return a different tune for every stage — and the copy has been
passing the whole time. This is #2068's hazard realised: the copy did not fail
when the source changed, because it was never looking at the source. Its test
asserts `boss.c1[0] < felt.c1[0]` and calls that coverage of
`bg_tune_for_state`.

`test_graphics.c`'s `convert_8888_to_4444` is a rewrite rather than a copy — same
bit-packing result, different code — so it is lower risk, but it is still a second
implementation of a production function that nothing keeps in sync.

Not filed as its own issue here: this task's scope is the audio cleanup, and each
of these needs its own mutation obligation. **This is the finding to pick up next.**

## Verification

- [x] Tests pass — `make -C tests/unit all`, all 99 suites green.
- [x] `make -C tests/unit check-test-targets` — `OK — 99 suites, every one wired`,
      before and after. No `Makefile` edit, so `targets.mk` was regenerated by the
      check and came back byte-identical.
- [x] `make check-docs` — green.
- [x] `test_audio` runs 17 cases, all PASS. `test_audio_ogg_bounds` runs 6, all PASS.
- [ ] Visual verification — not applicable; no rendered output changes.

The deleted cases are **not** re-implemented here, deliberately: `test_audio_ogg_bounds.c`
already asserts all four real callbacks, and duplicating them would recreate the
problem this change removes.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **The mixer and SFX cases were kept, deliberately**, and this is worth stating
  because it is the part that looks like an omission. Migrating them means resolving
  what `src/audio.c` needs at link time for `pspAudioChReserve` and friends — a
  second, larger piece of stub work. `test_audio_ogg_bounds.c` gets away without it
  only because it drives the callbacks directly and never reaches the mixer.
- They are also **not misleading**, which is the harm that matters. The callbacks
  carried production names (`cb_read` beside a case called `test_read_basic` beside
  a suite called `test_audio`), which is precisely the combination that made a
  reader conclude they were covered. `test_play_sfx_steal` promises no such thing.
  Keeping them loses no assertion: the suite count drops nowhere and no case is
  lost, only 8 that were redundant *and* false.
- So this is not cleanup and must not be filed as such — it is "make the mixer and
  SFX cases link the real source", with a real mutation obligation attached. Filed
  as **#2072**.
- Renaming the surviving cases to sound more honest was rejected as cosmetic. The
  header comment now says which is which; that is the honest form, and it is one
  reader-visible fact rather than a rename that would obscure the history.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/INDEX|Change Index]]
- [[HOME|Back to Home]]