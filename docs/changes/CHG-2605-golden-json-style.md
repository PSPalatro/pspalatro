---
type: change
status: done
area: project
tags: [chg, golden, json, style, shell]
---

# CHG-2605-golden-json-style

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

`make -C tests/unit run` could not run a single suite on `main` at `53cba097`: the check
phase runs first, `check-golden-json-style` failed, and the phase aborted before the suite
loop. The failure was not about the branch that found it, so every lane saw a red run that
never reached a test.

Both failures named `tests/integration/golden/golden.json`:

```
FAIL: committed golden.json is not clang-format clean
FAIL: clang-format(writer output) differs from the committed fixture (writer 28073 B vs committed 28100 B)
```

The fixture and the writer's own output disagreed by 27 bytes, so the record path
(`ppsspp_headless_smoke.sh --update-golden`) would rewrite the file the moment anyone
re-recorded. That is why #1440 exists: the committed fixture is supposed to *be*
clang-format output, and the writer is supposed to produce a committable file.

The cause is one commit. `a4e5301f` ("fix(#2583): every src file has a bucket") added a
`sources` array to every screen record, and did it by loading the JSON and dumping it with
python's defaults rather than through the writer. Measured on the two trees:

| tree | bytes | `clang-format --dry-run --Werror` |
|---|---|---|
| `a4e5301f^` | 34,734 | clean |
| `a4e5301f` | 28,100 | **dirty**, 9 × `\u2014` escapes |

Two style regimes therefore sat in one file: `json.dump(indent=2)` with `ensure_ascii=True`
against a `.clang-format` that applies `IndentWidth: 4` to JSON and breaks long string
values onto their own line. The 27 bytes are the escapes: nine em dashes at 6 ASCII bytes
each (`\u2014`) instead of 3 UTF-8 bytes each.

The same issue records a smaller, unrelated finding: `scripts/session-start.sh:298` aborts
under macOS `/bin/bash` 3.2 with `SUMMARY_PARTS[*]: unbound variable`. `SUMMARY_PARTS=()` is
a legitimate state (a clean session with nothing to report), and bash 3.2 treats the bare
expansion of an empty array as unbound under `set -u`; bash 5 does not, so only the shell the
OS ships fails.

## Approach

- **Regenerate the fixture through the writer's own path, not by hand.**
  `python3 -c 'json.load / json.dump(indent=2, ensure_ascii=False) + "\n"'`, then
  `clang-format -i` with the repo's `.clang-format` — exactly the sequence the harness runs
  and exactly what `check_golden_json_style.sh` check 2 measures. Both halves of the contract
  then hold by construction rather than by a separately invented formatting.
- **Content is untouched.** The new file is `json`-semantically identical to `a4e5301f`'s:
  the same 25 screen records, the same `sha256` values, the same `game_build` anchors. The
  diff is indentation, line wrapping and the un-escaping of em dashes.
- **`${SUMMARY_PARTS[*]-}`.** A one-character-class change that expands an empty array to
  nothing on both shells. The `echo` still runs, so the summary line is unchanged.

Alternatives rejected:

- **Hand-edit the 27 bytes** (un-escape the em dashes only). It would satisfy neither half:
  indentation and wrapping are also wrong, so check 1 would still fail.
- **Change the check to accept the writer's style.** That is the change #1440 deliberately
  rejected; `tests/` is in the style pathspec, so the fixture must be clang-format clean
  regardless of what the check accepts.
- **`IndentWidth: 2` for JSON in `.clang-format`.** It would reformat one file's whole
  history and still not reproduce clang-format's long-string wrapping; the formatter stays
  the authority.

## Tasks

- [x] Re-serialise `tests/integration/golden/golden.json` as writer output + the repo formatter
- [x] Guard the empty-array expansion in `scripts/session-start.sh`
- [x] `make -C tests/unit check-golden-json-style` → zero failures
- [x] `make -C tests/unit run` → reaches the suite loop
- [x] `make edit-gate`

## Verification

- [x] `make -C tests/unit check-golden-json-style` → 3 PASS, `golden json style: OK`
      (fixture clean under the pinned 22.1.8; writer output byte-identical at 36,213 B;
      call site at line 772 > 757)
- [x] Fixture is `json`-semantically identical to the committed file — all 25 `sha256`
      records and all 604 leaf values equal, no `.raw` touched, diff is whitespace/escaping only
- [x] `/bin/bash -c 'set -u; SUMMARY_PARTS=(); IFS=" | "; echo "${SUMMARY_PARTS[*]-}"'` → rc 0
      on bash 3.2.57 (the same command without `-` fails there)
- [x] `bash -n scripts/session-start.sh` → syntax ok
- [x] `make -C tests/unit run` → exit 0; the check phase passes and the suite loop runs
      **145 PASS / 0 FAIL**, ending `All suites passed`. On `main` before the fix the same
      command aborted in the check phase and ran no suite
- [x] `make edit-gate` → exit 0 (`verdict: ok — 0 suite(s) in 1s of 60s`; this diff links no
      suite in `tests/gates/path-map.toml`, which is why the check phase above is the gate
      that mattered)
- [x] `make golden-scope` → `no screen's declared source changed — 0 screens`, which is the
      pixel-side statement this diff can make: nothing here can move a frame
- [ ] `make landing-gate` → **exit 2, could-not-audit, nothing judged**: a fresh worktree has
      no deployed runtime, so the gate refuses before comparing. Not re-run against a stale
      runtime on purpose — the menu golden draws the build number and the `__DATE__ __TIME__`
      stamp into the frame, so another build's runtime would fail it for a reason this branch
      did not cause. The gate belongs to whoever opens the PR with a deployed build
- [ ] Visual verification — not applicable: no frame, no `sha256` and no rendered output changes

## Context sync

- [x] No — change is internal; the golden workflow documentation (`tests/integration/golden/README.md`,
      `docs/changes/CHG-1440-golden-json-style.md`) already describes this exact contract and
      no command or path changed

## Notes

- The gates could not see this: `make edit-gate` runs only the suites a diff links and
  `make landing-gate` runs goldens + boot + CI state, so neither runs the `check-*` phase.
  That gap is why a branch can be green on both while leaving `make -C tests/unit run`
  unusable, and it is reported in #2605 rather than fixed here.
- The 27 bytes are a useful tell for the next time this happens: a `\u` escape anywhere in
  `golden.json` means it was written by `json.dump`'s default and not by the harness.
- `build/` is generated and gitignored, so a fresh worktree has no `build/generated/` and the
  first suite that includes `generated/tex_geometry.h` fails to compile (`src/ui/sidebar.c`).
  Run `make build/generated/tex_manifest.h` before `make -C tests/unit run` in a new worktree.
  Pre-existing and unrelated to this change; recorded here because it is the same
  "fresh worktree cannot run the suite" experience the issue reports.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
- `docs/changes/CHG-1440-golden-json-style.md` — the contract this restores
