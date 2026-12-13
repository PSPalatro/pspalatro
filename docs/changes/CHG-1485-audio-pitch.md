---
type: change
status: archived
area: project
tags: [chg, audio,pitch]
created: |
---

# CHG-1485-audio-pitch

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1478's coverage audit found the audio layer thinner than the spec it was measured
against: `audio_play_sfx(int, float)` had no pitch parameter, so every sound the
reference pitches with `play_sound(sound, per, vol)` (misc_functions.lua:720) played
at the native rate; four sound families were collapsed to one id each; and the
materialize-in sound was absent. Filed as #1485.

The audit also recorded the reference Lua as unavailable ("`Balatro V0.11` holds only
a README; `scripts/unpack_all_love.sh` was never run"). That is true of the *unpacked
tree* but not of the reference: the `Balatro.exe` the port loads as its archive —
the same file every PPSSPP runtime dir carries for the golden captures — is a plain
Zip. `unzip Balatro.exe -d <local>/tmp/balatro-love` yields the complete, line-addressable
Lua (83 MB, one command, no unpack script). Every constant in this record was read
that way, and the same trick works for any future fidelity question.

## Approach

Add the parameter the reference has, then use it only where the reference's value is
unambiguous. Two structural choices avoided a second mixer path:

- **Pitch is a rate multiply, not a new voice path.** The mixer already resamples
  every voice from its own rate to 44100 (`audio.c:312`), so pitch scales that one
  step. `audio_play_sfx_pitched(id, vol, pitch)` is the primitive and
  `audio_play_sfx(id, vol)` delegates at 1.0 — every existing call site is untouched,
  as #1485 asked.
- **The step lives in `audio_api.h` as `static inline`**, so `src/audio.c` and the
  host tests compile the same expression (the codebase's `ease.h` convention). A
  test that mirrored the formula would be free to drift from the mixer.

Pitch is clamped to `[0.25, 4.0]` (two octaves either way) and any non-positive or
NaN value falls back to 1.0. The mixer's per-voice guard also covers the zero
default of a slot that was never played: a zero step would stick a voice on one
sample forever.

## What landed

16 call sites, each citing the reference line it reproduces:

| spec row | sound | pitch | reference |
|----------|-------|-------|-----------|
| 1 eval-type | `chips1` (`SFX_CHIPS`) | `0.8 + 0.2·percent` | common_events.lua:892 |
| 1 eval-type | `multhit1` (`SFX_MULT_HIT`, ×3 sites) | `0.8 + 0.2·percent` | common_events.lua:892 |
| 4 flips down | `card1` | `1.15 → 0.85` across the hand | card.lua:1108-1110 |
| 4 re-flips | `tarot2` (**new sample**) | `0.85 → 1.15` | card.lua:1148-1150 |
| 6 edition | `foil1` / `holo1` / `polychrome1` | `1.2` / `1.2·1.58` / `1.2` | card.lua:440-443 |
| 6 edition | `negative` (Ankh) | `1.5` | card.lua:443 |
| 7 seal apply | `gold_seal` (×3 sites) | `1.2` | card.lua:472,480 |
| 8 reveal | `whoosh1`, vol 0.3 | `rand(0.6, 0.7)` | card.lua:2213 |

`percent` at the eval sites is the reference's own ramp — 0.3 + 0.08·(eval texts
shown) — so the eval-type sound rises slightly as a hand scores instead of sitting
at the native rate. `tarot_flip_percent()` and
`eval_sound_pitch()` are the only new logic; both are ported expressions, not tuned
ones.

The materialize whoosh is gated the way the reference gates it (`G.last_materialized
+ 0.01 < REAL`, card.lua:2210), so a batch of cards arriving on one frame is a single
whoosh, and it plays *before* the reduced-motion gate — that gate governs the motion,
not the sound. The pitch jitter comes from `cosmetic_random_float`, not the gameplay
RNG: the reference draws `math.random()` from its single stream, but the port keeps
cosmetic draws off the gameplay stream (#853), so the divergence is deliberate.

## Ask 2 — collapsed families: measured, then declined

Decoded PCM for every candidate, measured with `ffprobe` from the archive (mono
16-bit at the file's rate; the loader keeps each file's rate despite the
`SFX_SAMPLE_RATE 22050` comment, so these are the real figures):

| family | cost | verdict |
|--------|------|---------|
| 29 mapped SFX today | 2015.3 KB | — |
| `tarot2` | +39.9 KB (+2.0%) | **added** — a distinct sound the spec names for a different action; the port was playing `tarot1` for re-flips and its comment wrongly said no `tarot2` asset existed |
| `whoosh2` | +51.2 KB (+2.5%) | declined — row 9's dissolve identity; the pitch jitter now supplies the per-hit variation |
| `crumple2..5` | +256.1 KB (+12.7%) | declined — exists to de-machine-gun repeats; `crumple1` + pitch 0.9–1.1 does that for zero memory |
| `coin2..7` | +200.2 KB | declined, same reason |
| `explosion_buildup1` + `release1` | +328.4 KB | declined — a separate row, not a collapse |

The lever if the variants are ever wanted is recorded for the next reader:
`SFX_SAMPLE_RATE 22050` is declared and **never used** — the loader stores each
file's own rate (`audio.c`, `rate` from `ov_info`), so nothing decodes at 22050 and
the whole table above is at 44.1 kHz. Actually decoding at the declared 22050 would
halve every figure, which would make `crumple2..5` +128 KB rather than +256 KB.

## Tasks

- [x] Add the pitch parameter; leave every existing call site untouched
- [x] Share the resample step between the mixer and the host tests
- [x] Wire rows 1, 4/5, 6, 7, 8 at every site that has a reference pitch
- [x] Add the `tarot2` sample; correct the "no tarot2 asset" comment
- [x] Add the materialize whoosh with the reference's frame gate
- [x] Answer the variant question with measured decoded-PCM figures
- [x] Assert the pitch reaches the voice, and that the eval ramp is 0.86, not 1.0

## Verification

- [x] `test_audio.c` — pitch stored verbatim, plain entry native, clamping
  (`0.1→0.25`, `9→4.0`, `0→1.0`, `-2→1.0`), and the shared step
  (`44100@1.0 = 65536`, `2.0 = 131072`, `0.5 = 32768`, `22050@1.0 = 32768`,
  monotonic in pitch, never 0)
- [x] `test_events_score.c` counts SFX in the pitched entry (strong, so it wins over
  the weak stub) and asserts the eval sound's pitch is 0.86 — the reference's first
  scored card — i.e. never the native 1.0
- [x] Assertion has teeth: reverting `eval_sound_pitch()` to 1.0 fails that case
- [x] Full host suite passes — `HOST_TEST_RC=0`, 76 suites, 0 FAIL
- [x] Golden frames unmoved — per-screen against `PSPalatro-PSP-latro-1-credits-golden`:
  menu 19 px over tolerance, ingame 0 px (budget 652 of 130,560), both `GOLDEN PASS`,
  distinctness OK. Expected: nothing here touches the draw path
- [x] Pre-merge gate passes — `PRE_MERGE_RC=0`: change record, context refs, asset
  gates, DISC_ID isolation, test reachability, clean PSP build, cppcheck,
  `make test-visual`, `make test`, memory budget 13,397 KB free (budget 11,776 KB —
  the new `tarot2` sample sits well inside it)

## Context sync

- [x] `docs/design/animation-timing.md` owns port durations and is unchanged; §3 of
  `docs/animation-requirements.md` is the row-level fidelity reference this closes
  rows against

## Notes

- **Row 3 is not wired, and it is not a pitch gap.** `draw_card` plays
  `card1` at `0.85 + percent·0.2/100` (common_events.lua:416), but the port has no
  `draw_card` sound at all — its only two `card1` sites are play-to-table
  (`events_score.c:113`) and the tarot flip-down. Dealt cards are silent; that is a
  missing-sound gap, not a missing-pitch one, and it needs its own row-level check.
- **`events_score.c:1810`'s `SFX_NEGATIVE` is left native.** It is the perishable
  countdown, not an edition apply, so `negative.ogg`'s 1.5 pitch from card.lua:443
  does not apply there.
- **The eval ramp is an alignment, not an identity.** The reference advances
  `percent` once per *shown eval text* (state_events.lua:633, :686, :785, :794), so a
  card that shows several texts advances further than one that shows a single text.
  The port's stages show exactly one eval sound per scored card, so it advances once
  per scored card — the common case matches, a multi-effect card lands a few cents
  flatter here, on a ramp whose whole span is 0.86 → 0.98.
- Volumes were left exactly as the port had them (the reference's `card1` and seals
  carry volumes the port chose differently). This record changes pitch only —
  altering the mix at the same time would make the feel diff unreviewable.
- `multhit2` (the reference's `x_mult` sound, vol 0.7) and `chips2` do not exist as
  separate ids; the port maps both roles to one sample, which is a family-collapse
  question for the same list as ask 2, not a pitch one.
- **CI on this branch is red for a reason outside the diff.** `PSP Build (native)`
  fails on its last step, `Upload EBOOT.PBP`, with GitHub's artifact storage quota
  (`Artifact storage quota has been hit`) while every build step in the same job —
  full game, TEST_MODE, card-render, RENDER_TEST EBOOTs — succeeds. It is repo-wide:
  `main`'s own run 35172218108 and PR #1493's run fail identically. Tracked by #1498.
- **The staged clang-format check realigned two blocks it touched.** The repo's
  `.clang-format` is LLVM/`BreakBeforeBraces: Attach`, while `audio_api.h`'s
  `enum SfxId` block and `audio.c`'s `g_sfx_paths` array are hand-aligned wider. Any
  edit inside those constructs makes `git clang-format --staged` propose a
  whole-block realignment, and the fast lane's rule is output-empty or fail, so the
  realignment is in this diff. Whitespace only; the host suite and the build ran
  again after it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
