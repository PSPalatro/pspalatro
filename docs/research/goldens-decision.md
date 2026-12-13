---
type: doc
status: done
area: project
tags: [goldens, verification, decision]
---

# Goldens decision: keep the harness and the map, drop the frames

**Current** — the adopted public-tree option for #2617, closed 2026-12-03. The mechanism is
merged (`4645b698`); this document records what was chosen, the measurements that chose it,
and the one practical gap the choice leaves. It does not re-open the option.

---

## 1. The decision

**Keep the harness and the map; drop the frames.**

| What | Files | Bytes | Public export |
|---|---:|---:|---|
| The 68 frames (34 `.raw` + 34 `.png`) | 68 | 19,301,167 | Dropped |
| `golden.json` — the curated map and anchors | 1 | 36,213 | **Kept** |
| `README.md`, `check_distinct.py`, `compare_frames.py` | 3 | 36,238 | **Kept** |
| `tests/integration/golden/` total | 72 | 19,373,618 | 4 files / 72,451 B remain |

The save state and the three `docs/images/` screenshots are already **removed** by #2644; the
ticket's "28 MB" counted them, but the live decision was the 18.41 MiB above, not 28.24 MB.

**Execution status.** The policy is now the default of the flip tooling, and the public CI
mode exists; only the workflow job itself is still unbuilt. `origin/main` remains the private
tree and still carries all 72 files, which keeps the local pixel gate working for a
maintainer with a licensed copy. The public tree is the export, and both
`tools/export_public_tree.py` and `tools/first_commit.py` now **drop the 68 frames by
default**; `--keep-goldens` restores the private shape, and `--help` says which decision made
the drop the default. The old `--drop-goldens` still runs as a no-op for scripts written
before the flip (the unmerged flip runbook passes it), and says so. The manifest's "Waiting
on #2617" text is gone.

For the CI half, `tests/unit/run_check_phase.sh` gained `--public-ci` (also
`make -C tests/unit check-phase PUBLIC_CI=1`). On a **map-only** tree it names the exclusion
— `Pixels: NOT RECORDED — no licensed copy in CI (no assertion made)` — and exits 0 for the
host outcome; a failed check (a broken map, a stale anchor, a bad style) still exits 1, and
an **absent** map still exits 3. It is off by default, so a licensed copy keeps the honest
three-state verdict. What is still not built is `.github/workflows/ci.yml` using it: Actions
is off here (#2577), so that job is a public-flip surface, not a current one.

The mechanism that makes the absence expressible is the merged three-state contract in
`scripts/lib/golden-record.sh`:

| State | What the tree has | What a reader may do |
|---|---|---|
| `recorded` | map + at least one frame | compare pixels |
| `map-only` | map, no frames (the public shape) | judge the map; name pixels absent |
| `absent` | no map | neither; refuse the writer too |

Exit **3 `NOT RECORDED HERE`** is distinct from 1 (judged and failed) and 2 (could not run).
It is not a pass and not a failure: no assertion was made.

### The two consequences the closure states

1. **CI cannot assert pixels.** The public suite judges the map and the harness. Any pixel
   verdict needs a licensed copy and a re-record, and CI must report that as
   `NOT RECORDED` — never as green.
2. **The public repo makes no pixel claim.** Parity is claimed through the docs and the unit
   suites.

### What is true, and what is now false

| True | False |
|---|---|
| The map is judged without pixels: `check-golden-fixtures` on a map-only tree exits 0 with `MAP VERIFIED, PIXELS NOT RECORDED` | No public CI job compares a frame |
| Re-recording works from a map-only tree with a runtime: `make golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0"'` → `RECORDED menu` | `make landing-gate` cannot pass on the public tree; it needs a deployed runtime |
| The paths that used to pass silently now exit 3 (`golden-fast --print-only`, `verify-loop` with no runtime, `golden-update` recording nothing) | `README.md:17-19` still says `make landing-gate` "decides whether a change lands" |
| A contributor with a licensed copy gets the full local pixel gate | A fork's PR gets no pixel verdict, and no public job yet says so cleanly |

---

## 2. Why option 1, and what the other three cost

Four options were priced against the record; the numbers below are the ones that decided it.
Two corrections from the merge are included because both favour the adopted option: the
frames are 18.41 MiB, not 28 MB, and a map-only tree excludes **one** pooled check, not four.
`check-golden-fixtures` now judges the map, and `check-golden-scope` / `check-golden-json-style`
read the map; only `check-golden-fixtures-selftest` is wholly frame-dependent.

| Option | Cost, measured | Why it was not taken |
|---|---|---|
| **1. Keep harness + map, drop frames** (adopted) | 68 files / 19,301,167 B leave; the three-state wiring is 1,100 inserted lines / 22 files, already merged; the record-dependent checks learned to name the absence, and the fixtures check was split to judge the map | — |
| 2. Drop the golden layer | 5,378 lines across 22 golden scripts and checks; 9 pooled checks; 7 `golden-*` targets; step 2c of the merge gate; landing-gate stage A | It deletes the map (423 `sources` claims, 43 shared-infra, 39 no-frame) and the engineering the public repo exists to show; re-authoring the map is not reversible |
| 3. Private fixtures | A second private repo, a fetch with a checksum pin, a secrets policy, and an auth dependency on every first test run | Fork PRs cannot receive secrets, so it buys nothing where a gate changes behaviour; it adds a second hosted copy of game-derived frames |
| 4. Synthetic fixtures | A bootable stub archive (the game fails init without `.love`), 34 re-recorded frames, and an emulator job | The frames stop being a baseline for real art; it proves the harness and layout, not the look, at the largest cost |

**Why option 1 over the other three:** it is the only one that keeps the curated map public
and a real local pixel gate available, without a second hosted copy of game-derived bytes and
without claiming a public pixel verdict that CI cannot produce.

Two measurements explain why the map was worth keeping with the harness: it is **36,213 B**
and carries **423** curated path claims (plus 43 shared-infra and 39 no-frame), which is the
judgement half a licensed copy cannot rebuild; and **22 of 25 screens** are currently
reported "presumed stale" against their anchors, so the map is also the only thing that
keeps source drift visible without a runtime.

The decision's own limit is the strongest argument that was made against it: the public tree
now ships a test layer public CI cannot fully exercise. The adopted answer is that the
public job must **name** the non-assertion rather than let a green tick stand for it — which
is the gap in §3.

---

## 3. What the choice leaves open: a fork's PR

The decision says CI cannot assert pixels. It does not yet say what a public CI job runs, or
what it prints, and **that job is not built**.

### What it should run

For a pull request from a fork, on a public repository with Actions on:

- **Run** the host pool — the phase's 81 targets minus the one frame-only check,
  `check-golden-fixtures-selftest`. Keep `check-golden-fixtures`, `check-golden-scope` and
  `check-golden-json-style`: they judge the map and are the public assertion the decision
  preserves.
- **Install the pinned `clang-format`**, or move the style check into the lint job that
  already has it. Otherwise `check-golden-json-style` prints `SKIP` on the runner and the
  green tick carries a second unnamed non-assertion.
- **Do not run** `landing-gate` or any `golden-*` compare target: they need a bootable
  runtime and a licensed archive, neither of which CI may have.
- **Do not run** a pixel job that "passes" by skipping. An always-skipped job is the
  decorative check this decision exists to remove.

### What it should print

```
Host tests: 80 ran, 0 failed
Golden map: verified (423 source claims, closure, anchors, gate parameters)
Pixels: NOT RECORDED — no licensed copy in CI (no assertion made)
```

The pixel line must be part of the job summary, not a silent omission, and it must never be
folded into the host suite's pass. Whether the job's overall conclusion is green-for-host or
neutral is a presentation choice; the pixel status itself is `NOT RECORDED`, never green.

### What exists today

Nothing that produces the shape above. The gap is concrete:

- `.github/workflows/ci.yml` has **no golden step**, and Actions is off in this repository by
  decision (#2577). A public repo gets Actions on by default (#2610), so the job is a
  near-future surface, not a current one.
- `make -C tests/unit run` runs the full 81-target phase. On a map-only tree the predicate
  excludes `check-golden-fixtures-selftest`, the phase counts **1** `not_recorded`, and
  exits 3; make turns that into 2. So a fork PR that runs the suite today gets a **red**
  job, not a green one with a named gap.
- `run_check_phase.sh` deliberately has no "report the exclusion but do not fail" mode — its
  exit 3 is what makes the absence visible at all. A public job needs a mode that
  distinguishes a **pre-declared, named** non-assertion from an accidental one.
- Without that mode, the only way to get a green public job today is to hand-edit the target
  list, which omits the check with no record that it was omitted. That is the failure the
  decision was meant to prevent, in the other direction.

### What has to be built

- **Built (2026-12-03):** `--public-ci` on `tests/unit/run_check_phase.sh`, with
  `PUBLIC_CI=1` forwarded by `tests/unit/Makefile`'s `check-phase`. It runs the map judges,
  prints one `NOT RECORDED <target>` line per excluded check plus
  `Pixels: NOT RECORDED — no licensed copy in CI (no assertion made)`, and exits 0 for the
  host outcome while a finding still exits 1. Its selftest
  (`check_check_phase_pool_selftest.sh`) proves a map-only tree passes and names the
  exclusion, a deliberately broken map fails through the real checker, and an absent map is
  not waived.
- A `.github/workflows/ci.yml` job that uses it, is named for what it asserts (host tests,
  map verified, pixels not recorded), and installs the style pin.
- One doc line in `docs/project/WORKFLOWS.md` describing that job. The golden README's CI
  section is corrected to describe the mode, since the `workflow_dispatch` step it used to
  document does not exist.

Until the job exists, the honest statement about a fork's PR is: **the public suite can judge
the map, and the phase can now report that judgement alongside a named pixel non-assertion,
but no public job currently runs it.** The mechanism is merged; the CI surface is not.

---

## 4. What else the decision leaves, and what it settles

Settled by the closure:

- The option: keep harness + map, drop frames.
- Question 4: `golden-scope` derives on a map-only tree; the map is its input.
- The silent paths: `golden-fast --print-only`, `verify-loop` with no runtime,
  `golden-update` recording nothing, and the map-only fixtures run all now exit 3 or judge
  the map instead of passing or reporting a broken tree.
- The flip tools' default (2026-12-03): both export tools drop the frames unless
  `--keep-goldens` is passed, and the manifest no longer says the decision is waiting. The
  public shape is what happens when nobody passes a flag.

Still open in practice, in order of leverage:

1. The public CI job above — the phase mode is built and its selftest proves both
   directions; the `.github/workflows/ci.yml` job that calls it is not.
2. `scripts/gates/landing-gate.sh` still maps a golden 3 to could-not-audit. The decision's
   wording ("report that as `NOT RECORDED`") implies a `3` arm that says so; the gate can
   still fail, but it should not call the tree unauditable when the state is known.
3. The docs that still claim a pixel gate: `README.md:17-19`, `CONTRIBUTING.md:22`,
   `docs/project/WORKFLOWS.md:136-155,404,672-687`, `AGENTS.md:211-217,272`, and
   `docs/STATUS.md:47`. The golden README's CI section is corrected here; the `workflow_dispatch`
   step it documented does not exist.
4. `docs/project/WORKFLOWS.md:101` says "~54 `check-*` targets"; the phase pool is **81**.
   That is a figure correction, not a policy question.

Re-recording remains the route to a local pixel verdict, and the closure records it working:
`make golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0"'` on a map-only tree with a runtime
produced `RECORDED menu` and synced the map; an absent map still refuses, because
`golden.json` is the half a licensed copy cannot rebuild.

---

## Reproduction

```sh
# the live footprint (the ticket's 28 MB included files #2644 already removed)
git ls-tree -r --long origin/main tests/integration/golden |
  awk '{s+=$4; n++} END {print n" files "s" bytes"}'

# the pool size and the golden members (the generator reads tests/unit/)
(cd tests/unit && bash ./gen_check_targets.sh --phase | wc -w)
(cd tests/unit && bash ./gen_check_targets.sh --phase | grep -o 'check-golden[a-z-]*' | sort)

# the map-only exclusion, without running any check
for t in check-golden-fixtures check-golden-fixtures-selftest check-golden-scope; do
  PSP_GOLDEN_RECORD_STATE=map-only bash -c \
    '. scripts/lib/golden-record.sh; golden_record_check_verdict '"$t"
done
```

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
