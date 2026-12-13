---
type: doc
status: done
area: project
tags: [audio, tests, memory-safety]
---

# CHG-2063-audio-ogg-callback-bounds

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`audio_ogg_callback_read_ogg()` trusted `of->cur_ptr` and clamped the LENGTH:

```c
size_t len = size1 * size2;
if ( of->cur_ptr + len > of->file_ptr + of->file_size )
    len = of->file_ptr + of->file_size - of->cur_ptr;   /* negative -> wraps */
memcpy( dst, of->cur_ptr, len );
```

With `cur_ptr` outside `[file_ptr, file_ptr + file_size]` the subtraction is
negative, becomes a near-`SIZE_MAX` `size_t`, and the `memcpy` runs off the end
of the allocation — a fault mid-decode on the PSP. Forming `cur_ptr + len` is
itself undefined behaviour once `cur_ptr` is past the end, so the comparison
meant to catch the overflow performs it.

**The issue's quoted `audio_ogg_callback_seek_ogg` is stale.** It reports the
seek as clamping nothing; the seek on `main` (src/audio.c:427-434, since
2373cdbb) already pulls `cur_ptr` back to `file_ptr` or `file_ptr + file_size`
and returns -1. So a wild seek cannot produce the bad state, and the read's
`len` subtraction is non-negative on every path that goes through the seek. The
issue's theory of the mechanism does not hold.

The defect is still real, and the seek's clamp is what conceals it: the read
now depends on EVERY OTHER WRITER holding the invariant. `fh` is an opaque
`void*` the decoder holds, `cur_ptr` is a plain writable field, and both loaders
assign it directly (`of->cur_ptr = (char*)ogg_data`, src/audio.c:521 and :655).
There is no test anywhere near the file — `src/audio.c` was linked by no test
target — and no golden can catch it, since a fault during decode produces no
frame at all.

The reason it was untestable is itself the finding: `src/audio.c` includes
`<vorbis/vorbisfile.h>`, the host has no libvorbis, and with no header for it
the translation unit **cannot be compiled on the host at all**. The existing
`tests/unit/test_audio.c` covers these four callbacks by COPYING them out of
audio.c by hand (its own header says "Callback implementations (inlined from
audio.c)"). A copy agrees with the source by construction and cannot observe it
changing, so that coverage was decorative.

## Approach

**Clamp in the READ, and keep the seek's clamp.** The read is the only place
`cur_ptr` is dereferenced, so it is the function that has to be safe for every
caller; the seek's clamp is what makes the libvorbisfile contract correct (a
rejected seek must report failure rather than silently succeed) and is what
`audio_ogg_stream_seek` -> `archive_stream_seek` already does. The two paths now
agree: both bound the position, and additionally the read cannot over-read even
when handed a bad `fh`. Placing the guard only in the read was chosen over
placing it only in the seek because the seek guard leaves the read's own
subtraction one bad `cur_ptr` away from a `memcpy` off the allocation.

The new read bounds the position, then compares the REMAINING bytes against
`len` — so `cur_ptr + len` is never formed at all.

The two directions are deliberately asymmetric, and the asymmetry is asserted:
past the end a read returns **0** (there is nothing left, and the decoder
already handles a 0 read as EOF); before the start the position is pulled to
`file_ptr` and the read proceeds, because returning 0 there would report EOF
for data that is present and would silently truncate a track.

`tests/unit/stubs/vorbis/vorbisfile.h` is the new host shim. It declares only
what audio.c needs to compile; the `ov_` entry points are weak stubs in the
suite, so no decoder is needed and the callbacks under test are the real ones.

## Tasks

- [x] Read the seek before deciding where the clamp belongs — it already clamps, which contradicts the issue
- [x] Add `tests/unit/stubs/vorbis/vorbisfile.h` so the real `src/audio.c` compiles on the host at all
- [x] Add `tests/unit/test_audio_ogg_bounds.c` linking the real `src/audio.c` (read at the boundary; seek past the end then read; seek before the start; read past the end from a valid position; `tell` agreement after each)
- [x] Bound the position and the short count in `audio_ogg_callback_read_ogg`; leave the seek's clamp in place
- [x] Declare the `_SRCS`/`_TARGET` block and regenerate `targets.mk` (96 suites); do not touch `TEST_TARGETS`
- [x] Write `tests/unit/mutate_audio_ogg_bounds.sh` and get a clean mutation table, identical across three runs
- [x] Prove the suite links the REAL audio.c, not a copy — the mutation control is the proof

## Verification

- [x] Build passes (`make clean && make`) — PSP EBOOT builds, confirmed by `pre-merge-check.sh` step 1a
- [x] Tests pass (`make test`) — `make -C tests/unit all` green, 96 suites, exit 0
- [x] Visual verification — N/A, no UI change and no frame changes

Mutation table (`tests/unit/mutate_audio_ogg_bounds.sh`, identical across three consecutive runs):

| Row | Mutation | Exit | Verdict |
|-----|----------|------|---------|
| control | unmutated fixed source | 0 | passes as required |
| M1 | the issue's original arithmetic, restored verbatim | 138 (SIGBUS) | CAUGHT |
| M2 | position clamps removed, short count kept | 138 (SIGBUS) | CAUGHT |
| M3 | position clamp kept, short-count return removed | 134 (SIGABRT) | CAUGHT |
| M4 | the SEEK's own clamp removed | 134 (SIGABRT) | CAUGHT |
| restore | pristine restored, `cmp`-verified | 0 | source byte-identical |

M1 is the control the issue asks for: reintroducing the original arithmetic
makes the suite fault, so the suite is testing the defect and not the shape of
the code. M2 is the one that matters most — it is a fix that looks correct and
only fails on a bad `fh`. M3 pins the short-count return so a future fix that
bounds the position but forgets the count is caught. M4 is CAUGHT, which is a
result about the SEEK rather than about the read, and is discussed below.

Two script-level traps were hit and fixed while producing this table, both of
which had been making the table report a false verdict:

- **A malformed mutation reported as a pass.** The M1 splice replaced to the
  first `\n}`, which cut the function body and left an extraneous brace, so the
  row failed to BUILD. `BUILD_FAILED` was being folded into "CAUGHT", so a row
  that tested nothing read as a row that caught the bug. Build failure is now
  its own INVALID verdict, and M1 splices on the signature and the body's tail
  marker.
- **A stale binary made the table nondeterministic.** `touch src; make` compares
  mtimes, and a mutation applied and reverted inside one mtime tick leaves a
  binary newer than the source it was built from. The same table reported M1 as
  CAUGHT on its first run and as SURVIVOR on its second, from identical source.
  `run_suite` now `rm`s the binary first, and asserts it was produced. Three
  consecutive runs are now byte-identical.

Both were caught by running the table more than once and by reading the exit
codes rather than the verdicts.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The seek's clamp stays, and M4 explains why that is a real finding rather
than a redundant guard.** With the read's own bound in place, removing the
seek's clamp still fails the suite — because the suite asserts the seek's
RETURN VALUE and `tell` position, not just memory safety: libvorbisfile relies
on a rejected seek reporting failure, and a silently-successful out-of-range
seek is a contract violation even when no memory is corrupted. So the suite
covers the two properties separately, and neither guard is redundant.

**What this evidence does not cover.** No frame changed and no PSP build was
run: the affected path is a host-side memory-safety bound in an audio decode
callback, and a fault there produces no frame, so no golden can confirm or
contradict it. The suite exercises the file-backed callbacks directly with no
decoder, so it does not prove libvorbisfile's own seek sequences stay in range —
it proves the callbacks are safe for any sequence, including ones outside it.
`make golden-test` was not run and cannot be: no runtime archive is present in
this environment, and the change needs no capture.

**`tests/unit/test_audio.c` still carries its hand-copied callbacks.** Its
copies are now redundant with the real-linking suite for the four OGG
callbacks, and leaving them means two versions of the same logic to drift. They
were not removed here because that file's cases also cover the mixer, SFX slot
allocation and settings gating, which this change does not touch; splitting it
is a separate cleanup. Worth doing: the copies are the reason a reader could
believe the callbacks are covered when `src/audio.c` was linked by nothing.

**Deliberately not touched: `audio_ogg_stream_*`.** They delegate to
`archive_stream_seek`, which has bounds handling of its own, so they are not
affected by this defect. Left alone deliberately rather than by omission.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
