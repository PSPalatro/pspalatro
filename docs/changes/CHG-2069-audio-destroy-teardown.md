---
type: doc
status: done
area: src
tags: [audio, memory-safety, teardown, bounds]
---

# CHG-2069-audio-destroy-teardown

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | <agent> |
## Context

`audio_destroy_ogg(int ogg_id)` in `src/audio.c` tore its slot only halfway. It
freed `file_ptr` and set it to NULL, and set `in_use = false`, but left `cur_ptr`
pointing **into the buffer it had just freed** and left `file_size` at its old
non-zero value. The slot ended up describing a file that no longer existed.

The claim was verified against the code before anything was changed. All four
writers of these fields were read, and the two release paths disagreed:

| path | `file_ptr` | `cur_ptr` | `file_size` | `in_use` |
|---|---|---|---|---|
| `audio_load_ogg_from_archive`, failed `ov_open_callbacks` src/audio.c:567-555) | NULL | NULL | 0 | false |
| `audio_destroy_ogg` src/audio.c:619-614) — **before** | NULL | **stale** | **stale** | false |

So the loader's failure path already knew what a released slot looks like, and the
teardown path did not. That disagreement is the defect, stated precisely.

It was latent, not live: `in_use = false` stops `audio_find_ogg_slot` src/audio.c:511)
handing the slot out while it is torn. But that is the *only* thing preventing it,
and the callbacks read exactly these fields **without consulting `in_use`**:

- `audio_ogg_callback_tell_ogg` (src/audio.c:461) returns `cur_ptr - file_ptr` —
  with a freed `cur_ptr` and a NULL `file_ptr`, that is pointer arithmetic on a
  dangling pointer, and not reliably 0.
- `audio_ogg_callback_read_ogg` (src/audio.c:383) computes its clamp from
  `cur_ptr` and `file_size` together, so the pair has to agree.

The issue also noted `ogg_id` is never bounds-checked before indexing
`g_ogg_files[ogg_id]`. Confirmed: the only caller is `audio_destroy_music_contexts`
(src/audio.c:97), which passes `g_music_tracks[i]`, so the argument comes from a
table the loader filled and cannot be out of range today. The capacity was read,
not assumed: `MAX_OGG_FILES` is a file-local `#define` at src/audio.c:48, value
**10**, and `g_ogg_files[MAX_OGG_FILES]` is the only declaration.

## What changed

`src/audio.c`, `audio_destroy_ogg`:

1. **Bounds check first.** `if (ogg_id < 0 || ogg_id >= MAX_OGG_FILES) return;`
   before any indexing. Placed before everything else, not just before the array
   access, so a refused id cannot reach `ov_clear` or the free path either.
2. **The whole slot is cleared.** `cur_ptr = NULL` and `file_size = 0` added
   alongside the existing `file_ptr = NULL` and `in_use = false`, making the
   teardown path agree with the loader's failure path.

`tests/unit/test_audio_ogg_bounds.c` — the suite #2063 introduced, which links the
real `src/audio.c` and so can reach this function at all. Two cases added rather
than a new file, because a new one would have duplicated #2063's vorbis stub and
its real-linking harness.

The cases are the **only** ones in that file that touch the real `g_ogg_files[]`
rather than a private copy of `struct OggFile`. That is what makes them meaningful:
`g_ogg_files` is a non-static global, so the suite reads the state the shipped
function actually left, not a state the test arranged. Asserting on a hand-built
copy would have proved nothing about the function under test.

Each case asserts four fields, not two, because "half torn" is precisely the
defect — a two-field assertion passes the old code. The teardown case then states
the consequence as behaviour: `tell` must answer 0 on a released slot, and a read
must report 0 bytes rather than reading from a freed buffer.

`arm_real_slot()` positions `cur_ptr` at `file_ptr + FILE_SIZE/2`, so a teardown
that forgets it leaves a pointer that is neither NULL nor equal to `file_ptr` — the
two distinguishable wrong answers.

## Verification

`make test_audio_ogg_bounds` from a clean relink — **8/8 pass**, including the six
pre-existing #2063 cases:

```
PASS: OggFile layout matches the copy under test
PASS: read at the boundary returns the short count then 0
PASS: seek past the end then read returns 0, never an over-read
PASS: seek before the start then read stays in range
PASS: read past the end from a valid position returns the short count
PASS: tell agrees with cur_ptr after every operation
PASS: a destroyed slot is fully released — file_ptr, cur_ptr, file_size, in_use
PASS: an out-of-range ogg_id is refused and touches no slot
ALL PASS
```

### The control: every mutation fails

| # | mutation | result | failure reported |
|---|---|---|---|
| M1 | revert the teardown (drop both new clears) | rc -6 (SIGABRT) | `slot 3 after destroy: cur_ptr=0x…, which points into the buffer just freed` |
| M2 | revert only the `cur_ptr` clear | rc -6 | `slot 3 after destroy: cur_ptr=0x…, which points into the buffer just freed` |
| M3 | revert only the `file_size` clear | rc -6 | `slot 3 after destroy: file_size=64, still describing the freed buffer` |
| M4 | remove the bounds check | rc **-10 (SIGBUS)** | crash inside `test_destroy_ogg_refuses_an_out_of_range_id` |
| — | restored | rc 0 | `ALL PASS` |

M3 confirms the two clears are independently pinned: dropping either one alone is
caught on that field specifically.

M4 deserves the note it earned. Removing the bounds check does not fail an
assertion — it **segfaults**, because `g_ogg_files[1000]` is a wild index. Proved
to be *our* case rather than an incidental one by running unbuffered: the last line
printed is `PASS: a destroyed slot is fully released`, so the suite dies on the
next call, the first out-of-range id. That is the honest signature of the missing
guard, and it is why the case is worth having even though it cannot report an
assertion.

### A measurement trap worth recording

The first M4 run appeared to pass, and so did a "restored" run immediately after it
— on a **correct** source tree. The cause was a stale binary: the mutation script
rewrote `src/audio.c` and ran `make` within the same second, and the binary was not
relinked. Every row in the table above was therefore re-measured with the test
binary deleted first, forcing a real relink. The control row (`restored`, rc 0) is
in the table precisely so a stale-object false pass cannot hide again.

This is the same lesson as the CWD bug in #2022 and the `mapfile` bug in #2052: a
result that was not produced by a real rebuild is not a result.

## Not done, deliberately

- **`g_ogg_files` was not made `static`.** It is a non-static global, and that is
  exactly what lets the suite observe a real slot after the real teardown. Making it
  private would remove the only means of testing this class of defect on the host,
  which is a bad trade for tidiness.
- **`MAX_OGG_FILES` was not moved into a header.** The suite duplicates it as
  `REAL_MAX_OGG_FILES 10`. A shared constant would be cleaner, but exporting it for
  one assertion widens the API for no runtime gain, and the bounds case fails loudly
  if the array ever grows past 10 rather than testing a stale bound silently.
- **The streaming path was not exercised.** `stream` is NULL in both new cases, so
  the `archive_stream_close` branch is stubbed and counted rather than driven. The
  counter is asserted not to move, which covers "a refused id closes nothing", but
  a real streaming teardown is not covered here.
- **No caller was changed.** `audio_destroy_music_contexts` passes a valid id today
  and is left alone; the guard belongs to the function, which is the point of #2069.

## Dependencies

#2063 was **not merged** when this work began — it was PR #2070, open on
`fix/2059-audio-ogg-callback-bounds` (commit `028bde5f`), and this branch was based
on that commit rather than on `main` so it could reuse #2063's vorbis stub and
real-linking harness. PR #2070 then merged (`0360cfd4`) while this branch was open,
so the branch was rebased onto `main` and #2063's commit dropped as already-applied.

The delivered branch is therefore **four files on current `main`** and no longer
stacks on anything:

- `src/audio.c` — the bounds check and the two added clears
- `tests/unit/test_audio_ogg_bounds.c` — two cases added to #2063's suite
- `docs/changes/CHG-2069-audio-destroy-teardown.md` — this record
- `docs/changes/INDEX.md` — its row

Verified on that base: `make test_audio_ogg_bounds` 8/8, `make test` all suites
passed, `check-chg-record.sh` green with one row, `make pre-merge-check` green.
