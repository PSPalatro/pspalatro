# CHG-1857-dirty-build-marker

## A dirty tree now says so in the build number

## The gap

`VERSION_BASE` is `git rev-list --count HEAD`, so an uncommitted change does
not move it. A worktree build and the build before it therefore announce the
same number, which defeats the stated purpose of the scheme: "two different
builds can never present the same number."

The existing defence is a `__DATE__` / `__TIME__` stamp, which does differ — but
it is in `debug.log` and a compile-time stamp, not something anyone comparing
two builds actually reads.

## What this cost

Twice on 2026-09-27, and both times the version string was believed and the
answer was wrong:

- A #1853 playtest result was read as **refuting** the fix, when the binary under
  test predated it. The fix was never played at all.
- A #1846 build was reported as `v3187` by quoting a `debug.log` that another
  runtime had written while running a build **879 commits old**.

Both were caught by a hash comparison or by reading the binary with `strings` —
never by the version. That is the whole argument for this change: the mechanism
supposed to identify the build did not, and the fallback worked only because
something better happened to be available.

## The fix

`VERSION_TAG` gains a `-dirty` suffix when `git status --porcelain` is
non-empty. Untracked files count, because a new source file is as uncommitted as
an edited one and is the case most likely to be forgotten.

The suffix appears **only** when the tree is dirty, so a build of `main` and its
screen goldens are byte-identical to before. The number grows only in the exact
case where it was previously lying.

The check is the first thing `make version` prints, so a wrong build is visible
before it is deployed rather than after a playtest.

## Measured cost

The title screen draws `VERSION_SHORT " - Balatro v0.11"`, so a longer tag
reflows centred text. Measured by A/B at the same build number, against the
same anchor:

| Build | Over tolerance |
|---|---|
| `v3193` (clean) | 0.284452 |
| `v3193-dirty` | 0.284566 |
| **delta from the suffix** | **0.000114 — ~149 pixels** |

That is well inside the 0.5% tolerance.

**A false alarm worth recording.** The first `title` golden run reported 28.5%
and it looked like the suffix broke the splash. It did not: the `title` anchor
was recorded at build 1051 and is 1142 builds stale, so it fails at 28.4% for a
clean build too. The same stale-anchor trap that made the #1847 button
measurements meaningless earlier in the day. The delta above is only meaningful
because both numbers were taken against the same anchor.

## Not done

Hashing the built sources, as one option in #1857 proposed, would close the gap
completely — it identifies *which* uncommitted change, not merely that one
exists. It costs the "how far along is the project" readability the number
currently provides. `-dirty` makes the failure mode legible at negligible cost
and leaves the stronger option open.

The other incident in #1857 — a `debug.log` written by a different runtime —
is not a versioning problem and is not addressed here. There are 55 PSPalatro
runtimes on the machine; the log path is not tied to the binary that wrote it.

## Evidence

- `make version`: clean tree prints `v3193`, dirty prints `v3193-dirty`,
  untracked-only also prints `-dirty`.
- Binary self-report, no emulator involved: `pspalatro_v3193-dirty_c0842512`
  dirty, `pspalatro_v3193_c0842512` clean.
- `shop:3` golden: `pixel_ratio_over_tolerance: 0.0`, `GOLDEN PASS`.
- `title:0`: suffix delta ~149 pixels, inside tolerance. The 28.4% baseline
  failure is a stale anchor from build 1051 and is not caused by this change.
- Unit suite: 42/42, exit 0.
