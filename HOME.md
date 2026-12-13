---
type: index
tags: [index, home]
---

# PSP-latro Knowledge Base

## Quick Nav
- [[docs/README|Documentation Map]]
- [[docs/STATUS|Project Status]]
- [[docs/project/CONTEXT|Project Context]]
- [[docs/project/WORKFLOWS|Workflows]]
- [[docs/project/REFERENCES|References]]
- [[boards/project-board|Project Board]]

## Project Boards

```dataview
TABLE WITHOUT ID
  file.link AS "Board"
FROM "boards"
SORT file.name ASC
```

## Recent Issues

```dataview
TABLE WITHOUT ID
  file.link AS "Issue",
  default(file.frontmatter.status, "—") AS "Status",
  default(file.frontmatter.area, "—") AS "Area"
FROM "docs/issues"
SORT file.name DESC
LIMIT 10
```

## Daily Notes

```dataview
TABLE WITHOUT ID
  file.link AS "Date"
FROM "daily"
SORT file.name DESC
LIMIT 10
```

## By Area

```dataview
TABLE WITHOUT ID
  file.link AS "Doc",
  default(file.frontmatter.status, "—") AS "Status",
  default(file.frontmatter.area, "—") AS "Area"
FROM "docs"
WHERE type != "index" AND type != "issue"
SORT file.name ASC
```

## Recent Activity

```dataview
TABLE WITHOUT ID
  file.link AS "Doc",
  file.cday AS "Created"
FROM "docs"
SORT file.cday DESC
LIMIT 10
```

## Orphan Check

```dataview
LIST WITHOUT ID
  file.link
FROM "docs"
WHERE length(file.inlinks) = 0 AND length(file.outlinks) = 0
```

## Tag Index

```dataview
TABLE WITHOUT ID
  file.link AS "Doc"
FROM "docs"
WHERE contains(file.frontmatter.tags, "daily")
SORT file.name DESC
LIMIT 10
```

## Research Library

```dataview
TABLE WITHOUT ID
  file.link AS "Research",
  default(file.frontmatter.area, "—") AS "Area",
  default(file.frontmatter.priority, "—") AS "Priority"
FROM "research"
SORT file.name ASC
```

### Quick Links

- [[docs/design/specs/game-mechanics|Game Mechanics]] — Scoring, jokers, consumables
- [[docs/design/animation-timing|Animation Porting]] — How to port animations
- [[docs/project/WORKFLOWS|Dev Workflow]] — Daily development tasks
- [[docs/ARCHITECTURE|Architecture]] — How existing C code works
- [[docs/design/component-library|Component Library]] — UI components and the visual language

## Plugin Audit

- [[docs/obsidian-plugin-audit|Plugin Audit]] — full review of all viable plugins
