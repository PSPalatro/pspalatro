---
type: change
status: archived
area: build
tags: [chg, verify,build,parity]
created: |
---

# CHG-020-verify-build-parity

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

Landing the golden/test thread (`github/developer` → `main`, #1347) made
`make check-textures` fail — 7 files reported as drift — on a tree whose only
relevant change was the arrival of #1289's carray dedupe.

Attribution, checked against both sides rather than inferred:

- `cmd_build` dedupes byte-identical PNGs into `tex_<name>.c` alias stubs
  (`// AUTO-GENERATED alias (identical to <canonical>)`) and passes the alias
  list to `write_manifest()`.
- `cmd_verify` regenerated with its own path — `convert_carray()` per entry plus
  `write_manifest(tmp, results)`, no alias handling at all. Every alias stub and
  the manifest therefore differed from the regenerated output *unconditionally*.
- The same defect exists on `github/developer` itself: its `tools/build_textures.py`
  has the same asymmetry. #1289 taught the build path about dedupe and left the
  verify path stale, so `check-textures` cannot pass on any tree containing it.
  The merge did not cause this; it moved #1289 onto a line that runs the gate.

Separately, the merge resurrected a retired directory: `main` has 0 files under
`src/generated/` (CHG-1072 moved generation to `build/generated/`, and
`scripts/check-context.sh` fails a doc that names the old path), while
`developer` — cut before that move — still carried 48 generated carrays there, so
they came back as pure additions (378,426 lines).

## Approach

Make it impossible for the two modes to disagree: one function writes a
generated dir, and both modes call it. `generate_into(outdir, entries, log=None)`
holds the dedupe, the alias stubs and the `write_manifest()` call;
`cmd_build` and `cmd_verify` are now thin wrappers over it. `cmd_verify` still
diffs every `tex_*.c/h` present in the target dir, so the comparison is
unchanged — it just compares against build's output instead of its own.

Two smaller consequences of touching this path:

- A drift report says "inspect: `<tmp>`", but the `finally` deleted that dir on
  the way out. It now keeps the dir when it reports drift, and only there.
- The success line names the alias count, so a pass reveals that dedupe happened
  instead of hiding it.

`src/generated/` is deleted rather than kept: the build reads
`$(TEX_GEN_DIR)` = `build/generated/`, nothing in `src/`, `tests/` or the
Makefile references the old path, and leaving it present also re-enables the
tool's own `resolve_gendir()` fallback to it.

## Tasks

- [x] Extract `generate_into()`; `cmd_build` and `cmd_verify` both call it
- [x] `cmd_verify` diffs against shared-generation output; success line reports aliases
- [x] Keep the regeneration dir when drift is reported (only then)
- [x] Delete the 48-file retired `src/generated/` resurrected by the merge
- [x] Change record + INDEX row

## Verification

Run in the integration worktree (`issue/1347-developer-into-main`, merge commit
`78b2e65e` + this change):

| Command | Result |
|---------|--------|
| `make check-textures` | `BYTE-IDENTICAL: all 48 files in build/generated (40 carrays + 6 aliases + tex_manifest.c/h) match regenerated output` (exit 0; was exit 1 with 7 files) |
| `python3 tools/build_textures.py --selfcheck` | `SELFCHECK PASS: tex_Jokers_0_0.c byte-identical, 262144 pixels, manifest consistent (46 entries)` |
| `bash scripts/check-context.sh` | `✅ Context check passed — all references valid` |
| `make test` | `All suites passed` |
| `make -C tests/unit check-test-targets` | `OK — 72 suites, all defined before all:` |
| `make EBOOT.PBP` | EBOOT 11,080,251 B |

The 6 aliases + `tex_manifest.c` are exactly the 7 files the failing run named,
which is what identifies the cause as the missing dedupe rather than stale or
mismatched carrays.

## Context sync

- `tools/build_textures.py` module docstring — still accurate: `build/generated/`
  is the generated dir, `src/generated/` only a `--verify`/`--selfcheck`
  fallback for trees that predate CHG-1072.
- `docs/ARCHITECTURE.md`, `AGENTS.md`, `Makefile` — unaffected; none reference
  the removed path.
- Follow-up, not done here: `cmd_verify`'s split-brain is only prevented by
  both modes calling one function. A test that builds into a temp dir and then
  verifies it would pin the property independently of that structure.

## Notes

- Attribution matters for the record: this is #1289's stale verify path, not a
  merge-resolution error in #1347.
- `--verify` also reports orphans and unreferenced PNGs; those paths are
  untouched.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
