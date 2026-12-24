# Golden-frame tests (ppssppautotests-style)

Deterministic pixel-exact smoke tests for PSPalatro, in the same spirit as the
PPSSPP team's [pspautotests](https://github.com/hrydgard/pspautotests): the
**game itself** writes its framebuffer at a fixed emulated frame, and the host
compares that dump byte-for-byte against a committed golden.

## Baseline status — map only in this public tree

**This public tree carries the golden harness and map (`golden.json`) but no
captured frames** (#2617). The development tree's 25-screen baseline was
refreshed in one pass on 2026-12-24 (`39b7e29a`); here, `make golden-sweep`
exits 3 `NOT RECORDED HERE` until a licensed local copy of the frames is placed.
The commands below describe the harness when frames are available locally.

- Run `make golden-status` before any sweep or re-record. It exits 5 when any
  screen is stale (a report, not a pixel verdict), 0 when all anchors are clean.
- Goldens stay diff-scoped for handoff (`make golden-scope`/`golden-fast`/
  `golden-update`); a full `golden-sweep` is release-only.
- Do not drip-feed individual re-records to silence a mismatch. After an
  intentional visual change use `make golden-update GOLDEN_UPDATE_ARGS='--screens
  "..."'`; for a deliberate whole-baseline refresh use `--all` from a runtime
  deployed from the current tree (`scripts/deploy-assets.sh <runtime-dir>`).
- `LANDING_GATE_ARGS=--no-pixels` remains an explicit skip for a machine without
  an emulator runtime; it is no longer the handoff default.

The rest of this document describes how the gate works when the baseline is
live.

## Files

| File | Purpose |
|---|---|
| `<screen>_frame_120.raw` | Committed golden: 480x272 RGBA (522,240 bytes), the frame-120 dump for that screen |
| `<screen>_frame_120.png` | Human-viewable preview (for @art-director / visual review) — asserted to decode to its `.raw` by `tests/unit/check_golden_fixtures.py` (#1728) |
| `golden.json` | Metadata: PPSSPP version/backend, frame index, RNG seed, tolerance, `build_number_screens` (the frames that draw the commit-count label), and a `screens` map with each screen's `sha256`/`game_build` provenance plus its curated `sources` list (see below) |

**Run `check_golden_fixtures.py` after committing a merge, not during it.** Its
provenance check names the last commit in `HEAD`'s history that wrote each `.raw`; while
a merge result is still uncommitted, a label brought in by the merged parent can look
clobbered against the pre-merge `HEAD`.
| `check_distinct.py` | Fails if two goldens are byte-identical — a gate whose goldens are all the same frame is not a gate |

Screens the gate covers by default (`GOLDEN_SCREENS` in the Makefile, as
`name:RENDER_TEST_SCREEN` pairs), with the files each one declares as its
`sources` (`golden.json`; see the next section for what that list is for):

| Screen | `RENDER_TEST_SCREEN` | Subject | Declared `sources` |
|---|---|---|---|
| `menu` | 0 | main menu (`GAME_STAGE_MENU`, the original single golden) | `src/screen/menu.c`, `src/screen/stats.c`, `src/ui/ui_high_scores.c`, `src/ui/ui_menu.c`, `src/sidebar.h` |
| `title` | 4 | boot splash — not a stage of its own, it is the `MENU_SPLASH` substage | `src/draw_ui.c` |
| `blinds` | 1 | blind select (the `DEBUG_WARP_STAGE` stage number) | `src/screen/blinds.c`, `src/ui/sidebar.c` |
| `ingame` | 2 | a dealt board | `src/screen/ingame.c`, `src/draw_gameplay.c`, `src/card_render.c`, `src/card_render_atlas.c`, `src/ui/sidebar.c`, `src/draw_deck_info.c` |
| `shop` | 3 | the shop | `src/screen/shop.c`, `src/draw_gameplay.c`, `src/card_render.c`, `src/card_render_atlas.c`, `src/ui/sidebar.c` |
| `run_setup` | 5 | run setup (deck/stake select) — the `MENU_RUN_SETUP` substage of the menu stage, entered through `ui_menu_enter_run_setup()` | `src/ui/ui_run_setup.c`, `src/draw_ui.c` |
| `settings` | 6 | settings — the `MENU_SETTINGS` substage of the menu stage | `src/ui/ui_settings.c`, `src/draw_ui.c` |
| `credits` | 10 | credits / about, a menu subpage | `src/screen/credits.c` |
| `cashout` | 7 | the cash out panel — `GAME_SUBSTAGE_INGAME_WON`, a substage of the ingame stage, so it carries the ingame sources plus its own module | `src/ui/ui_cashout.c` plus the `ingame` row's list |
| `runinfo` | 8 | run info — the `GAME_SUBSTAGE_RUN_INFO` layer over the shop (what SELECT opens), so it carries the `shop` row's list plus its own module | `src/screen/runinfo.c` plus the `shop` row's list |

The table above lists the original ten; `GOLDEN_ALL_SCREENS` in the Makefile (line 1250) is
the list of record and carries all 25 committed goldens — the fifteen additional
rows are `booster`, `stats`, `collection`, `collection_list`, `collection_detail`,
`challenges`, `profile`, `options`, `language`, `high_scores`, `pause`,
`booster_hand`, `won_end`, `lost_end` and `deck_info` (each with its committed
`<screen>_frame_120.raw`/`.png` and its entry in `golden.json`).

## Sequence frames (off-frame-120)

In addition to the 25 frame-120 goldens, the directory carries 9 frames dumped
at other indices of the same 200-frame deterministic loop, named
`<screen>_f<NNN>.raw` (`ingame_f008/f012/f020/f040/f048/f072`,
`scoring_f024/f028/f036`). They capture intermediate states (card dealing,
scoring traversal) and use the same render-test screen as their frame-120
counterpart. Six of them carry sha256/game_build provenance in `golden.json`'s
`sequences` map; the remaining three (`ingame_f040/f048/f072`) are raw-only
sweep captures used by `golden-seq`/sequence checks and are compared by byte
match the same way. They are *not* part of the default `GOLDEN_SCREENS` gate
(`make golden-seq ...`), so a change to them does not block plain
`make golden-test`.

Adding a screen is three edits: a `RENDER_TEST_SCREEN` branch in `src/main.c`
(or none at all, if the screen is an existing stage), one `name:number` entry in
`GOLDEN_SCREENS`, and one `sources` list in `golden.json` (the checker refuses a
screen without one), then `make golden-update`.

A screen that is a **substage** (`title`, `run_setup`) has no stage number that
lands on it, so it needs a branch. Enter it through the same call the player's
button makes — `ui_menu_enter_run_setup()` for run setup (#1430) — rather than
assigning `sub_stage` directly: the screen reads run/setup state, and a selector
that skipped the reset would freeze a frame the player never sees.

## The per-screen source map, and the "presumed stale" report (#1600)

Each screen in `golden.json` declares `sources`: the files whose change moves
*that screen's* frame. `tests/unit/check_golden_fixtures.py` prints, on every
run and with no runtime, the commits since that screen's **anchor** that touch
them:

```
  declared sources since each anchor (#1600 — reported, never a gate):
    ingame     14 commit(s) since its anchor touch its declared sources — PRESUMED STALE
                 04742a17 fix(anim): one owner for the money count-up, so cashout counts up too (#1591)…
                 … and 9 more
                 re-record with `make golden-update GOLDEN_UPDATE_ARGS='--screens "ingame:2"'` where a runtime exists
    settings   0 commits since its anchor touch its declared sources
```

A screen printed as **presumed stale** is one whose drawing code moved after the
frame was taken and nobody re-recorded — the shape #1534 spent a session
attributing by hand (`5c26290d`, #1571's `Play`/`Discard` label, moved the
`settings` frame 2,616 px out of tolerance). The report names the commit instead
of leaving an age to interpret.

**It is reported, never failed, and that is a decision** (recorded in
`docs/changes/CHG-1600-golden-source-drift.md`): clearing the flag means
re-recording, which needs a runtime CI does not have, so a gate here would be red
for every UI PR with no CI-side fix and would have to be waived every time. What
*does* fail is a record that cannot be reported on at all: a screen with no
`sources`, an empty or non-list one, or an entry naming a path this tree does not
have — a map that names a file nothing matches would print "0 commits" for a
screen whose file had been renamed away, and a missing report reads exactly like
a clean one.

Two properties are worth knowing when reading the list:

- **It is curated, not derived.** The port's draw path is not statically the
  screen's file, so the list is a judgement. The rule for admission is
  *specificity*: a file belongs to a screen when its change moves that screen and
  not the whole set.
- **The list is closed by `check_golden_fixtures.py` (#2565).** A `src/` file that a
  declared source reaches — a `.c` whose functions a declared source calls, or a `.h`
  a declared source includes — must be declared for a screen, or on
  `shared_infra` (it moves every screen), or on `no_frame` (it cannot move one). The
  check names anything in no bucket, with the declared source that pulled it in, so
  the fix is a data edit rather than an investigation. `--propose` prints the same
  list with the screens each file's callers belong to.
- **Shared draw code is deliberately absent** — the `shared_infra` list in
  `golden.json`, and the list is the authority: it is not restated here, because the
  restatement is what drifted. It holds files that span screens (the draw core, the
  UI core, the stage background and tint, the global headers). #2602 makes the
  scope consult the frame-source closure: a shared file claims the screens whose
  declared sources reach it, global headers (`global.h`, `draw_api.h`) still claim
  all 25, and a shared file reached by no screen claims none. Before #2565 this list
  lived in `scripts/golden-fast.sh`, and its four entries were not the six this
  paragraph named, so a change to the stage background swept nothing. It is map data
  now, and both the scope and the check read it from there.

  **Escape hatch for a provably harmless diff:** if the closure claims screens
  but the change cannot move their frames (for example a comment-only edit in a
  shared file), compare an explicit named set instead of the widened one:
  `make golden-sweep GOLDEN_SWEEP_ARGS='--screens "menu:0 shop:3"'` (or
  `make golden-test GOLDEN_SCREENS='...'`), and record the reason in the change
  record. Do not weaken the map to silence the closure.
- **`no_frame` is a claim the source checks.** A file listed there must reference no
  draw symbol and write no card transform, which is what the check enforces; a file
  that does is told to be declared instead. The remainder is a judgement recorded in
  the data, where it can be read — not one implied by absence.

Because the map is file-level, the report is a *presumption*: a commit that
touches a screen's file without moving its pixels (a comment) still flags it. That is the price of not needing a runtime, and the
reason the verdict is a report.

## Build-number screens (#2567)

The build number is `git rev-list --count HEAD`, and the menu and title frames
draw the version label into their pixels. Those screens are named once, in
`golden.json` under `build_number_screens`. When the commit count at the tip
differs from the base being compared (or from a golden's anchor, for the stale
report), both screens are treated as changed even when no source path moved:
`golden-scope`, `golden-fast` and `golden-update` include them with a
build-number reason, and `check-golden-stale.py` reports them stale for the
build-number reason rather than "0 commits since the anchor". A docs-only diff
with an unchanged commit count still compares zero screens; a committed docs
change moves the two build-number screens.

## The preview is asserted, not decorative (#1728)

The `.png` beside each `.raw` is the only half of a golden a human can read without a
decoder — the one review path @art-director has. It was the one half nothing checked:
the harness compares captures with the `.raw`, and `check_golden_fixtures.py` compared
the record with the `.raw`, so a re-record that skipped the preview left a document that
quietly misdescribed a shipping frame. Two of the original ten had drifted that way (`blinds`
194 differing pixels, `shop` 484, each dated to a `.raw` re-record that did not rewrite
its preview), and `make test` was green throughout.

`tests/unit/check_golden_fixtures.py` now decodes every preview and compares it with its
committed `.raw`: missing, undecodable, the wrong size, or a different frame all fail.
Two properties are deliberate:

- **RGB, never RGBA.** The dump's alpha channel is 0 where the preview's is 255, so an
  RGBA equality would fail on every preview and be turned off. Compare the first three
  bytes of each pixel; the alpha carries no information about the frame.
- **No Pillow.** The checker reads the PNG with `zlib` + `struct` (it agrees with
  Pillow pixel-for-pixel on the committed set, measured), because the harness's own
  preview writer is best-effort: it is a PIL snippet wrapped in `|| true`, so a
  re-record in a checkout without Pillow rewrites the `.raw` and silently leaves the
  old preview behind — which is one way this drift happens.

**Fixing a stale preview needs no runtime.** The `.raw` is the truth and the preview is
derived from it, so regenerate the preview with the encoder the harness already uses —
the `--update-golden` path in `tests/integration/ppsspp_headless_smoke.sh`:

```python
from PIL import Image
raw = open("tests/integration/golden/<screen>_frame_120.raw", "rb").read()
Image.frombytes("RGBA", (480, 272), raw).convert("RGB").save(
    "tests/integration/golden/<screen>_frame_120.png")
```

Then confirm with `python3 tests/unit/check_golden_fixtures.py` (rc 0, `0 differing
RGB` for that screen). A re-record also rewrites the preview, but it needs a runtime and
moves frames that are not otherwise in question.

## How it works

1. Build the game with the render-test harness on plus a screen selector:
   `make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=<n>`.
   `RENDER_TEST` boots straight to one screen (stage/substage set by
   `RENDER_TEST_SCREEN`, default 0 = menu) and runs a **fixed 200-frame
   loop with a fixed RNG seed** (`game_util_rng_seed(123456789u)`); at frame 120
   `assetpoc_dump_sweep` writes `ms0:/PSP/GAME/PSPalatroBGTest/frame_base.raw`.
   The frame index and RNG are deterministic, but `g_real_time_sec` is sampled
   from the RTC once per frame in non-`HOST_TEST` builds
   (`src/draw_core.c:929-943`) and feeds ambient motion (`src/idle_motion.c:58`),
   so the frame-120 dump is wall-clock contaminated and is **not** byte-identical
   run to run. Removing that contamination is tracked by #2294; until it lands,
   `golden-sweep.sh` keeps its retry-once safety net and the version-label
   provenance in `golden.json` stays build-specific.
2. `tests/integration/ppsspp_headless_smoke.sh` (golden mode, `--screen <name>`)
   boots that EBOOT headless in a **hermetic PPSSPP config dir**, waits for the
   dump, kills the emulator, and compares the dump against
   `<screen>_frame_120.raw` with a small per-pixel tolerance (default: max
   8/255 per channel on ≤ 0.5% of pixels).

`make golden-test` loops the set with one screen per boot (build with screen
*n*, compare, next), which costs ~35s per screen. For a scope, `make golden-sweep`
uses the one-boot batch path by default (`render_batch.txt` + BSS/application-data
snapshot; see "Sweeping every screen" below); `--no-batch` keeps the historical
one-boot-per-screen lane. `GOLDEN_SCREENS=shop:3 make golden-test` runs one.

## Running

```sh
make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=0

bash tests/integration/ppsspp_headless_smoke.sh \
  --eboot EBOOT.PBP \
  --screen menu \
  --runtime <known-good deployed game dir> \
  --home /tmp/smoke-home
```

`--screen` picks both the golden (`<screen>_frame_120.raw`) and the `golden.json`
provenance record; it must match the `RENDER_TEST_SCREEN` the EBOOT was built
with, or the comparison is against the wrong screen's frame.

`--runtime` must be a **known-good deployed game directory**: flat assets plus
the `Balatro.exe` archive (what `make deploy-ppsspp` produces on a fully
provisioned machine — e.g. `~/.config/ppsspp/PSP/GAME/PSPalatro/`). The game
fails init without the `.love` archive, so a runtime without `Balatro.exe`
makes the test **SKIP** (exit 0) rather than fail — reasonable for a local
convenience run, but a gate must never read "could not run" as "passed".

Pass `--require-runtime` in any gate: an unrunnable check then fails (exit 2)
with a message naming the missing piece, instead of silently exiting 0.
`scripts/verify-loop.sh` passes it.

Exit codes: `0` pass/skip · `1` golden mismatch (strict) · `2` harness error —
covering no dump, emulator crash, bad args, a missing/unusable runtime under
`--require-runtime`, an EBOOT built without `FRAMEBUFFER_DUMP`, and a golden
whose `golden.json` provenance disagrees with the golden file itself.

## Screens the gate covers

`RENDER_TEST_SCREEN` accepts `blinds` (1), `ingame` (2) and `shop` (3) — the
`DEBUG_WARP_STAGE` stage numbers — and the frame-0 warp reaches them (a boot log
shows `stage: BLINDS` plus a render event with the blind's own data). All three
are in `GOLDEN_SCREENS` now: each boots, runs the full 200-frame loop and writes
its frame-120 dump.

They were excluded until #1350/#1357 fixed the wedge that made an unresolvable
`runtime_png` fatal to the draw frame. Before that, entering a stage **stalled
part-way in**: `debug.log` stopped mid-frame (frame 18 for blinds), the frame
counter never advanced again, no dump was ever written, and the harness burned
its whole timeout and exited 2 — so adding one to `GOLDEN_SCREENS` turned a green
gate red for the wrong reason. What keeps the expansion honest now is
`check_distinct.py` over the whole set: a warp that silently renders the menu
fails the gate instead of passing it.

## Regenerating goldens (intentional visual changes)

```sh
make golden-update                              # every screen in GOLDEN_SCREENS
make golden-update GOLDEN_SCREENS=shop:3        # just one screen
```

For each screen this overwrites `<screen>_frame_120.raw` with the fresh capture,
regenerates `<screen>_frame_120.png`, and **re-syncs that screen's
`sha256`/`game_build` in `golden.json`** (leaving `golden.json` byte-untouched
when the frame did not actually change — no provenance churn). Commit all the
regenerated files together. For more than one screen the record pass and the
verification pass each use the #2596 one-boot batch capture path (#3041): one
PPSSPP boot records every requested screen, and (unless `--no-verify`) one more
boot verifies them all. Pass `--no-batch` to force the per-screen lane; a batch
capture that cannot run falls back to it automatically, and a screen whose
second capture disagrees still restores only its own anchor and provenance
entry. The preview regeneration is best-effort — a PIL
snippet that exits 0 without Pillow — so check the pair landed:
`check_golden_fixtures.py` fails if a preview does not decode to its `.raw`
(#1728, and see "The preview is asserted, not decorative" above). Regenerate
whenever a change intentionally alters the rendered screen (art, layout, fonts,
lighting). A **mismatch is the signal to look** — regenerate only after
confirming the change is intentional (have @art-director review the new preview
first).

The update path also runs `clang-format` over `golden.json` before it returns
(`$CLANG_FORMAT` if set, else `clang-format` on PATH). The fixture sits under
`tests/`, inside the repo's style pathspec, and the writer's own `indent=2`
serialisation is not clang-format's style — 3,738 B against the committed
3,932 B for the same document, because clang-format also breaks the long
`capture_mechanism`/`ppsspp_backend` values onto their own line. Without that
step a capture left the tree dirty against the style check until someone
reformatted by hand (#1440). If no formatter is on PATH the run says so and
leaves the writer's style in place — format it before committing. CI's Code
Style job pins clang-format 22.1.8; `checks/pre-commit` warns when the local
version differs.

`golden-update` ends by running `check_distinct.py`, which fails if any two
goldens are byte-identical: if the capture were silently rendering the menu for
every screen, the freshly written goldens would all be that menu frame, and the
gate would be comparing screens against themselves forever after.

Normal (compare) runs also check `golden.json`'s recorded `sha256` for the screen
being compared against the golden file itself, and **fail (exit 2) before booting
the emulator** if they disagree or if the screen has no provenance record:
a golden whose provenance cannot be trusted cannot be compared against
meaningfully. This is not hypothetical — a bad merge once resolved
`menu_frame_120.raw` from one parent and `golden.json` from another, so the
recorded `sha256`/`game_build` described a frame that was never shipped, and
nothing noticed for several commits.

## The version label does not move the goldens

The menu (`src/ui/ui_menu.c:185`, top-right) and the splash (`src/draw_ui.c:756`,
bottom-centre) draw the build's `VERSION_SHORT` into the frame, and the build
number is derived from the commit count (`AGENTS.md` → Versioning), so the label
differs on every commit. It needs no regeneration, because the comparison is a
per-pixel **tolerance** compare, and a label whose text changed moves far fewer
pixels than the budget allows. Measured on build `v2496_8aab42f5`. The anchors each screen was recorded on
(`game_build` + `sha256` per screen, currently spanning `v0.14.2-1051`..`v0.14.2-1705`
and beyond) live in `golden.json` under each screen's and each sequence's entry:
treat that file, not this prose, as the record of which build a frame came from.

| screen | pixels over tolerance | budget (0.5% of 130,560) | headroom | max channel diff |
|--------|----------------------|--------------------------|----------|------------------|
| menu   | 16                   | 652                      | 40x      | 74               |
| title  | 188                  | 652                      | 3.5x     | 115              |
| blinds | 0                    | 652                      | exact    | 0                |

Those measurements predate the runtime TTF font work (#2951); on the
2026-12-24 refreshed baseline (`v0.15.0-216-g39b7e29a`, #3031) the verification
capture showed `menu` at 104 px over tolerance (inside its 652 px budget) and
the other 24 screens at 0 px. Treat the table as historical provenance, not a
current guarantee.

`blinds` is the control: zero pixels differ, so the label is the *entire*
difference on the two screens that carry it. `title` is the worst case because
its label is centred, so a shorter string (`v0.14.2` → `v2496`) shifts both
halves. The label grows a character again at five digits (build 10000), the same
order as the two-character change measured here.

So the number is **provenance**, never a comparison input: `game_build` in
`golden.json` records the build the golden came from, and `DISC_VERSION` in
`PARAM.SFO` records the build you are running — but no golden is regenerated
because the number moved. Regenerate when the screen's *layout* changes; that is
what the tolerance is for (it absorbs rasterisation noise and text-length
changes, not moved buttons).

Pinning the label to a fixed string in `RENDER_TEST` builds was considered
(#1402) and rejected: it would make the golden a frame that renders text no
shipping build ever shows, to solve a problem measured 3.5x-40x inside budget.
CHG-1402 has the numbers and the reasoning.

## One capture per machine (#2580)

The harness kills PPSSPP host-wide (`scripts/close-ppsspp.sh` ends in
`pkill -x ppsspp`), so two captures on one machine kill each other. `golden-sweep`
always refused with a BUSY line, but `golden-test` — the cheapest, most-documented
single-screen command — took no lock, so with several sessions running the command
that looked safest was the one that got shot. `golden-update` was worse: a killed
capture during a re-record writes a bad golden.

All of them now take the same lock through `scripts/lib/golden-lock.sh`
(`ppsspp_headless_smoke.sh` acquires it, `golden-sweep` holds it once for the whole
sweep and passes it down so parallel workers do not serialise). The lock is a
directory under `~/.cache/psp-latro/golden-capture.lock`, carrying the holder's
pid, cwd, label and start time, so a refusal names the session to wait for
instead of saying "retry later". A lock whose holder is gone is reclaimed.

**A restart is not a verdict.** The run that filed the issue had attempt 1 killed
by a sibling session; the retry was then compared and reported as a 3.18% pixel
regression (4,154 px against a 652 budget). A capture that had to restart is not
evidence about rendering, so `golden_verdict_exit` turns a *mismatch after a dead
attempt* into could-not-audit (exit 2) rather than a failure (exit 1). A clean
mismatch is still exit 1 — the distinction is "we never got a clean picture"
versus "the picture is wrong".

Measured on a clean re-run of `menu`: 7 px over tolerance, inside the 40x headroom
this document records above.

## CI wiring

**No workflow runs the goldens today.** Actions is off in this repository by decision
(#2577, billing stays off), so a PR shows no checks and the CI step this section used to
describe under `workflow_dispatch` has never existed in the workflow. A public repository
gets Actions on by default (#2610), so the surface is near-future rather than current.

When it exists, the public job cannot compare a frame: CI has no `Balatro.exe` (the `.love`
archive is gitignored and the game data is licensed), and #2617 decided the frames do not
publish. The mode to use is `tests/unit/run_check_phase.sh --public-ci`, or
`make -C tests/unit check-phase PUBLIC_CI=1`:

- on a **map-only** tree it names the exclusion —
  `Pixels: NOT RECORDED — no licensed copy in CI (no assertion made)` — and exits 0 for the
  host outcome, so a fork's PR is not red for a tree shape it did not choose;
- a **failed** check still exits 1: a broken map, a stale anchor, a bad style and a failed
  host test are findings, not non-assertions;
- an **absent** map still exits 3: the map judges made no assertion either.

The flag is off by default. A checkout with a licensed copy keeps the honest exit 3 from the
pool, and `make golden-test` / `make golden-sweep` remain the only pixel verdicts.

## Running it locally

```sh
make golden-status      # runtime-free preflight; run before any sweep/re-record
make deploy-ppsspp      # once: flat assets (+ the archive IF `Balatro V0.11/game.love` exists)
make golden-test        # build + boot + compare every screen (exit 1 on mismatch)
make golden-update      # regenerate after an INTENTIONAL visual change
```

`deploy` ships `Balatro V0.11/game.love` as `Balatro.exe`, but that file is
**gitignored and absent from a fresh checkout** — so a new worktree's deploy produces a
runtime without an archive. It says so loudly now (a WARNING naming both the missing path
and this section) and still exits 0, because deploy is also used for EBOOT/asset work that
never boots the game. Either put a licensed copy at `Balatro V0.11/game.love`, or point
`GOLDEN_RUNTIME` at a deploy dir that already has one:

```sh
ls ~/.config/ppsspp/PSP/GAME/PSPalatro*/Balatro.exe   # which deploy dirs have the archive
make golden-test GOLDEN_RUNTIME=~/.config/ppsspp/PSP/GAME/PSPalatro-<worktree-with-it>
```

The runtime's flat assets must also come from the current tree: before
recording a golden, run `make deploy`/`make deploy-ppsspp` (or
`scripts/deploy-assets.sh <runtime-dir>`) so a newly added texture — such as
`splash_square.t8` from #2688 — is present. Otherwise the game silently takes
its procedural fallback and the capture records a fallback frame instead of the
shipped render (#2859).

`make golden-test` builds the EBOOT with `RENDER_TEST=1 FRAMEBUFFER_DUMP=1
RENDER_TEST_SCREEN=<n>` on the same invocation as the build (the flag stamp
re-evaluates on every `make`, so a separate flagless build would ship a binary
with no dump in it), then runs the harness with `--require-runtime
--mismatch-exit 1` once per screen, and finally checks the goldens are pairwise
distinct. `GOLDEN_RUNTIME` defaults to this worktree's own deploy dir; override
with `make golden-test GOLDEN_RUNTIME=/path/to/game/dir`. Budget ~90s per screen
(a rebuild plus a ~35s boot) — ~37 minutes for all 25 in `GOLDEN_ALL_SCREENS`, which is why
`GOLDEN_SCREENS=<name>:<n>` exists for iterating on one screen.

### Sweeping every screen (#1530)

Before sweeping, run `make golden-status`: the public tree publishes no golden
frames, so a sweep exits 3 `NOT RECORDED HERE` until a licensed copy of the
frames is placed locally. With a local record, a serial `make golden-sweep` uses
**one-boot batch capture** (#2596/#3041) by default: one PPSSPP boot renders every
screen in scope, restoring the application data/BSS snapshot between screens,
and each frame is then compared through the normal provenance/compare path. This
cuts the 3-screen `blinds:1 ingame:2 shop:3` scope from ~165s to ~33s; pass
`--no-batch` to force the historical one-boot-per-screen lane. A failing screen
still retries through that per-screen lane. `--jobs N` keeps the parallel
per-screen lane.

`make golden-test` loops `GOLDEN_SCREENS` under `set -e`: the **first** mismatch aborts the
batch, so the screens after it are never compared, and a capture hiccup on screen 2 hides
screens 3-8. `make golden-sweep` runs the same comparisons one screen per invocation and
reports each verdict from its own `compare_<screen>.json`:

```sh
make golden-sweep                                   # every screen in GOLDEN_SCREENS
make golden-sweep GOLDEN_SWEEP_ARGS="--check-only"  # CLEAR/BUSY only, takes nothing
make golden-sweep GOLDEN_SWEEP_ARGS="--screens menu:0"
```

Exit 0 = every screen matched · 1 = a mismatch or capture failure · 2 = the sweep could not
run. It **refuses to start while another capture is in flight** (exit 2, never 0): the
harness calls `scripts/close-ppsspp.sh`, which terminates every PPSSPP on the machine, so two
sessions capturing at once destroy each other's runs and both report `emulator exited before
frame dump was produced` — which reads as a broken screen. A runtime without the licensed
archive is likewise exit 2, named as a prerequisite rather than reported as eight screen
failures. `GOLDEN_SCREENS` is read from the Makefile, so the list stays defined once.

Run output — the captured raw, diff stats and previews — lands in
`tests/integration/golden/artifacts/` (one `compare_<screen>.json` per screen),
which is gitignored, so a run leaves the
tree clean. (It used to be a tracked file, merely because a sample got
committed once; it is regenerated on every run and was never a maintained
record.)

## Known limit — resolved (PSP-22): the golden is now a true pixel golden

The framebuffer base in `src/main.c` was convention-agnostic:

```c
const char *base = (const char *)(0x04000000u + ((uintptr_t)graphics_get_draw_buffer() & 0x00FFFFFFu));
```

…but plain CPU reads of emulated VRAM come back all-black under PPSSPP: the GE
renders into host GPU memory (Vulkan/GL), so the emulated VRAM the CPU reads
never receives pixels. (The SDL build additionally ignores `--graphics=software`,
so the software renderer — which would draw into emulated VRAM — is not
available here.)

**Fix (PSP-22):** `assetpoc_dump_sweep` now reads the framebuffer through a GE
block transfer. `sceGuCopyImage` copies the visible 480x272 region (in two
136-row chunks, to fit the free VRAM above the three 512x272 buffers) into a
VRAM scratch. On PPSSPP that block transfer makes the framebuffer manager copy
the host-side frame into emulated memory (`NotifyBlockTransferBefore` →
`ReadFramebufferToMemory`), after which the BTE copies the pixels to the scratch
and the CPU streams it out. On real PSP hardware the same BTE copies within
VRAM and the CPU reads the same scratch — one code path, both targets.

Verified: every screened stage is anchored — the committed goldens are the byte-exact
frame 120 of the deterministic loop for all 25 screens in `GOLDEN_ALL_SCREENS`,
identical across independent headless runs; BG_TUNE_SWEEP variants each produce measurably
different dumps, so the capture is live.

Read the anchor from `golden.json`, not from this prose: it is the machine-readable record
of each screen's `sha256` and the `game_build` it was captured on, and the set can span
more than one build. A hand-copied sha or build string is wrong the moment a screen is
re-anchored or added, which is what happened here — this paragraph named the retired
`v0.14.2-360-g87b1e043` build after CHG-023 re-anchored the frames, and CHG-1358 corrected
it when #1359 added the stage screens. `make golden-update` rewrites a screen's golden and
its recorded `sha256`/`game_build` together.
