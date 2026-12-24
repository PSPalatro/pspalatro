---
type: doc
status: in-progress
area: project
tags: [cleanup,deps,release]
---

# CHG-2914-retire-tooling

Issues: https://github.com/scotthawes/PSP-latro/issues/2914 (and #2913, the multica half)

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The #2911 sweep kept `.maestro/` on the grounds that the maestro scripts reference it,
and deferred multica to #2913. That was one hop short: nothing calls the maestro
scripts, the OpenLore MCP is parked, and multica is a retired tracker whose entry
script is broken today.

- `git grep maestro-complete\|maestro-triage` outside the scripts returns only the
  change record from #2911.
- `~/.config/opencode/opencode.json` carries OpenLore under `_parked_mcp` with
  "openlore 315 calls last used 2026-09-06"; `AGENTS.md` still told every agent to
  call `orient()` before reading code.
- `scripts/workflow/pre-work.sh` step 1 is `multica repo checkout`, a command that no
  longer exists.

## Removed

| Path | Was |
|---|---|
| `.maestro/` (15 files) | playbooks, `current-issue`, `backlog.md`, `cue.yaml` for the maestro session flow |
| `scripts/maestro-complete.sh`, `maestro-triage.sh` | the two scripts the playbooks served; nothing called them |
| `.openlore/config.json` | analysis config for a parked MCP |
| `tools/multica-list-all.sh`, `assemble-round.sh`, `merge-ready-cluster.sh`, `test-list-all.sh`, `verify-pr-linkage.sh` | the multica board tooling and its tests |
| `tools/README.md` | documented nothing but those scripts |
| `scripts/workflow/pre-work.sh` | multica worktree bootstrap, broken since the tracker retired |
| `tests/unit/check_bootstrap_date_portable.sh` | the test for bootstrap's OpenLore age parser, which no longer exists |

## Edited

| Path | Change |
|---|---|
| `AGENTS.md` | OpenLore section gone; the maestro clause gone from the "when a document says something else" note |
| `docs/project/CONTEXT.md` | write-scope row no longer names `.maestro/playbooks/` |
| `docs/project/collaboration.md` | OpenLore stage, `orient` skill and tool-table rows replaced with the source tree |
| `docs/project/REFERENCES.md` | the OpenSpec corpus is described as the specs, not as openlore output |
| `docs/project/guide.md` | three "use OpenLore" steps now point at `git grep` |
| `docs/project/backup.md`, `docs/design/visual-style-guide.md` | stray OpenLore references reworded |
| `scripts/README.md` | workflow listing drops `pre-work.sh` |
| `scripts/check-context.sh` | no longer scans `.maestro/playbooks` |
| `scripts/bootstrap-worktree.sh` | Step 0's openlore prerequisite and Step 2's analysis stage removed |
| `scripts/verify-loop.sh` | the `command -v multica` comment-posting branch removed |
| `tests/gates/path-map.overlay.toml` | `.maestro/` and the already-deleted `daily/` prefixes removed |
| `tests/unit/check_mainline_doctrine.sh` | the openlore stub removed |
| `tests/integration/save_states/{capture_stage,verify_state}.sh` | the `<local>/tmp/multica-task-…` log and keyinject paths replaced by a repo-local `build/save-state/` default |

`scripts/workflow/post-fix.sh` and `integrate.sh` stay: they use `gh`.

## Verification

- [x] `check-doc-index.py` — corpus green (162 documents)
- [x] `scripts/check-context.sh` — all references valid
- [x] `scripts/check-no-game-assets.sh` — 1,875 paths, none game-derived
- [x] `tools/export_public_tree.py` — `findings none`, verdict ok
- [x] `make edit-gate` — **build ok**; exit 3 is the coverage gap for the 16 deleted
      non-code paths, which no host suite can link
- [x] shell syntax check on every edited script (`bash -n`)
- [ ] Visual verification — N/A, no rendered surface changed

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The lesson worth keeping: "X is referenced by Y" is not "X is used" — the #2911 sweep
stopped at the first hop and kept a tool because its own helper mentioned it. The
edges to check are the ones from an entry point (Makefile, hook, CI, a doc that a
human follows), not the ones between two dead things.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
