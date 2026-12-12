# CHG-2141-a-deleted-asset-source-no-longer-builds-green

## The defect

`Makefile:100` ended the manifest rule's prerequisite list with:

```make
$(shell find assets -name '*.png' 2>/dev/null)
```

A file that does not exist cannot appear in a `find` result. So deleting a
manifest source removed its own only-as-source prerequisite, the target then
looked **up to date**, and nothing regenerated:

```
$ mv assets/originals/atlases/Jokers_0_0.png <local>/tmp/j.png
$ make -n build/generated/tex_manifest.c | grep -c build_textures
0                                <- the rule does not rerun
$ make build/generated/tex_manifest.c; echo $?
0                                <- and it SUCCEEDS
$ ls -l build/generated/tex_Jokers_0_0.c
-rw-r--r--  2184705  tex_Jokers_0_0.c   <- stale 2.1 MB carray, still linked
```

`tools/build_textures.py:147` *would* raise `FileNotFoundError: Jokers_0_0:
source not found`. It was simply never invoked, because the rule never fired.
The game ships the previous pixels under a successful build, and the source tree
shows the asset gone. It resolves only on `make clean` or a fresh checkout, which
is how it can reach `main`.

Reproduced on `github/main` before any edit.

## The fix

`tools/build_textures.py` gains `--list-src`, mirroring the `--list-outputs`
pattern already in `generate_ui_assets.py`, and the Makefile's rule now takes its
sources from it:

```make
TEX_SRC := $(shell python3 tools/build_textures.py --list-src 2>/dev/null)
$(TEX_GEN_DIR)/tex_manifest.c ...: assets/manifest.json ... $(UI_GEN_OUT) $(TEX_SRC)
```

**This was #1428's fix, half-applied.** That issue is the identical bug for a
different set of outputs, and the Makefile documents the reasoning at the
`UI_GEN_OUT` rule, ~40 lines above the defect: *a file that does not exist cannot
appear in that list — the output list is asked of the generator
(`--list-outputs`) instead of being copied here*. It was applied to the 20
generator **outputs** and never to the manifest **sources**. #2141 extends the
same reasoning to sources, which `--list-outputs` does not cover.

Two details that decide whether this works at all:

- **`--list-src` prints a declared-but-absent source anyway.** A list that
  dropped it would restore the original silence: no missing prerequisite, no
  regen, stale pixels. `resolve_src` raises, and the flag prints the path from
  `entry["src"]` instead of skipping.
- **It cannot be `$(wildcard)`.** `wildcard` also drops absent files, so it would
  reintroduce precisely the bug being fixed. This is stated in the Makefile
  comment because it is the obvious-looking wrong answer.

Same defensive shape as `UI_GEN_OUT`: an empty list means the generator could not
run, and that is announced with `$(warning ...)` rather than silently dropping
every source from the graph.

## Control, and the failure mode it had to rule out

`tests/unit/check_asset_source_prereq.py`, 10 checks. It deletes a real manifest
source in a scratch export and asserts on the **observable consequence** — the
build now fails, loudly, naming the file:

| check | on `github/main` | here |
|---|---|---|
| control exit | **rc=1, 5 FAILs** | rc=0 |

A control that grepped the Makefile for the new variable name would pass against
a fix that achieved nothing, so the headline check is the exit code of a real
`make` after a real deletion. Two further checks guard the failure *modes*:
the message must name the missing source, and a second build with every source
present must **not** regenerate again — a fix that made every build dirty would
pass the first three checks and be useless.

Mutation testing, **4/4 caught**:

| mutation | caught |
|---|---|
| revert `TEX_SRC` back to `find` | yes (2 checks) |
| `--list-src` silently drops a missing source | yes — the subtle one, and it restores the exact bug |
| `--list-src` removed entirely | yes (7 checks) |
| `TEX_SRC` hardcoded empty | yes — caught by the not-permanently-dirty check |

## Notes for review

- No asset, carray or pixel changed. `build/generated/` is untouched; the fix is
  entirely in when the generator runs, not in what it emits.
- `make check-asset-pipeline` and `make check-reachability` both still pass (37
  manifest entries, all reachable).
- The issue asked whether the existing gates would catch this. They do not, and
  cannot: `check-asset-pipeline`, `check-textures` and `check-assets.sh` all run
  *after* the build graph has decided not to regenerate, so the stale array is
  already present when they run. That is why the fix belongs in the graph.
- The control exports the **working tree**, not `HEAD`. Its first run measured
  the unfixed graph and failed for the wrong reason — five failures all saying
  "you have not fixed it yet". It also has to work from inside an export, where
  `git ls-files` would exit 128; a control that dies instead of reporting reads
  as a pass to anyone checking only the exit code.