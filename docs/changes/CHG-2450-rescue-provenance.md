---
type: doc
status: done
area: project
tags: [change, hygiene, 2450, 2433, 2448]
---

# CHG-2450-rescue-provenance

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

Four branches are queued for pruning, and each carries a **PRESERVATION** commit whose
commit message is the only record of its rescue provenance. The work itself landed on
`main`; the message did not. Measured on `github/main` before this change:

```
$ git grep -n -E "PRESERVATION|rescued from a2|rescued from d3|nothing but this disk|833s" github/main
(no output)
```

The three change records those branches served (`CHG-2112`, `CHG-2114`, `CHG-2128`)
carry no rescue language either. Pruning the branches would therefore delete the only
copy of where the rescued work came from, which agent held it, and — for one branch —
the timing figure that caused the rescue.

| branch | commit | record it served |
|---|---|---|
| `rescue/2112-nested-worktree-check-wip` | `8739002860` | CHG-2112 |
| `rescue/2114-feature-parity-wip` | `b6b588ebc2` | CHG-2114 |
| `rescue/2128-item-position-divide-guard-wip` | `24d4d63a57` | CHG-2128 |
| `w-1990` | `c80517f94e` | none |

## Approach

Record the provenance where a reader of the work would look for it, and quote the
messages rather than paraphrase them — the message is the artifact being preserved, so
a summary of it would be a second copy that can drift. No branch is deleted here; the
prune is ticket #2451.

Placement, one decision per branch:

- **`rescue/2112`, `rescue/2114`, `rescue/2128`** → a short `## Rescue provenance`
  section appended to the matching `docs/changes/CHG-*.md`. Those records are what the
  branches served, so a reader arriving from the work finds the provenance there, and
  no new file is needed.
- **`w-1990`** → a section in `docs/audit/branch-reclamation-2026-10-11.md`, the audit
  that enumerated the residue set. It has no CHG of its own: its message is keyed to
  **#2024** (already recorded on `main` as `CHG-2024-input-zone-honours-arguments.md`)
  while the branch is named `w-1990`, so keying the provenance to either record would
  assert a branch-to-issue mapping the message does not make. The audit is the
  enumeration of the branches, so the branch-shaped record belongs there. That file is
  reachable from `docs/README.md` via `docs/audit/README.md`, so the doc-index gate is
  satisfied without a new index row.

The four quotes are verbatim `git show --format=%B <sha>` output.

## Tasks

- [x] Read each PRESERVATION commit with `git show --format=%B` and `git show --stat`
- [x] Append a `## Rescue provenance` section to CHG-2112, CHG-2114 and CHG-2128
- [x] Record the `w-1990` provenance in `docs/audit/branch-reclamation-2026-10-11.md`
- [x] Add this record and its `docs/changes/INDEX.md` row

## Verification

- [x] The five provenance strings return zero hits on `github/main` before this change
      and the four records after it (the grep above, re-run on the branch)
- [x] `make check-docs` passes (doc-index gate)
- [x] `bash scripts/check-chg-record.sh` passes (record gate)
- [x] `make pre-merge-check` exit code reported on the PR

## What I did not establish

- That each rescued branch's *content* is byte-identical to what landed on `main`. The
  messages say the work landed and the audit classifies the branches as landed, but I
  did not diff each branch against the commit that carried its work.
- Which commit on `main` each rescue became — the messages name the branch and the
  worktree, not the landing sha.
- For `w-1990`, the worktree path and the remote status at rescue time. The message says
  only "g stopped with this uncommitted. Preserved before triage."; it does not name a
  directory and does not say whether any remote held the work.
- Whether agent <agent>, `a2` and `d3` map to directories still present on this machine.

## Context sync

- [x] No — provenance notes appended to existing records; no key path, architecture or
      workflow document changed.

## Notes

- All four commits are authored by `scotthawes <scottlhawes@gmail.com>` between
  2026-10-02 and 2026-10-04.
- `w-1990`'s commit is headed `rescue(#2024): game_default_input_zone honours its
  arguments`; the branch name and the issue the commit serves disagree. The audit
  already classifies `fix/2024-input-zone-honours-arguments` as patch-equivalent on
  `main`, so the `w-1990` content is a second copy of the same #2024 work.
- This is amendment 2 of ticket #2448. The prune gate (#2451) uses amendment 1's
  criterion (2) judged over the whole delete set, not per branch.

## See Also

- [[docs/audit/branch-reclamation-2026-10-11|Branch reclamation audit]]
- [[docs/changes/CHG-2112-nested-worktree-and-conflict-dirs|CHG-2112]]
- [[docs/changes/CHG-2114-feature-parity-save-version|CHG-2114]]
- [[docs/changes/CHG-2128-item-position-divide-guard|CHG-2128]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
