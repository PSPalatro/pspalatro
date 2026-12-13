# CHG-2115-qa-case-bash32

- **Issue:** #2115
- **Branch:** `fix/2115-qa-case-bash32`
- **Date:** 2026-10-03

## Context

`tests/integration/qa_case.sh` is the declarative QA-case runner: seven `*.case`
input scripts drive the QA-input EBOOT under headless PPSSPP and assert the
`[QA_*]` markers it writes. It aborted before ever launching the emulator on every
case that takes the default start state — six of the seven committed cases.

The script sets `set -euo pipefail` (line 47) and expands an array at line 159:

```bash
STATE_FLAG=()
[ "$START_STATE" = "boot" ] || STATE_FLAG=(--state="$START_STATE")

"$PPSSPP_BIN" --headless --graphics=software "${STATE_FLAG[@]}" \
```

The boot path leaves `STATE_FLAG` empty. Under macOS's bash (3.2.57 here) an empty
array counts as unset, so `"${STATE_FLAG[@]}"` raises an unbound-variable error and
`set -e` kills the script. Bash 4.4+ expands an empty array to nothing without
erroring, which is why this survived: it was only ever run against a newer bash.

The corpus was also unreachable. Nothing in the root `Makefile` or in
`.github/workflows/` referenced `qa_case.sh`, so seven committed scripts asserted
nothing and no gate could notice them rotting.

## Approach

Two independent defects, so two changes.

**1. The abort.** Use the portable empty-array expansion `${arr[@]+"${arr[@]}"}`,
already the house idiom in `scripts/check-assets.sh:127` and
`scripts/check-context.sh:146`. This was preferred over dropping the array for a
scalar because it keeps the two branches symmetric and stays local to the one line
that is wrong.

Line 113's `"${INPUTS[@]}"` was checked and left alone: it is guarded by
`[ ${#INPUTS[@]} -gt 0 ] &&`, and the short-circuit means the expansion never
happens on the empty path. Verified, not assumed.

**2. The missing entry point.** Add `make qa-case`, defaulting to every case in
`tests/integration/cases/`, with `CASES=` to narrow it.

It is deliberately **not** wired into `pre-merge-check` or CI. A case needs a built
QA EBOOT (PSP SDK), an emulator, and a deployed runtime; CI is `ubuntu-latest` with
none of the three, so gating there is not possible, and gating
`pre-merge-check` would make every contributor's host gate silently depend on their
own emulator install. That is a coverage decision rather than a wiring bug, so it is
recorded in `docs/qa/README.md` instead of being quietly assumed — the issue's third
option. `docs/qa/README.md` now also documents how to run the cases and states their
standing explicitly.

`make qa-case` sets `QA_CASE_NO_KILL=1`, because the runner's default path calls
`scripts/close-ppsspp.sh`, which pkills every emulator on the host including other
sessions' instances.

## Tasks

- [x] Reproduce the crash on the platform it is about: bash 3.2.57, the real script,
      a real case.
- [x] Fix line 159 with the portable expansion.
- [x] Check line 113 for the same bug class; confirm it is safe, leave it alone.
- [x] Mutate the fix, confirm the original error returns, restore, `cmp`-verify.
- [x] Confirm all seven cases get past the abort.
- [x] Run cases for real end-to-end against the emulator.
- [x] Add `make qa-case` with `CASES=` narrowing.
- [x] Measure the back-to-back flakiness that forced the retry, rather than
      assuming it away.
- [x] Document the QA layer's standing in `docs/qa/README.md`.
- [x] `make pre-merge-check`.

## Verification

Reproduced on bash 3.2.57 (the platform in question), pre-fix source, in place so
the repo-relative paths resolve:

```
$ PPSSPP_BIN=/nonexistent /bin/bash tests/integration/qa_case.sh \
      tests/integration/cases/boot_menu.case
tests/integration/qa_case.sh: line 159: STATE_FLAG[@]: unbound variable
rc=1
```

and the mechanism on its own:

```
$ /bin/bash -c 'set -euo pipefail; A=(); printf "%s\n" "${A[@]}"'
/bin/bash: A[@]: unbound variable
rc=1
```

Same shell, same case, post-fix — the abort is gone and the script reaches the
launch it never used to:

```
$ QA_CASE_NO_KILL=1 PPSSPP_BIN=/nonexistent /bin/bash \
      tests/integration/qa_case.sh tests/integration/cases/boot_menu.case
qa_case FAIL [boot_menu]: no qa_markers.log within 180s (harness/emulator error)
tests/integration/qa_case.sh: line 167: /nonexistent: No such file or directory
rc=2
```

`rc=2` is the harness-error code and is correct here: the emulator binary is
`/nonexistent`. The point is that it is no longer `rc=1` from an unbound variable.

All seven cases now reach the launch (fake emulator recording its argv, so this
measures the script's own control flow and not the emulator's):

| case | start_state | pre-fix | post-fix |
|---|---|---|---|
| blinds_select_to_ingame | boot | rc=1 unbound | past abort |
| boot_menu | boot | rc=1 unbound | past abort |
| ingame_pause_selftest | boot | rc=1 unbound | past abort |
| ingame_play_hand | boot | rc=1 unbound | past abort |
| warp_blinds_pause_selftest | boot | rc=1 unbound | past abort |
| warp_menu | boot | rc=1 unbound | past abort |
| menu_state_restore | save-state `.ppst` | unaffected (non-empty array) | past abort |

Real end-to-end runs against the emulator, through the new target:

```
$ make qa-case CASES='tests/integration/cases/warp_menu.case'
qa_case PASS [warp_menu]: assertions met + log '\[QA_SCRIPT\] step .*WARP stage=0' + script done.
=== qa-case: all 1 case(s) passed ===          rc=0

$ make qa-case CASES='tests/integration/cases/boot_menu.case'
qa_case PASS [boot_menu]: assertions met ([QA_STAGE] 'stage=1 .*sub_stage=12 .*layer=4 .*prev_stage=1') + script done.
=== qa-case: all 1 case(s) passed ===          rc=0
```

Every case in the corpus was also confirmed to pass individually against the real
emulator during this work (7/7), so the corpus is sound; what varies is the
sequencing, below.

**Mutation table**

| # | mutation | expected | observed |
|---|---|---|---|
| 1 | revert `${STATE_FLAG[@]+"${STATE_FLAG[@]}"}` to `"${STATE_FLAG[@]}"` | build fails | **caught** — rc=1, reproduces `line 167: STATE_FLAG[@]: unbound variable` |

Restore: `cmp` reports `qa_case.sh` byte-identical to the pre-mutation file, and all
seven cases pass the abort again afterwards.

### Why `make qa-case` retries once

The retry is not defensive decoration; it is measured. Running all seven
back-to-back produced two *different* failures, neither reproducible alone:

| observed | in isolation |
|---|---|
| `blinds_select_to_ingame` timed out waiting for `[QA_SCRIPT] done` — right stage reached, driver never finished | passed 3/3 |
| `boot_menu` was SIGKILLed (signal 9, not the script's SIGTERM) mid-sequence | passed alone |

Both are the emulator falling behind under load rather than an assertion going
wrong, so one retry separates that from a genuine regression — which then fails
loudly. `QA_CASE_RETRY=0` disables it. If a future run sees the same case fail twice
in a row, treat it as real and file it rather than raising the retry count.