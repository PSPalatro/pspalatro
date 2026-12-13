---
type: change
status: archived
area: project
tags: [chg, host,linux,malloc,header]
created: |
---

# CHG-1373-host-linux-malloc-header

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

The host unit-test build was macOS-only and nothing could see it (#1373). `src/types.h:40` is inside the `HOST_TEST` branch:

```
#include <stdint.h>
#include <malloc/malloc.h>   /* line 40 — Apple-only */
void *memalign(size_t align, size_t sz);
```

`malloc/malloc.h` is a Darwin header; glibc ships no such path, so on Linux every translation unit of the CI Unit Tests job dies before it compiles: `fatal error: malloc/malloc.h: No such file or directory`, four TUs, `make: *** [Makefile:380: test_game_util] Error 1`, exit 2. Only `test_example` (which does not include `types.h`) builds, so the job cannot pass, and no Linux contributor can run the host tests at all.

Nothing caught it because repo Actions had been disabled since 2026-08-21: every job failed in ~3 s with no runner assigned, so no build ever ran. Switching Actions on 2026-09-12 produced the first real signal.

The include is also dead weight — `git grep -n 'malloc_zone\|malloc_size\|malloc_good_size' -- src tests` returns nothing, and the next line already declares `memalign` by hand.

## Approach

Delete the include, leaving a comment that records why there is no malloc header in the host branch, so it does not get re-added.

Nothing else in the host branch depended on it: the Darwin build does not need the declaration (libSystem provides `memalign` and `stdlib.h` already includes it), and the Linux build gets it from glibc.

## Tasks

- [x] remove `#include <malloc/malloc.h>` from the `HOST_TEST` branch
- [x] comment the removal so the Darwin-only include is not reintroduced
- [x] change record + INDEX row

## Verification

- [x] `make -C tests/unit` on Darwin — the four TUs that fail on Linux compile (only pre-existing `COLOR_YELLOW`/`COLOR_DARK_GREY_2` macro-redefinition warnings)
- [x] `make -C tests/unit run` on Darwin → `All suites passed`
- [x] Linux half: this PR's Unit Tests (Host) job (run `34695821123`) — the `malloc/malloc.h` error is gone and the suite links 14 of 15 test binaries. The job still fails, on an unrelated Linux-only link error it could not reach before: `test_input_matrix` → `undefined reference to game_continue_endless` (#1377)

## Context sync

- [x] No — no context document describes the host build's platform assumptions; `git grep -ln 'malloc/malloc.h' -- '*.md'` finds nothing. `AGENTS.md`'s build/test guidance is unchanged by this.

## Notes

- Found by the Actions re-enablement probe (run `34695257191`), alongside #1374 — the two real Linux-only failures that the runner-less era had been masking.
- This fix exposed the failure that now stops the job rather than causing it: the header had to compile before the linker could object. #1377 (the link) and this change must both land before Unit Tests (Host) can go green.
- Deliberately out of scope: `tests/unit/Makefile` drops both sanitizers on Darwin (line 7-10) because ASan aborts under macOS, so macOS host runs get no UBSan coverage while Linux gets both. That is #1297.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
