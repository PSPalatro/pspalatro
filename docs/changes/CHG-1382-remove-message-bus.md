---
type: change
status: archived
area: project
tags: [chg, remove,message,bus]
created: |
---

# CHG-1382-remove-message-bus

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

The cross-session message bus (`node ~/.config/opencode/scripts/bus.js`, with
`issue.claimed.<N>` topics and `send` / `check` / `stats` subcommands) belonged to the
opencode platform project, which is now deprecated — so it is no longer used and must come
out of the project rather than linger as instructions that describe a channel nobody reads.

It is not merely deprecated in principle; it is empty in practice. `bus.js stats` reports
**0 inboxes and 0 topics**, so the coordination it appeared to provide was not happening:
claims announced to it were never visible to another session. The one signal that does
travel between sessions is the GitHub `in-progress` label, which the pre-flight check
already read.

The bus was carried by the live project surface in five places:

| Carrier | References | Role |
|---------|-----------:|------|
| `AGENTS.md` | 5 | "Cross-Session Communication" section + claim/release command table |
| `scripts/pre-flight-claim-check.sh` | 4 | "Check 1" — the bus half of the claim check |
| `scripts/session-start.sh` | 2 | announce-to-bus block + inbox/status report |
| `scripts/bootstrap-worktree.sh` | 1 | prereq warning naming `bus.js` |
| `scripts/bus-archive.sh` | 1 | exists only to archive bus inboxes |

This is the same class of drift the repo has hit before: prose in `AGENTS.md` describing
tooling that no longer exists, read by the next agent as if it did.

## Approach

- **`scripts/pre-flight-claim-check.sh`** — keep the documented contract (exit 0 free /
  1 claimed / 2 cannot determine) but read a single source, the GitHub `in-progress` label.
  When `gh` is unavailable or the issue cannot be read the script now exits **2**, which is
  what `AGENTS.md` always said a "cannot determine" was, instead of silently reporting OK.
- **`scripts/session-start.sh`** — drop the `BUS_SCRIPT` lookup, the session-start
  announcement, and the bus/inbox section; renumber the remaining sections; `--agent`
  now reads `$PSP_AGENT` (the old `$OPENCODE_AGENT` named the deprecated platform and was
  set by nothing this repo still runs).
- **`scripts/bus-archive.sh`** — deleted; archiving bus inboxes is its only purpose.
- **`AGENTS.md`** — remove the "Cross-Session Communication" section, restate the claim
  check as one source, and reduce the claim/release table to the two `gh issue edit` calls.
- **`scripts/bootstrap-worktree.sh`** — the prereq warning now names what still needs
  `node` (`scripts/seed-memory.sh`, the memory MCP tooling).

Found on the way: `session-start.sh` compared against **`develop`**, retired in #1349, so
`REF` was always empty and the ahead/behind line always printed "(develop not found…)". It
now resolves `github/main` (falling back to `main`) — which exposed a second, masked bug:
the split of `git rev-list --left-right --count`'s `N<TAB>M` used `${AB%%\t*}` and
`${AB##*\t}`, a literal backslash-t that bash does not expand, so both halves came out as
`0\t0` and the "even with" comparison silently took the wrong branch. Both are fixed
(split with `IFS`-aware `read`), since the file was open and the block was being touched.

## Tasks

- [x] Remove the bus from `AGENTS.md`, `pre-flight-claim-check.sh`, `session-start.sh`,
      `bootstrap-worktree.sh`
- [x] Delete `scripts/bus-archive.sh`
- [x] Repoint the claim check at the GitHub label alone
- [x] Fix the retired-`develop` / tab-split bugs the repoint exposed

## Verification

- [x] `bash -n` clean on all three edited scripts.
- [x] Claim check exercised on all four documented paths: `#1381` (labeled `in-progress`)
      → exit **1**; `#1369` (open, unlabeled) → exit **0**; `#999999` (unreadable) → exit
      **2**; no argument → usage, exit **2**.
- [x] `scripts/session-start.sh` runs to completion: branch line now reads
      "even with github/main", AI-enabler / memory / in-progress sections intact.
- [x] `git grep -n 'bus\.js\|issue\.claimed'` over the live surface returns only this
      record and the deprecated `.opencode/` tree (see Notes).
- [x] `scripts/check-chg-record.sh` passes (record + row below).

## Context sync

- [x] Yes — `AGENTS.md` is the arriving agent's contract and is edited here.

## Notes

- **Not in scope:** the deprecated `.opencode/` platform tree (139 files) still carries the
  bus in its own config — `.opencode/skills/platform-orchestration/SKILL.md` and
  `.opencode/agents/orchestrator.md`, 12 references each. Whether to delete that tree
  wholesale, keep only the porting skill it holds, or leave it alone is a separate decision
  and is tracked on the issue; this branch stops the *live* project surface from instructing
  agents to use a channel that no longer exists.
- `shellcheck` reports two pre-existing `SC2034` warnings here (`AHEAD_STAT`, `AI_RESULT`
  assigned and never read); they predate this branch and CI runs no shellcheck (its "Code
  Style" job is `git clang-format` over `src/` only), so they are left alone rather than
  folded into a bus-removal diff.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
