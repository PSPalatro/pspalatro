---
type: change
status: archived
area: project
tags: [chg, retire,opencode,platform]
created: |
---

# CHG-1384-retire-opencode-platform

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

#1382 removed the cross-session message bus from the live surface, but the platform that
carried it was still in the tree: `.opencode/` (139 tracked files — 95 skills, 30 agent
definitions, 5 project docs, `opencode.json`, the memory store), `.agent-of-empires/`,
`.openlore/`, three `AGENT_SMOKE_TEST*.md` files, and the tooling that read them
(`scripts/verify-ai-enablers.sh`, `scripts/seed-memory.sh`, plus `check-context.sh`'s scan
targets and `bootstrap-worktree.sh`'s steps 3 and 4).

Two things made this worse than dead weight. First, `.githooks/pre-commit` ran
`verify-ai-enablers.sh`, whose checks assert the presence of platform artifacts — in a fresh
worktree most of them cannot pass, so the hook blocked **every** commit and every session
bypassed it with `SKIP_AI_VERIFY=1`. A gate that is always bypassed is worse than no gate:
it trains the bypass. Second, the platform's instructions were still addressed to arriving
agents (`AGENTS.md`'s Memory MCP section, the claim/release table, the `See also` paths),
describing tools that no longer exist for them.

The memory store held nothing to lose: `.opencode/memory/` tracked only a `.gitignore`, and
no worktree had a `memory.json`. The knowledge worth keeping was the five project documents
and the Lua→C porting workflow.

## Approach

Move the knowledge, delete the machinery, repoint every reference the same commit.

**Kept (relocated):** `.opencode/project/{CONTEXT,WORKFLOWS,REFERENCES,GIT_WORKFLOW,CHANGE_RECORDS}.md`
→ `docs/project/`, and `.opencode/skills/lua-to-c-psp/SKILL.md` → `docs/porting/lua-to-c-psp.md`.

**Deleted:** `.opencode/` (after the moves), `.agent-of-empires/`, `.openlore/`†,
`AGENT_SMOKE_TEST.md`, `AGENT_SMOKE_TEST_PSP.md`, `AGENT_SMOKE_TEST_SELFHOST.md`,
`scripts/verify-ai-enablers.sh`, `scripts/seed-memory.sh`, and the enabler gate in
`.githooks/pre-commit`. † = reversed during the change; see Notes.

**Repointed (no dangling references left):** `AGENTS.md` (See also, Memory MCP section,
porting refs, claim/release table), `CONTRIBUTING.md`, `scripts/README.md`,
`scripts/check-chg-record.sh`, `scripts/check-context.sh` (scan targets),
`scripts/bootstrap-worktree.sh`, `scripts/session-start.sh` (sections 2 and 3),
`scripts/dev-watch.sh`, `scripts/semgrep-check.sh`, `scripts/ppsspp-port.sh`,
`scripts/workflow/pre-work.sh`, `semgrep-rules/no-malloc-free-hot-path.yml`,
`docs/mcp-ppsspp-spike.md`, `.gitignore`, and the relocated project docs.

Two exclusions were deliberate. **OpenLore** is a separate tool, not part of the opencode
platform, and `docs/visual-style-guide.md` relies on its `orient()`; its config and the
`orient()` guidance in `AGENTS.md` stay. **`scripts/check-context.sh`** is a general
doc-reference gate, not platform plumbing — it was kept and its scan targets repointed at
`docs/project/`, which also makes it the check that proves this change left no stale paths.

## Tasks

- [x] Relocate 5 project docs to `docs/project/`, porting workflow to `docs/porting/`
- [x] Delete `.opencode/`, `.agent-of-empires/`, 3 smoke-test docs, 2 platform scripts
- [x] Drop the AI-enabler gate from `.githooks/pre-commit`; renumber its steps
- [x] Remove `bootstrap-worktree.sh` steps 3–4 and the node prerequisite; `session-start.sh` sections 2–3
- [x] Repoint all 15 referencing files (docs, scripts, semgrep config)
- [x] `AGENTS.md`: See also, Memory MCP section, porting refs, claim/release table

## Verification

- `bash -n` clean on all 10 edited shell scripts (including `.githooks/pre-commit`)
- `scripts/check-context.sh` → exit 0, "all references valid" — the four context files it
  resolves now live in `docs/project/`, and no current doc points at a retired path
- `git grep` for `.opencode`, `verify-ai-enablers`, `seed-memory`, `bus.js`,
  `AGENT_SMOKE_TEST`, `agent-of-empires` outside dated records → only `AGENTS.md`'s new
  explanatory sentence, `docs/project/REFERENCES.md`'s recovery note, and unrelated
  `<local>/tmp/opencode` scratch paths in historical audits
- `git status --porcelain` → 166 paths: 6 added (`docs/project/`, `docs/porting/`), 145 deleted, 15 modified

## Context sync

`AGENTS.md`, `CONTRIBUTING.md`, `docs/project/{CONTEXT,REFERENCES,WORKFLOWS}.md`,
`docs/mcp-ppsspp-spike.md`, `scripts/README.md`.

## Notes

- **Stacked on #1382.** This branch is based on `issue/1382-remove-message-bus`, not `main`;
  its commit also carries the `AGENTS.md` claim/release table edit that #1382 could not land.
  #1382 merges first.
- `.openlore/` was deleted in the first pass and restored before commit — OpenLore is not the
  opencode platform, and removing it would have broken a documented capability.
- The per-domain skill library (95 files) is not lost: recover any file with
  `git show 102cb826^:<path>`, e.g. `.opencode/skills/psp-rendering/SKILL.md`. `REFERENCES.md`
  carries this note where the skill table used to be.
- The ppsspp MCP server keeps working: the wrapper and server sources live in `scripts/` and
  are wired per host, not through the retired `.opencode/opencode.json`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
