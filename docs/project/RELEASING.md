---
type: doc
status: done
area: project
tags: [release,versioning]
---

# Releasing

**Current** — how a release is cut, what its two numbers mean, and what may not be
published.

## Two numbers, one of which you type

| number | where it comes from | what it answers |
|---|---|---|
| **Build number** | `git rev-list --count HEAD` | exactly how much history is in this binary. Never typed, never bumped; it appears in every label, tagged or not |
| **Release version** | the `vX.Y.Z` tag on `HEAD` | which release a human is talking about. Typed once, when the release is cut |

A tagged build draws and titles as `v0.15.0 (4468)`; an untagged build keeps drawing
`v4468`. Nothing stores the release version in a file: it is read from the tag, so it
cannot drift from the commit (the decay that retired the old `VERSION` file, #1369).

`make version` prints the derivation for the current checkout.

## The scheme

- `0.MINOR.PATCH` until 1.0.
- **MINOR** when a release changes behaviour, adds features, or fixes a class of bug
  players can see. **PATCH** for a release that only fixes defects.
- **`1.0.0` is the first non-beta release.** Nothing above `0.x` before it.
- The release version only goes up. `scripts/release.sh` refuses a version that is not
  greater than the latest tag.

## Cutting a release

```bash
# 1. the tree you release must be the integration line, clean
git fetch origin main:refs/remotes/github/main
git switch --detach github/main

# 2. write the final notes (this is the release body, and it is required);
#    remove draft markers and fill all TBD/TODO placeholders before publishing
$EDITOR build/v0.16.0-notes.md

# 3. tag first, THEN publish — the GitHub API rejects a release whose tag it would
#    have to create when the repo's default branch takes a commitish (measured
#    2026-12-12: "tag_name is not a valid tag" until the tag was pushed by hand)
scripts/release.sh v0.16.0 build/v0.16.0-notes.md
```

`scripts/release.sh` prints the derived label, derives the GitHub repository from the
`origin` remote URL, validates the version against the scheme, refuses a dirty tree, a
HEAD that is not `github/main`, a reused version, notes with draft/TBD/TODO markers, or a
missing notes file, and only then tags, pushes and creates the release.

## What may not be published

The repository is all rights reserved, and its public snapshot deliberately excludes
material it cannot license. A release **never attaches a binary**:

- the EBOOT bakes game artwork into `.rodata` as carray atlases compiled from a
  gitignored local extraction, and loads the player's own `Balatro.exe` at runtime;
- `tests/integration/golden/` holds 34 PNG and 34 raw framebuffer dumps that depict
  game art — `PROVENANCE.md` says outright that "they cannot ship".

Build from source against your own copy instead; `scripts/deploy-card.sh` does it for a
memory card. The public-snapshot contents are decided in #2613.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
