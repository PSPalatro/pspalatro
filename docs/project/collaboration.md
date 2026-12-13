---
type: doc
status: done
area: project
tags: [collaboration, team, shared-context]
priority: p1
---

# Team Collaboration

**Current** — how the plan and build agents share context: the vault, OpenLore, git and the issue queue.

**TL;DR:** Shared context between OpenCode and Hermes for team collaboration.

## Overview

Team collaboration enables multiple AI agents to work together on the same project.

## Shared Context

### 1. Obsidian Vault

Both tools share the same Obsidian vault:
- `<local>/PSP-latro-clean`

### 2. OpenLore Analysis

Both tools share the same OpenLore analysis:
- `.openlore`

### 3. Git Repository

Both tools work on the same git repository:
- Same branch, same commits

## Collaboration Patterns

### 1. Plan → Build

```
plan: Design feature in Obsidian
build: Implement feature in code
plan: Review implementation
```

### 2. Build → Plan

```
build: Encounter design question
plan: Make decision, update docs
build: Continue implementation
```

### 3. Parallel Work

```
plan: Design next feature
build: Implement current feature
```

## Communication

### Via Git

```bash
# Build commits
git add .
git commit -m "feat: implement feature A"
git push

# Plan pulls
git pull
```

### Via Obsidian

```
plan: Write design doc in Obsidian
build: Read design doc from Obsidian
```

### Via GitHub

```
plan: Create issue
build: Work on issue
plan: Review PR
```

## Shared Skills

Both tools use the same skills:
- `orient` — Use OpenLore to find code structure
- `doc-read` — Read Obsidian docs
- `doc-write` — Write/update docs
- `parity-check` — Verify against Balatro
- `workflow` — Standard dev workflow

## Best Practices

### 1. Coordinate Work

- Use GitHub issues to track work
- Update Obsidian docs with decisions
- Commit frequently

### 2. Avoid Conflicts

- Work on different files
- Use feature branches
- Pull before pushing

### 3. Share Context

- Update Obsidian docs
- Commit meaningful messages
- Use OpenLore for code structure

## Agent Roles

| Role | Responsibility | Tools |
|------|----------------|-------|
| **build** | Build, test, implement code | OpenLore, PPSSPP, GitHub |
| **plan** | Design, architecture, decisions | Obsidian, OpenLore |

### Why Simple?

- **Less coordination** — Only 2 agents to manage
- **Clear boundaries** — Build does code, plan does design
- **Faster decisions** — No handoffs between specialists
- **Easier debugging** — Fewer moving parts

### When to Add More

Add specialized agents only when:
- A task is clearly bounded and repeatable
- The specialist is significantly faster
- The coordination overhead is worth it

## Shared State

### 1. Obsidian Vault

All agents read/write to the same vault:
- Design specs → `docs/design/specs/`
- Architecture → `docs/architecture/`
- Decisions → `docs/changes/`

### 2. OpenLore Analysis

All agents use the same code analysis:
- Call graphs → `npx openlore orient`
- Dependencies → `npx openlore analyze_impact`
- Insertion points → `npx openlore suggest_insertion_points`

### 3. Git Repository

All agents commit to the same repo:
- Feature branches for each task
- PRs for review
- Main for integration

### 4. GitHub Issues

All agents track work via issues:
- Assign issues to agents
- Update issue status
- Link PRs to issues

## Conflict Resolution

### 1. File Conflicts

```bash
# If two agents modify the same file:
git pull
# Resolve conflicts
git add .
git commit -m "resolve: merge conflict in [file]"
```

### 2. Design Conflicts

```bash
# If agents disagree on design:
# 1. Check Obsidian docs for existing decision
# 2. If no decision, create ADR
# 3. Follow ADR
```

### 3. Code Conflicts

```bash
# If agents write conflicting code:
# 1. Use OpenLore to understand dependencies
# 2. Refactor to avoid conflict
# 3. Document decision in CHG file
```

## Progress Tracking

### 1. GitHub Issues

- Assign issues to agents
- Update issue status (todo, in-progress, done)
- Link PRs to issues

### 2. Obsidian Dataview

```dataview
TABLE WITHOUT ID
  file.link AS "Task",
  status AS "Status",
  priority AS "Priority"
FROM "docs"
WHERE status != "deprecated"
SORT priority ASC
```

### 3. STATUS.md

- Update `docs/STATUS.md` with progress
- Track overall project status
- Identify blockers

## Communication Protocols

### 1. Git Commits

```bash
# Use conventional commits
git commit -m "feat: add new joker"
git commit -m "fix: resolve memory leak"
git commit -m "docs: update API reference"
```

### 2. GitHub Issues

- Use issue templates
- Assign to agents
- Link to PRs
- Update status

### 3. Obsidian Docs

- Update design specs
- Document decisions
- Add See Also links

## See Also

- [[docs/project/WORKFLOWS|Workflows]]
- [[docs/project/GIT_WORKFLOW|Git Workflow]]
- [[HOME|Back to Home]]
