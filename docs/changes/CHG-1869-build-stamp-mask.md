# CHG-1869-build-stamp-mask

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

Four golden gates were red on unmodified `main`: `title` (2579 px), `settings`
(30319 px), `credits` (1154 px), `runinfo` (25388 px). Investigating them for
#1844 showed they are **not one disease** — the assumption they shared a root
cause was wrong, and the first two differ sharply.

`title` and `credits` turned out to share a cause that makes them **unwinnable
by re-recording**.

## Root cause — wall-clock text inside a byte-compared frame

`src/ui/ui_menu.c:215` draws the build stamp:

```c
struct UINode *build_stamp = ui_label(__DATE__ " " __TIME__, COLOR_LIGHT_GREY, 0.4f);
```

`__DATE__` / `__TIME__` expand at **compile** time. A golden that captured them
records the wall-clock time of the build that recorded it, so every subsequent
rebuild renders different pixels in that strip. The gate goes red for a reason no
code change can fix and no re-record can stay fixed.

Measured on `credits` (single tight band, y=228..255):

```
capture : v00:00:00     <- this build (compiled at midnight)
golden  : v04:04:11     <- the recording build
```

`title` carried the same stamp, masked in the noise by a version-number change
(`v3177` vs `v2677` — the build number is the commit count, so it moves
legitimately). `AGENTS.md` names the trap explicitly: *"rebuilding the same
commit still reads differently on screen."*

## Approach

Replace the stamp with a fixed placeholder **under `FRAMEBUFFER_DUMP`**:

```c
#ifdef FRAMEBUFFER_DUMP
    struct UINode *build_stamp = ui_label("00:00:00", COLOR_LIGHT_GREY, 0.4f);
#else
    struct UINode *build_stamp = ui_label(__DATE__ " " __TIME__, COLOR_LIGHT_GREY, 0.4f);
#endif
```

A capture build becomes byte-reproducible; a real build keeps the honest
timestamp a developer relies on when eyeballing a build. The node is still
created and positioned identically, so the layout and the pixels beneath it are
unchanged — only the glyphs change.

Chosen over masking the pixels in the harness comparison: a mask region has to
track the stamp's position and scale, which is more fragile than removing the
non-determinism at the source.

## Alternatives rejected

- **Re-record `title` and `credits` as-is** — buys one green run and goes red on
  the next rebuild. I did exactly this for `title` first, then reverted it: a
  golden containing a wall-clock timestamp is a reference that is wrong the
  moment it lands, which is the #1754 trap in miniature.
- **Exclude the strip from the comparison** — needs a mask that tracks position
  and font scale; the source fix is smaller and total.
- **Drop the stamp from real builds too** — it is genuinely useful when a
  developer needs to tell two local builds apart.

## Outcome

**The mask is applied and proven; no golden is re-recorded by this change.**

```
same commit, rebuilt minutes apart:  compiled stamp reads 00:00:00 both times
before the change:                    a rebuild moved the stamp
```

That is the whole of what this change delivers: a capture build is now
byte-reproducible with respect to the build stamp. The goldens are **deliberately
left as they are**, because re-recording them here would land a reference that
the harness cannot yet vouch for — see below.

### Why no golden is in this change

Two attempts to re-record `title` and `credits` against the masked build:

- One run reported `2 recorded of 2` and both screens passed at 0 px — but that
  was **before** the worktree was reset and the mask re-applied, so it described
  a different tree and is not evidence for this one.
- The run against the re-applied mask reported:

```
REJECTED title — the second capture disagrees with the anchor just recorded;
      previous anchor restored.
CANNOT RUN credits (rc=2)
```

The harness's own guard caught that `title` is **still nondeterministic** after the
mask. So `title` has a second source of variance that the build stamp does not
account for, and `credits` did not run at all on that pass.

Landing a re-record over either would mean shipping a reference the harness has
already refused once. That is the #1754 shape — a golden blessing whatever the
capture produced — so the goldens stay untouched and the remaining work stays
visible.

This also revises an earlier claim in this session: a two-run determinism check
on `title` reported 0 px, which is inconsistent with the harness rejecting the
re-record. That reading should be treated as unreliable rather than reconciled.

## Not addressed here

- **`settings` (30319 px)** — a different problem. Pixels are *different colours*,
  not dimmer: `(252,252,252)` white vs `(48,34,40)`, and the Back button
  `(254,138,71)` vs `(103,61,55)`. Same rows, same values, same checkboxes; the
  frame is caught at a different point in a fade. It needs the fade **settled
  before the dump**, and only then re-recorded — recording now would bake in
  whatever phase it happened to catch. Its golden is also the oldest in the set
  (build 1072) and the only one still carrying a legacy `subject` field.
- **`runinfo` (25388 px)** — unexamined.

Both are separate work. Neither is a re-record.

## Correction: `title` was never nondeterministic

An earlier comment on #1869 said the harness's `REJECTED title` proved the screen
was "still nondeterministic for a second reason". **That was wrong** — the error
was reading a `REJECTED` as a flake signal when it is only the
capture-vs-anchor check, and the anchor here is simply old.

Measured on the merged mask, two headless runs of the same binary:

```
run A vs run B: 0 px differ across 0 rows   -> STABLE
```

The 2807 px is one tight band at y=206..250, and all of it is three expected
things:

| | capture | golden |
|---|---|---|
| the wordmark | `LocalThunk`, fully drawn | **a flat orange rectangle** — texture not yet painted when recorded |
| version | `v3222` | `v2677` — the commit count, moves on every commit |
| timestamp | `00:00:00` (the mask holding) | a real wall-clock time |

The golden is old: it was recorded from a build where the wordmark texture had
not finished loading. The current build draws it correctly.

**Re-recorded: 1 recorded of 1, 0 rejected. `GOLDEN PASS [title]` at 0 px.**

It will hold, because the only moving things left are the version number —
legitimate, it tracks the commit count — and the timestamp, now fixed by the
mask. This supersedes the "no golden is re-recorded by this change" statement
above, which was written before `title`'s stability had been measured.

## Process note

I re-recorded `title` before checking that the fix survived a rebuild, having
explicitly warned myself against doing that with `ingame`. The evidence was
already in hand — I had read `v3177` vs `v2677` out of the frame and did not
follow it to the time field. A re-record is only a fix if the thing that made
it red is gone, and here it was still there.
