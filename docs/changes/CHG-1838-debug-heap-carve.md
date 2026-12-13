# CHG-1838-debug-heap-carve

type: fix
status: done
area: build
tags: [debug, audio, memory]
---

# CHG-1838-debug-heap-carve

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`make DEBUG=1` died during init with zero frames rendered. The last log line was
`{"e":"init","step":"audio_load_ogg_from_archive","ok":false}`.

The issue named three unconfirmed candidates: `-O0` layout, the unity build,
and "an unrelated pre-existing breakage that #1825 merely exposed". All three
were wrong. Measured on `github/main` (`30eb41f3`), same runtime, same emulator:

| build | init line | frames |
|-------|-----------|--------|
| `make DEBUG=1` | `audio_load_ogg_from_archive ok:false` (last line) | 0 |
| `make` | `audio_init_music_contexts ok:true` | 2329 |

So it *is* DEBUG-specific — but not for any of the stated reasons. There was no
`ogg_open_failed` event in the failing log, which places the failure *before*
`ov_open_callbacks`, in the early `-1` path at `src/audio.c:513`.

The cause: `src/main.c` carved a smaller heap for DEBUG (11 MiB) than for
release (11.5 MiB), on the premise that the DEBUG static image was heavier
(~12.1 vs ~11.93 MiB) so 11.5 no longer fit the 24 MiB user partition (PSP-13).
That premise is stale — the DEBUG image measures **11.70 MiB** (`psp-size`),
below the ~12.1 MiB assumed.

## Approach

Give DEBUG the same 11.5 MiB carve as release. The partition arithmetic fits:
11.70 + 11.5 = 23.20 MiB against 24 MiB, ~0.8 MiB slack.

The 512 KB shortfall was fatal because #1825's fix loads each music track as a
whole in-memory buffer — `music1.ogg` is 2.94 MB — on top of a ~6-8 MiB working
set (PSP-12). In an 11 MiB carve `malloc` returns NULL, `archive_load_file_entry`
bails at its `if (!buffer) return NULL`, the caller returns -1, and `main.c`'s
guard fails init.

**#1825's return-value check was doing its job.** It converted a silent broken
handle into a loud, located boot failure. Nothing is suppressed here; the heap
is the defect, and it is fixed at the heap.

## Tasks

- [x] Reproduce on clean `github/main` and capture the failing init line
- [x] Discriminate DEBUG vs release on the same commit and runtime
- [x] Establish the cause from the log (early -1 path, not `ov_open`)
- [x] Verify the partition arithmetic with `psp-size`
- [x] Fix the carve and re-measure both builds

## Verification

- [x] `make DEBUG=1` boots: `audio_init_music_contexts ok:true`, 2446 frames
- [x] `make DEBUG=1` loads `music1.ogg`: `Ogg file "resources/sounds/music1.ogg" loaded (slot 0)`, zero `ogg_open_failed`
- [x] `make` boots: `audio_init_music_contexts ok:true`, 2329 frames
- [x] `make pre-merge-check` passes

## Context sync

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

The falsifying test was one number. Changing only the DEBUG carve to 11.5 MiB
and rebuilding with `-O0` and the unity build untouched made the same commit
boot. That isolates the heap as the sole cause and rules out the other three
candidates by construction, rather than by argument.

Gotcha worth keeping: `debug_log_event` writes to the game's version-stamped
`debug_<version>.log`, not emulator stdout. A failed `ov_open` would therefore
*not* appear in a ppsspp log — absence of `ogg_open_failed` is what proved the
failure was upstream of `ov_open`.

This unblocks the #1829 probe, which needs a booting `DEBUG=1` build.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]