---
type: doc
status: draft
area: architecture
tags: [architecture, index]
related: [docs/ARCHITECTURE, docs/project/REFERENCES, docs/porting/lua-to-c-psp]
---

# Architecture Overview

**Proposed** — a written-up tour of the layers, never ratified; `docs/ARCHITECTURE.md` is the page the
repo stands behind.

## TL;DR
> Visual map of the PSP-latro system architecture.

## System Diagram

![[system-architecture.excalidraw]]

## Components

```dataview
TABLE WITHOUT ID
  file.link AS "Doc",
  default(file.frontmatter.area, "—") AS "Area"
FROM "docs/architecture"
WHERE file.name != "README"
SORT file.name ASC
```

## Data Flow

![[data-flow.excalidraw]]

## Porting Map

![[porting-map.excalidraw]]

## See Also

- [[docs/ARCHITECTURE|Architecture Details]]
- [[docs/project/REFERENCES|References]]
- [[docs/porting/lua-to-c-psp|Lua to C Guide]]
