---
type: doc
status: done
area: project
tags: [chg, golden, gate, 2480]
---

# CHG-2480-golden-in-gate

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`scripts/pre-merge-check.sh` ended at step 2b and then said so out loud:

```
  ⚠️  NOT checked by this gate: the rendered frames. Nothing here compares a
      frame against a golden (#1511) …
```

The only pixel verdict was a manual `make golden-test` in a worktree with a
deployed runtime, and nothing required a merger to run it. So the baseline could
rot while every gate stayed green.

Measured on this branch (base `f8d00f12`, runtime
`$HOME/.config/ppsspp/PSP/GAME/PSPalatro`, PPSSPP v1.20.4):

| Screen | Result | Reading |
|---|---|---|
| `menu` | PASS | 8 px over tolerance |
| `title` | PASS | 245 px over tolerance |
| `blinds` | **FAIL** | 1,282 px over tolerance, max channel 221 — identical on both attempts |
| `ingame` | PASS | 0 px over tolerance |
| `shop` | **FAIL** | 1,793 px over tolerance, max channel 255 — identical on both attempts |
| `booster` (issue measurement) | **FAIL** | 4,535 px over tolerance, identical before and after an unrelated change |

And the runtime-free fixture checker reported **14 of 25 screens presumed stale**:
`blinds` and `shop` had 15 commits since their anchors that touch the code that
draws them, `booster` 11, `menu` 7, `ingame` 2. None of that was visible to a
merge.

The repo already had the pieces: `scripts/golden-fast.sh` (#2262) derives the
must-run set from the branch diff intersected with each screen's declared
`sources`, and `tests/unit/check_golden_fixtures.py` (#1600) already measures
source drift from each anchor and never fails on it. What was missing was the
composition and a verdict a merge could act on.

## Approach

**Shape 2: compare only the screens the branch can move, plus the existing
stale-anchor report.** Shape 1 (full 25-screen sweep on every merge) and shape 3
(anchors only) were measured rather than assumed — see `## Verification` — and
cost 25 captures or no pixel verdict at all respectively.

The scoping is not re-implemented. `scripts/golden-gate.sh` calls
`scripts/golden-fast.sh`, which owns the diff ∩ `sources` rule, the shared-infra
deny-list (`src/graphics.c`, `src/ui/ui.c`, `src/ui/ui_common.c`,
`src/draw_core.c`) and the core set (`menu/ingame/shop/blinds/cashout`). The
deny-list is what keeps a change to shared draw code from being scoped down to a
subset it can move all of.

**The anchor half is runtime-free and reuses the fixture checker's own map.**
`scripts/check-golden-stale.py` imports `recorded_anchor_sha`, `source_problems`,
`source_drift` and the integration resolver from
`tests/unit/check_golden_fixtures.py`, so there is no second definition of
"stale" and no second candidate list for the integration line (#2462). The bound
is **0 declared-source commits since the anchor** — the definition the #1600
report already prints as "presumed stale". Any commit that draws a screen after
its golden was recorded makes that screen stale. It is configurable
(`GOLDEN_STALE_BOUND`) for a lane that deliberately freezes goldens, but the
default is the strict one because the measured rot is exactly what a looser bound
would hide.

**Four outcomes, kept distinct.** `scripts/lib/verdict.sh` gains one row for
`check-golden-gate`: `0 ok`, `1 findings`, `2 could-not-audit`, `5 stale`. The
gate step maps them as:

- `ok` → PASS.
- `findings` → **FAIL**. A committed frame that no longer matches is a blocker,
  so this is deliberately stricter than the shared `findings → warn` mapping
  used by advisory checks such as the unmerged-branch audit.
- `stale` → WARN, printed as "STALE (not a pass)". Pixels matched, but an
  in-scope anchor's drawing code moved since the frame was recorded.
- `could-not-audit` → **FAIL**. No runtime, no comparison: never a pass. This is
  the #2462 third outcome, not a soft warning.

**A failure names its kind.** A pixel mismatch on a stale anchor means the frame
moved with its source, and the fix is to re-record. A pixel mismatch on a clean
anchor means the frame moved for a reason the source map did not predict, and the
fix is to inspect before touching the baseline. The gate prints
`kind: STALE ANCHOR` or `kind: PIXEL` per failing screen, because those are
different repairs.

**The stale verdict is scoped; the stale report is not.** A screen this branch
cannot move is not this merge's baseline. The report still prints it (and
`make test` prints the full list), but only in-scope stale anchors can return
exit 5. Out-of-scope screens are named in a note so the rot is visible without
making every merge wait for all 25 captures or blocking on a screen it cannot
affect.

**Re-record, because the gate cannot pass without it.** The re-record rule in
the ticket is "only if required to make the baseline sound, and commit source
before golden". `blinds` (1,282 px) and `shop` (1,793 px) failed both attempts, so
their committed frames no longer describe their build; `menu` (8 px) was in scope
and stale. All three were re-recorded and verified (`make golden-update`, which
re-captures each new anchor and reverts on disagreement): blinds and shop then
read 0 px, menu 30 px within tolerance. Every source commit that moved them was
already on `github/main` before the new goldens were written, so source precedes
golden.

`ingame` was also in scope and stale, but its capture was **byte-identical** to
the previous frame. The recorder deliberately keeps the old `game_build` in that
case, so the stale label is still reported; re-recording cannot change it
without fabricating a frame the build did not produce. It is reported, not
rewritten. No other screen was re-recorded: `booster` and the other out-of-scope
stale screens are reported, not silently rewritten.

## Tasks

- [x] `scripts/check-golden-stale.py` — runtime-free per-screen anchor drift,
      JSON for the gate, exit `0/5/2`, bound 0 by default
- [x] `scripts/golden-gate.sh` — compose stale report + runtime check +
      scoped `golden-fast`, classify failures as stale vs pixel
- [x] `scripts/lib/verdict.sh` — `check-golden-gate` rows for `0/1/2/5`
- [x] `scripts/pre-merge-check.sh` — step 2c wiring, four outcomes, summary
      wording, and the stale-baseline warning beside "merge-blocking checks
      passed"
- [x] `tests/unit/check_golden_gate_selftest.sh` + Makefile target — all four
      outcomes, both failure kinds, no runtime, no integration ref
- [x] Re-record the in-scope stale/failing screens that moved (`blinds`, `shop`,
      `menu`) and verify each; record that `ingame` is byte-identical and stays a
      reported stale label
- [x] `docs/project/WORKFLOWS.md` — describe step 2c and what it does not cover
- [x] This record + INDEX row

## Verification

Cost, measured on this host (one capture is the dominant unit; `golden-sweep.sh`
runs serially by design):

| Shape | What runs | Measured |
|---|---|---|
| 1 — full sweep | 25 screens, retry-once | **1,546 s (25.8 min)** — 16 matched, 3 failing, 1 flake, 5 could not run when the hermetic home hit `No space left on device` |
| 2 — scoped (chosen) | core 5 on a branch that moves no declared source; diff ∩ sources otherwise; full sweep only on shared infra | **305 s** (5/5 matched, 308 s wall) on the re-recorded tree; 423 s on the unrepaired tree (2 failing screens retried); 295 s with the bound at 2 |
| 3 — anchors only | runtime-free git queries over 25 screens | **3.1 s** (`check-golden-stale.py`, `time -p`) |

The scoped run's per-screen readings were 55–62 s (menu 98 s on a cold render
build). A docs-only or script-only branch pays the core set; a screen change pays
its own screen plus the core set; a change to shared draw code pays the full 25.
The full sweep's five `CANNOT RUN` screens were environmental (`cp: … No space
left on device`), not pixel verdicts — another reason not to put 25 hermetic
homes on every merge.

The measured baseline failures, before any repair:

```
PASS  menu      (8 px over tolerance, 98s)
PASS  title     (245 px over tolerance, 59s)
FAIL  blinds    (rc=2, 1282 px over tolerance, max 221) — both attempts
PASS  ingame    (0 px over tolerance, 57s)
FAIL  shop      (rc=2, 1793 px over tolerance, max 255) — both attempts
PASS  run_setup (0 px over tolerance, 60s)
PASS  settings  (6 px over tolerance, 61s)
PASS  credits   (2 px over tolerance, 59s)
PASS  cashout   (0 px over tolerance, 61s)
PASS  runinfo   (0 px over tolerance, 58s)
FAIL  booster   (rc=2, 4535 px over tolerance, max 239) — both attempts
```

`booster` reproduces the issue's 4,535 px exactly, on both attempts — the
baseline was broken, not the change under test.

Evidence, in the order it was taken:

1. **The gate names a real failure and its kind.** Running the gate on the
   unrepaired tree (before the re-record) produced:

   ```
   golden stale-anchor audit: bound 0 declared-source commit(s); integration github/main @ 07b5eaf3
   STALE  blinds      15 declared-source commit(s) since anchor 4dd7418d (224 behind github/main)
   STALE  booster     11 declared-source commit(s) since anchor 4dd7418d (224 behind github/main)
   …
   golden-fast: menu:0 blinds:1 ingame:2 shop:3 cashout:7
   PASS  menu      (8 px over tolerance, 98s)
   PASS  ingame    (0 px over tolerance, 59s)
   FAIL  blinds    (rc=2, 1282 px over tolerance, max 221) — both attempts
   FAIL  shop      (rc=2, 1793 px over tolerance, max 255) — both attempts
   PASS  cashout   (0 px over tolerance, 62s)
   screens: 3 matched of 5 · 2 failing · 0 flaking (retry differed) · 0 could not run · 418s total

   note: 10 further screen(s) in the record are stale
         beyond the bound but are NOT in this branch's scope:
         booster booster_hand collection collection_detail collection_list deck_info run_setup runinfo settings title

   ── pixel findings (the kind decides the fix) ──────────────────────────
   ❌ PIXEL MISMATCH [blinds] — kind: STALE ANCHOR
      a commit since this screen's anchor touches the code that draws it, so the
      frame moved with its source. Fix: re-record this screen …
   ❌ PIXEL MISMATCH [shop] — kind: STALE ANCHOR
      a commit since this screen's anchor touches the code that draws it, so the
      frame moved with its source. Fix: re-record this screen …

   golden gate: FAIL — a committed frame no longer matches (see the named screens).
   ```

   Exit code 1. Both attempts on each screen agreed to the pixel (1,282 and
   1,793), so this is the baseline, not a capture flake.

2. **A deliberately broken golden fails the gate.** `cashout` is clean (0 source
   drift), so corrupting 5,000 pixels of `cashout_frame_120.raw` and re-syncing
   `golden.json`'s recorded `sha256` leaves the provenance consistent and only the
   pixels wrong. Then restored:

   ```
   PASS  menu      (26 px over tolerance, 56s)
   PASS  blinds    (0 px over tolerance, 55s)
   PASS  ingame    (0 px over tolerance, 56s)
   PASS  shop      (0 px over tolerance, 58s)
   FAIL  cashout   (rc=2, 5000 px over tolerance, max 235) — both attempts
   screens: 4 matched of 5 · 1 failing · 0 flaking (retry differed) · 0 could not run · 334s total

   ── pixel findings (the kind decides the fix) ──────────────────────────
   ❌ PIXEL MISMATCH [cashout] — kind: PIXEL
      no declared source of this screen has moved since its anchor, so the frame
      moved for a reason the source map did not predict. Fix: inspect the capture
      and the change; re-record only if the move is intended.

   golden gate: FAIL — a committed frame no longer matches (see the named screens).
   ```

   Exit code 1, and the kind is `PIXEL`, not `STALE ANCHOR` — exactly the
   distinction the two repairs need. The file was restored from git afterwards
   (`git status --short` clean for both files).

3. **The pixels pass on the re-recorded tree.** At the default bound the run is
   5/5, with one stale label left:

   ```
   PASS  menu      (26 px over tolerance, 85s)
   PASS  blinds    (0 px over tolerance, 55s)
   PASS  ingame    (0 px over tolerance, 55s)
   PASS  shop      (0 px over tolerance, 55s)
   PASS  cashout   (0 px over tolerance, 55s)
   screens: 5 matched of 5 · 0 failing · 0 flaking (retry differed) · 0 could not run · 305s total

   golden gate: STALE (not a pass) — pixels matched, but in-scope anchor(s) are stale:
                ingame
   ```

   Exit 5. `ingame`'s 2 commits of drift did not move a single pixel (the capture
   is byte-identical), so the warning is about the label, not the frame. With the
   in-scope drift within the configured bound (`GOLDEN_STALE_BOUND=2`) the same
   tree returns the clean pass:

   ```
   PASS  menu      (26 px over tolerance, 55s)
   PASS  blinds    (0 px over tolerance, 57s)
   PASS  ingame    (0 px over tolerance, 58s)
   PASS  shop      (0 px over tolerance, 63s)
   PASS  cashout   (0 px over tolerance, 58s)
   screens: 5 matched of 5 · 0 failing · 0 flaking (retry differed) · 0 could not run · 291s total

   golden gate: PASS — the scoped screens matched and no in-scope anchor is stale.
                The stale anchors named as a note above are outside this branch's scope.
   ```

   Exit 0. The 10 out-of-scope stale screens are still named in the note; none of
   them is compared because this branch cannot move them.

   The full `make pre-merge-check` run saw `menu` fail attempt 1 at 1,851 px and
   pass attempt 2 at 26 px, so `golden-sweep.sh` counted it FLAKE and the gate did
   not fail — the documented retry-once net, visible in the sweep's count rather
   than hidden. Every other scoped screen matched on both logic paths.

4. **No runtime is could-not-audit, not a pass.** `GOLDEN_RUNTIME=/nonexistent/runtime`:

   ```
   COULD NOT AUDIT the golden pixels: no runtime at /nonexistent/runtime
     GOLDEN_RUNTIME/PSP_GAME_DIR must name a deployed game dir containing Balatro.exe
     (or game.love). No frame was compared, so this is NOT a pass (#2480).
     Provision one; see tests/integration/golden/README.md.
   ```

   Exit code 2. The stale-anchor report still ran first (14 screens named), because
   that half is git-only — but the run never claims a pixel pass.

5. **The selftest proves all four outcomes and both failure kinds**, hermetically
   with synthetic repos and a stub `golden-fast` (no emulator, no licensed
   runtime):

   ```
   check-golden-gate-selftest: 39 passed, 0 failed
   ```

6. **The host suite and the merge gate:**

   ```
   make -C tests/unit run             → rc 0
   make pre-merge-check               → rc 0
   ```

## What I did not establish

- **The full sweep's total on a second run.** It was measured once; capture time
  varies with host load and the retry-once net doubles a failing screen.
- **Why `booster` fails at 4,535 px.** It is out of this branch's scope, so the
  gate reports it stale but does not compare it. Fixing it needs a re-record and
  a look at the frame; this ticket only makes the failure visible.
- **CI behaviour.** GitHub's runners have no licensed archive, so a CI invocation
  of `pre-merge-check` would report step 2c as `could-not-audit` and fail. CI
  today runs `make test` and the build jobs, not `pre-merge-check` (`ci.yml`), so
  this changes no CI verdict.
- **Cross-run determinism.** Frame 120 is wall-clock contaminated (#2294); the
  re-record path's second capture is the only evidence a new anchor is
  reproducible, and that is what `golden-update` uses.
- **Whether `ingame`'s stale label can be cleared without a pixel change.** Its
  capture is byte-identical, so `golden-update` keeps the old `game_build`; editing
  the label alone would put the anchor after the commit that wrote the bytes, which
  check 8 (#1997) rejects. The gate reports it as a stale label (pixels matched) and
  does not re-record it. Clearing it needs a provenance policy for byte-identical
  frames, which is out of this ticket's scope.

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` — the pre-merge-check command block now
        describes step 2c, its scope, and the runtime prerequisite; the
        Verification Protocol no longer says rendering is never validated.
  - [ ] `docs/project/CONTEXT.md` — no new invariant or key path; the change
        composes existing scripts.
  - [ ] `docs/project/REFERENCES.md` — no skill or reference index change.
  - [ ] `docs/ARCHITECTURE.md` — no layer change.
  - [x] Ran `bash scripts/check-context.sh` — passed.

## Notes

- **Exit 5 is the existing `stale` state**, already used by
  `check-mainline-checkout` for "behind, but not broken". Reusing it keeps the
  gate vocabulary at four states instead of inventing a fifth.
- **The gate never prints "PASS" when the pixel half did not run.** The
  no-runtime path prints `COULD NOT AUDIT the golden pixels` and exits 2 before
  the sweep, while still printing the git-only stale report.
- **A FLAKE still passes.** `golden-sweep.sh` retries a failing capture once and
  counts a differing pair as FLAKE (exit 0, reported in the count). The gate
  inherits that rather than re-deciding it.
- **The stale bound is 0, not a commit count.** A commit that touches a screen's
  drawing file may not move its pixels (a comment, a rename); that is the price
  of a runtime-free signal, and the #1600 report already calls it "presumed".
  Raising the bound is a deliberate freeze, not a fix.
- **Do not "fix" a stale scan by re-anchoring `game_build` by hand.** The
  fixture checker's check 8 (#1997) distinguishes a stale label from stale
  pixels. `golden-update` was the correct repair for `blinds`/`shop`/`menu`;
  `ingame` is the byte-identical exception described above.
- **Cost added to `make pre-merge-check`:** ~305 s on a host with a deployed
  runtime (five core screens, one render build), or ~3 s plus a
  `could-not-audit` failure without one. That is bounded by the scope, not by the
  size of the record; the full 25-screen sweep remains a separate manual lane.

## See Also

- [[docs/changes/CHG-2262-golden-gate|CHG-2262]] — the scoped `golden-fast` tier
  this gate reuses (core set, deny-list, fresh-HOME discipline)
- [[docs/changes/CHG-1600-golden-source-drift|CHG-1600]] — the per-screen source
  map and the "presumed stale" report this gate turns into a verdict
- [[docs/changes/CHG-2462-check-family|CHG-2462]] — the ok / findings /
  could-not-audit convention this gate uses instead of inventing one
- [[docs/changes/CHG-1997-golden-build-provenance|CHG-1997]] — the anchor /
  landing-commit judgement the stale report relies on
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
