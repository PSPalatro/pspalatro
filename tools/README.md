# PSP-latro toolkit — `tools/`

Standalone operational scripts for the PSP-latro workspace. None of these touch
game code (`src/`, `Balatro V0.11/`, build targets); they are automation around
issues, PRs, and verification.

## ⚠️ Pagination is mandatory for every board sweep

`multica issue list` **defaults to 50 results and caps at 100 per request**
(`--limit` default 50; `--offset` for paging). Any script that issues a single
`multica issue list` silently drops every issue past the cap. During 2026-08-21
triage a single call reported "50 issues" when 253 existed. This corrupted
routing, triage counts, and stale-sweep correctness.

**Every sweep must page.** Use the helper below — do NOT call
`multica issue list` directly from a loop over issues.

## `multica-list-all.sh` — the paging helper

Pages `multica issue list` until every matching issue is fetched and emits one
combined `{"issues":[...]}` JSON document.

```bash
# Full board (whatever single calls get wrong):
tools/multica-list-all.sh --out /tmp/all.json

# Filtered, e.g. the in_review tickets for a project:
tools/multica-list-all.sh --status in_review --project "$PROJECT" --out /tmp/x.json
```

It accepts the same flags as `multica issue list` (`--project`, `--status`,
`--assignee`, `--sort`, …), owns `--limit` (clamped to 100) and `--offset`
(auto-incremented), and stops when a page comes back short.

### Consumers (all must page)

| Workflow                  | Script                      | Notes                                  |
|---------------------------|-----------------------------|----------------------------------------|
| Verification Round Assembler | `assemble-round.sh`     | builds the on-device PASS/FAIL checklist |
| Board drain               | `merge-ready-cluster.sh`    | gate-merges the in_review cluster      |
| GitHub sync               | `verify-pr-linkage.sh`      | audits PR↔issue linkage across board   |
| Pipeline health stale-sweep | (platform autopilot)     | must page — see `multica-working-on-issues` skill |

`test-list-all.sh` is the regression guard: it asserts a full-board sweep
returns every issue (limit-independent total, and strictly more than a single
capped call). Run it after any change to the helper.

## Scripts

- **`assemble-round.sh`** — pull `in_review` tickets with a linked PR, emit a
  PASS/FAIL checklist, attach it, and post to the verification-build issue.
- **`merge-ready-cluster.sh`** — gate-merge OPEN PRs for `in_review` tickets.
  Defaults to `--dry-run`; use `--apply` to merge. Refuses non-`MERGEABLE` PRs.
- **`verify-pr-linkage.sh`** — audit issues for a linked PR (webhook) or
  `pr_numbers` metadata; flag code-changing tickets with neither.
- **`multica-list-all.sh`** — paging helper (see above).
- **`test-list-all.sh`** — pagination regression test.
