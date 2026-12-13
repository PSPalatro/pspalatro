# CHG-2159-gate-wiring

**`make check-assets-dimensions` ran the wrong script and always passed.**

**Issue:** #2159 — `make check-assets-dimensions` exits 0 without running
`tests/unit/check_assets_dimensions.sh`.

**Branch:** `fix/2159-assets-dimensions-wiring`

## The defect, reproduced on `github/main` at `dbbbeabc`

```make
check-dispatch-conflict-dirs check-assets-dimensions check-eboot-media-deps \
  check-eboot-media-deps-selftest check-assets-dimensions:
	@python3 ./dispatch_conflict_dirs_control.py
```

One rule. Five target names, one of which — `check-assets-dimensions` — is
listed **twice**. In make that is a single recipe serving all of them, so
`make check-assets-dimensions` ran the dispatch control, printed its own
`all checks passed`, and exited 0:

```
$ make -C tests/unit check-assets-dimensions
dispatch-conflict-dirs-control: all checks passed
EXIT=0
```

`check_assets_dimensions.sh` exists, is executable, and passes 5/5 when run
directly — and **nothing in the tree invoked it at all**. The asset check had
been decorative since it landed. Two siblings were swallowed the same way:
`check-eboot-media-deps` and `check-eboot-media-deps-selftest` (#2140's work)
both ran the dispatch control, so `EBOOT.PBP`'s missing media dependencies — the
thing #2140 exists to catch — were not being checked either.

## Why it happened

Two sibling branches each rebased on main with a commit named *"union the
.PHONY/run targets after rebase onto main"* (#2142's `08c1e6dd`, #2140's
`cb7b7e5f`). Each unioned the newcomer onto the **existing rule line** rather
than adding its own, and neither noticed the other's addition. The second union
produced the duplicated name.

## The fix

One rule per target, each naming the script it is meant to run — the shape the
rest of the file already uses. The duplicate `check-assets-dimensions` is gone
from the rule, from `.PHONY`, and from `run`.

## Why no existing guard caught it

The Makefile guards read the file's **text**. `check_test_targets.sh` derives
targets from `DUI_TARGET = test_draw_ui` definitions and validates the
`<target>: <target>.c` shape — it never asks what a recipe executes. A file that
says the right thing is not a file that does the right thing. Same lesson as
#2157: a gate must be judged on what it executes, not on what it reads.

## The new gate: `tests/unit/check_gate_wiring.sh`

Three checks, and the third is the one that matters:

1. **No rule declares more than one target** — `a b:` is conclusive in the text
   by definition.
2. **No prerequisite list names a target twice** — legal make, harmless to make,
   and the exact fingerprint of the merge that caused this.
3. **Each `check-*` target runs the script it is named for**, compared against
   `make -n` output.

### Why `make -n` and not a probe

The obvious design — inject a probe into each script and require the probe's
output — was implemented first and **abandoned**: it corrupts the tree. These
scripts end `if [ $fails -eq 0 ]; then echo ...; exit 0; fi`, so an appended
probe sits after an `exit` and never runs; and several files **end without a
trailing newline**, so a naive append concatenates onto `exit 1`. Fixing that
with a leading newline got 7 targets further, then still missed the rest. One
run left probe lines in tracked scripts and dropped a stray `probe.sh` into
`tests/unit/`. A guard that can modify the files it guards is worse than no
guard.

`make -n <target>` prints the recipe make *would* execute and touches nothing.
If the recipe for `check-assets-dimensions` names
`dispatch_conflict_dirs_control.py`, then that is what running it executes.

Two things `make -n` has that the first attempt got wrong, both recorded in the
guard so the next person does not rediscover them:

- Its output has **no indentation**, so a leading-tab recipe filter matches
  nothing and judges all 38 targets decorative.
- It prints **prerequisite recipes before** the target's own, so
  `check-test-targets` (which depends on `targets`) looks like it runs
  `gen_targets_mk.sh`. The target's own recipe is printed **last**, so the
  reference to compare is the last one, not the first.
- Target and script names are **not** mechanically related: targets drop the
  `check-` prefix (`check-assets-dimensions`) while scripts keep it and use
  underscores (`check_assets_dimensions.sh`).

### Proven in both directions

Not merely green on the fixed tree:

- On this branch: **28 passed, 0 failed**, 25 targets proved by their recipe.
- With the `Makefile` reverted to `github/main`, the guard names the defect:
  the multi-target rule, the doubled prerequisite, and the wrong-script wiring.

13 targets run scripts from outside this directory (`scripts/…`, `../…`) or
have no script of their name; they are counted as **skipped and reported**, not
passed — a gate that cannot judge something must not look like one that judged
it clean.

## Not changed

No pixel, no `.raw`, no asset, and no threshold. `check_assets_dimensions.sh`
itself is untouched and still passes 5/5; only its wiring was broken.

**Refs:** #2159, #2157, #2142, #2140