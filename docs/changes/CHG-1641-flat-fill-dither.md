---
type: change
status: archived
area: project
tags: [chg, flat,fill,dither]
created: |
---

# CHG-1641-flat-fill-dither

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1641 |

## Context

#1635 reported three widget symptoms; the headline one — "some buttons show grid patterns
instead of solid fills" — is this change. `docs/audit/WIDGETS-1635.md` §3 C1 measured it three
levels deep: the shop felt's own pixels carry `11333300 11222200 22333300 11222200 …` in 8×8
tiles (R = 0x11/0x22/0x33 — three adjacent 4-bit levels in a Bayer lattice), the same lattice is
in the *stored* texels of `build/generated/tex_sidebar_bg.c`, so it ships in the EBOOT, and the
cause is that every texture goes through `convert_8888_to_4444_dithered()`.

Ordered dithering is the right tool for a gradient and the wrong one for a flat fill: the UI
palette (`#17191b`, `#121415`, `#2c3235`, `#323a3d` — sidebar spec §2) is not a multiple of 17,
so the Bayer offset moves a *constant* colour between two neighbouring levels on a 4×4 lattice.
The function's only guard, #1069's "already 4444-representable" fast path, fires on art whose
channels are multiples of 17 — not on this palette — and `src/quant.h`'s prose ("textures with
gradients") and `tools/texture_quant.py`'s claim that flat art is "byte-identical with and
without the dither pass" described an intent the code did not implement.

No golden could have caught it: the pattern is deterministic, so every recorded frame holds a
stable grid and no diff fires.

## Approach

**The rule: dither a texel only when it differs from the neighbours it is quantised next to.**
A group of equal texels has nothing local to reconstruct, so it takes the plain conversion —
`convert_8888_to_4444()` — exactly as the #1069 fast path does. Where a neighbour differs (a
gradient, an antialiased edge, a fill's boundary) the Bayer offset applies as before.

The neighbourhood is the texel to the left and above, carried as packed ABGR8888 words, and it
is passed *by the caller*: the C entry point gains two parameters instead of reading memory it
does not own, and the region's first column/row passes the texel itself, so an edge counts as
"no difference". `src/graphics.c`'s loader loop and the two bakers' image-level walk are the
callers; the convention is stated in `src/quant.h` and `tools/texture_quant.py`.

**The test is on the 8-bit value, not on the plain 4-bit level — and that is a deliberate
deviation from the audit's wording.** The audit's recommendation was "apply the Bayer offset
only where the pixel's plain level differs from a neighbour's". Taken literally that switches the
dither *off* over the runs it exists to smooth: a gradient spends up to 16 texels inside one
level. Measured on a 256×8 ramp (`r = x`, `g = 128`, `b = 64`), by longest run of one output
value — the banding the dither removes:

| rule | distinct values | longest run of one value |
|---|---|---|
| pre-#1641 (Bayer everywhere) | 32 | 1 texel |
| plain-level test | 31 | **16 texels** (banding back) |
| value test (this branch) | 32 | 2 texels |

On a flat fill of `#17191b` the same three rules give 4 distinct values (the lattice), 1, and
1 respectively. So the value test is what satisfies both halves of the criterion: flat fills take
one level, gradients still dither.

**The residual is the boundary.** A texel whose neighbour differs is dithered, so a flat fill
keeps a **one-texel** dithered fringe where it meets a different colour (and at the edge of an
art region, where the pow2 padding is the neighbour). That fringe is the same dither the texel
carried everywhere before this change, confined to texels that have a neighbour to compare
against. Over the whole baked set the new rule dithers **10.11 %** of texels where the old rule
dithered **17.95 %** (32 carrays, 4,460,544 texels); of what remains, 61,860 texels sit
next to a gradual (≤16-per-channel) neighbour — the gradients and antialiased edges the dither
is for — and 389,172 next to a step, which is the art atlases' own detail (the same texels the
old rule dithered too). A bound on the neighbour difference would drop the fringe; it was left
out to keep the contract one comparison, which the three-way parity check can pin.

**One contract, three paths — again.** GH #1326 exists because the runtime, the build baker and
the legacy baker drifted apart. So the rule moved in one change, together: `src/quant.c` +
`src/quant.h`, `tools/texture_quant.py`, both bakers' call sites (`tools/build_textures.py`,
`tools/convert_assets.py`) and `tests/unit/test_quant_parity.c` (+ its Python driver
`tests/unit/quant_ref.py`). The Python side gains an image-level entry point,
`rgba_bytes_to_abgr4444_dithered(raw, w, h)`, so the neighbourhood walk exists once per language
instead of once per baker; the structural half of the parity driver now requires exactly that
import, so a baker that forks its own quantiser still fails the suite.

**The Makefile needed a prerequisite.** `build/generated/tex_*.c` is regenerated when
`assets/manifest.json`, `tools/build_textures.py` or a PNG is newer than it — `tools/texture_quant.py`
was not on that list. An edit to the rule therefore rebuilt the runtime loader and left the stale
carrays (the felt, the panels) in place: the change would have reached some screens and not others.
`tools/texture_quant.py` is now a prerequisite of the manifest rule.

## Tasks

- [x] `src/quant.c` / `src/quant.h`: flat-fill test, neighbours passed by the caller
- [x] `src/graphics.c`: the loader loop passes left/up (and the texel itself at the region's edge)
- [x] `tools/texture_quant.py`: the same rule, plus the image-level entry point the bakers share
- [x] `tools/build_textures.py` + `tools/convert_assets.py`: call it; the selfcheck round-trips it
- [x] `tests/unit/test_quant_parity.c` + `quant_ref.py`: flat patch in the fixture, 16 phases
      asserted exact, and the property asserted on the shipped function directly
- [x] `Makefile`: `tools/texture_quant.py` added to the carray generator's prerequisites
- [x] Re-record the goldens whose screens this moves (`make golden-update`)
- [x] Teeth: each half of the contract mutated, suite fails, restored

## Verification

### The flat-fill property, asserted (the acceptance criterion)

`make -C tests/unit test_quant_parity && ./tests/unit/test_quant_parity`:

```
C runtime vs shared Python quantiser (repo root '../..')
  flat #17191b: 16/16 phases exact, 4/16 phases dithered when a neighbour differs
  dithered 2048 px: match
  plain    2048 px: match
  dither active on 897 px, fast path on 118 px (all exact)
  flat patch interior 196 px, 196 exact
OK: quantisation parity — src/quant.c == tools/texture_quant.py on 2048 px, 6 checks
```

Three independent assertions carry criterion 1: `#17191b` with equal neighbours is exact at
**all 16 Bayer phases** (a lattice would need at least two values); the fixture's 16×16 flat patch
is exact across its 196-texel interior (every phase, both languages, compared byte for byte); and
the same colour with a *differing* neighbour is still dithered in 4 of 16 phases, so the rule is a
neighbourhood test and not a switch that turns the dither off.

### The probe on the artefacts (not a golden diff)

`make golden-update` re-records the screens; a golden *diff* cannot see this class, because a
deterministic grid is stable in every frame. So the fix is measured on the pixels. Two probes,
both in the change record's terms:

**Baked carrays** — the texels that ship in the EBOOT, unswizzled out of
`build/generated/tex_*.c`, with the pre-#1641 rule recomputed from the source PNG for the "before"
column:

| carray, 8×8 tile | source texel | before (Bayer everywhere) | after (this branch) |
|---|---|---|---|
| `shop_inner_234x150` (96,64) | (31,50,48,255) | 4 values: `0xf221 0xf231 0xf331 0xf332` | **1 value: `0xf331`** |
| `sidebar_bg` (40,120) | (18,30,28,255) | 4 values: `0xf110 0xf111 0xf121 0xf221` | **1 value: `0xf111`** |
| `score_value_box_62x17` (8,4) | (31,50,48,255) | 4 values: `0xf221 0xf231 0xf331 0xf332` | **1 value: `0xf331`** |

The `shop_inner` tile is the flat fill behind the shop items; dumped as 8 rows of 8 it is now
`f331` in all 64 texels where it took four values in a 4×4 lattice before, and all 16 Bayer phases
are equal (a full 16-phase sweep of the tile, not a sample of it).

**Recorded frames** — `tests/integration/golden/<screen>_frame_120.raw`, the frame committed on
the base revision against the re-recorded one, 8×8 blocks classified as "pure 4×4" when the 16
phase means carry the block's variance (the audit's detector, same code both sides):

| screen | pure-4×4 blocks, whole frame | before → after |
|---|---|---|
| `shop` | 200 → **8** | (felt region x144-360 y136-248: 159 → **7**) |
| `blinds` | 1 → 1 | |
| `ingame` | 1 → 1 | |
| `run_setup` | 1 → 1 | |
| `menu` | 3 → 3 | |
| `settings` | 3 → 3 | |
| `credits` | 3 → 3 | |
| `cashout` | 1 → 2 | |
| `runinfo` | 2 → 2 | |
| `title` | 0 → 0 | |

The shop felt is the screen the audit reproduced the report on, and its own dump is the strongest
single before/after: the 8×8 tile at (224,136) of `shop_frame_120.raw`, which the audit quoted as
`113333 112222 223333 112222 …` (F/B/G/R nibbles), is now `113333` in all 64 texels — one level,
where it carried three channels' worth of Bayer lattice before.

The screens whose count does not move are the ones with no flat fill in that detector's reach: the
menu's buttons are drawn procedurally (the audit measured them conformant), and the counts that
stay at 1-3 are the same blocks before and after. The detector is a *phase-mean* test, so it also
flags a block that is row-constant with a vertical ramp in it — the shop's survivors at
(184,224), (232,240), (304,224) are exactly that (values like `133434 / 133535 / 143535` per row,
no within-row alternation), i.e. the item art's own shading, not a fill. `cashout`'s second block
is a fill's edge: `0b110d 080d0d …` (dithered, before) became `0d0d0d / 0c0c0c` in whole rows
(after), which is the two-tone step the fill has, again with no within-row lattice.

Every screen was recorded **and re-captured against its own anchor** by `scripts/golden-update.sh`
(`0 px over tolerance` on the second capture for every screen), and the sweep's `check_distinct.py`
finished with `10 screens, 10 distinct frames`.

**The committed anchors are recorded on the mainline, not on this branch — and that is a
requirement, not a preference.** The harness records `git describe --tags --always` of the tree it
captures in (`tests/integration/ppsspp_headless_smoke.sh`), and
`tests/unit/check_golden_fixtures.py` refuses any anchor that is not an ancestor of `github/main`
(#1252/#1339: a golden anchored off the line pins a frame the line cannot produce). A capture run
with the change *committed* on the branch therefore names a branch commit and turns `make test` red
— which is exactly what the first recording here did (`cce0f9fd`, `f0ab4d6f`). Every re-record that
has landed on this repo has the same shape: the anchor is a mainline commit, because the capture
ran with the work uncommitted on top of one.

So the frames in this change were captured in a scratch worktree detached at a mainline tip with
this change applied uncommitted: every re-recorded screen reads
`v0.14.2-1051-g1153c1d2` — a commit on `github/main`, **7 commits behind** it at the time of
writing — and `runinfo`, whose frame this change does not move, keeps its own anchor `e3a364bc`.
`python3 tests/unit/check_golden_fixtures.py` → rc 0, every anchor resolved and on the line, ten
screens mutually distinct.

The recording was done **twice** for this reason, and the second time is the one that ships:
`github/main` moved while the branch ran — 22 commits, then 24 more, then 13 more, several of them
draw-code changes (`src/ui/ui.c`, `src/ui/sidebar.c`, `src/screen/shop.c`, `src/text_effect.h`,
`src/ui/ui_cashout.c`, `src/screen/runinfo.c`, `src/ui/ui_run_setup.c`) — and a frame recorded on an
older tip is a frame the merged tree no longer draws. Merging and re-recording is the only way the
anchors describe the tree that lands; the last merge (`1153c1d2`) is the one the frames come from.

Re-measured against `github/main`'s committed frames, the probe gives the same shape as the table
above: shop 200 → **8** (felt 159 → **7**), credits 3 → 2, everything else unchanged, and the
audit's felt tile at (224,136) is `113333` in all 64 texels in the committed frame.

One capture was rejected and re-run: `ingame`'s second capture died before its dump
(`HARNESS FAIL: emulator exited before frame dump was produced` — the harness kills every PPSSPP on
the machine, and other sessions were capturing against the same emulator), so
`scripts/golden-update.sh` restored the previous anchor rather than keep an unverified one. The
re-run recorded and verified it (`0 px over tolerance`). That is the guard working, not a pixel
disagreement — the frame the rejected run had written was byte-identical to the one the re-run
wrote.

### Teeth

Each half of the contract mutated and the suite required to fail, in
`tests/unit/test_quant_parity` (host-only, seconds per run; the mutated sources backed up first and
the restored files verified byte-identical afterwards):

| # | mutation | breaks | verdict |
|---|---|---|---|
| — | none (control) | — | passes, as required |
| 1 | `src/quant.c`: the flat-fill guard deleted | the rule itself disappears from the runtime path | **FAIL** — 46 of 196 interior texels dithered; 4 of 16 phases off |
| 2 | `src/quant.c`: the guard tests the plain 4-bit level, not the value | the literal reading — the dither switches off over gradient runs inside one level | **FAIL** — C/Python parity, first differing pixel 14 |
| 3 | `src/quant.c`: only the left neighbour consulted | a vertical gradient goes undithered | **FAIL** — parity, pixel 128 |
| 4 | `tools/texture_quant.py`: the buffer helper passes no neighbours | the bakers' path loses the rule the runtime has | **FAIL** — parity, pixel 4 |
| 5 | `tools/texture_quant.py`: the "up" neighbour read from the row *below* | neighbour convention drifting between the two languages | **FAIL** — parity |
| 6 | `tools/convert_assets.py`: the baker defines its own `rgba_to_abgr4444_dithered()` | the #1326 structural check (a forked quantiser) | **FAIL** — `quantisation re-forked (#1326 regressed)` |

Five of those six are caught by the byte-for-byte C↔Python comparison alone, which is the point of
pinning the three paths together: 1 and 2 also trip the flat-patch assertions, 6 trips the
structural arm. The parity comparison is what makes the two *languages* agree; the flat-patch arm
is what makes them agree on the criterion.

A seventh mutant — swapping `left` and `up` in the Python call — was written, measured and
discarded: it is not a mutation at all. The rule asks whether the texel *equals both* neighbours,
which is symmetric, so swapping them changes nothing and the suite passes (correctly). It was
replaced by #5, which moves a neighbour to where it does not belong and is caught.

### Gates

On the merged tree (`github/main` @ `e3a364bc` merged into this branch):

| gate | result |
|---|---|
| `make test` | green (exit 0) — all host suites, including `test_quant_parity` |
| `bash scripts/pre-commit-checks.sh` (fast lane) | all PASS: `check-chg-record`, `check-conflict-markers`, `check-context`, `semgrep-check`, `clang-format (staged)`, `check-tex-manifest`, `check-doc-index`, `doc-status --check` (30.7 s) |
| `make check-dev-build` (CI's per-file `make profile` build) | green (exit 0) |
| `make check-textures` | `BYTE-IDENTICAL` — the regenerated carrays match the ones the gates compare |
| `python3 scripts/check-test-reachability.py` | no module lost reachability |
| `git clang-format --diff --commit <merge-base> -- src/ tests/ ':!src/generated'` | empty diff (CI's Code Style job) |
| `python3 scripts/check-doc-index.py` | `docs corpus ok` |
| `make golden-update` + the harness's own re-capture | exit 0, `0 px over tolerance` on every screen's second capture, `10 screens, 10 distinct frames` |

One `make test` run failed *before* the merge, on a sibling gate's timing budget
(`check-pre-push-hook`: "the hook cost 1025ms on a docs-only push — budget 1000ms"), with the
machine at a load average near 10 from other sessions' builds. Re-run unloaded it costs 372 ms and
389 ms, and the merged-tree run is green. It is a load-sensitive budget in `CHG-1639`'s gate, not
this change — named here so a reader who sees that red does not go looking in the quantiser.

## Context sync

- [x] `src/quant.h` / `src/quant.c` — the rule, the residual, and why the test is on the value
- [x] `tools/texture_quant.py` — the same prose for the Python half, plus the neighbour convention
- [x] `tests/unit/test_quant_parity.c` — the test's header states what the flat half pins
- [x] `Makefile` — the generator's prerequisite list and why it is there
- [x] `docs/ASSETS.md` — the quantisation row names the flat-fill rule beside the fast path
- [x] No other context file describes the quantiser's contract (`docs/` mentions of the dither are
      dated reports: `docs/performance_profile_2026-08.md`, `docs/audit/*`, `docs/changes/*`)

## Notes

- **`scripts/bake_frames.c` is deliberately untouched.** It is the retired background-swirl
  generator (#849): `make bake` writes `assets/anim_frames.bin`, which is never deployed and whose
  deployment the Makefile refuses. It has its own float dither over generated gradients, no flat
  fill in it, and the parity rule of #1326 does not cover it. Changing it would move nothing on
  screen.
- **The sibling findings are not this change:** #1642 (the sidebar chip node has no texture),
  #1643 (`COLOR_STEPPER_BG` written in RGB order into an ABGR word) and #1644 (the toggle is a
  button, not the library checkbox) are separate issues from the same audit and are untouched here.
  The chip row's *background* was still a lattice before this change and is flat after it.
- The goldens' `game_build` provenance is written by the recorder from `git describe` at capture
  time, which is the base commit of this branch's worktree.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
