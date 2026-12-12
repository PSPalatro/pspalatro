---
tags: [index]
---

# Design Docs

**Reference** — the index of this directory: design specs, motion and UI documents.

## Overview

Visual design, UI/UX, and asset documentation.

## Documents

```dataview
TABLE WITHOUT ID
  file.link AS "Document",
  default(file.frontmatter.status, "—") AS "Status"
FROM "docs/design"
SORT file.name ASC
```

## Traceability

| Document | Purpose |
|----------|---------|
| [GUIDB-LINKS.md](GUIDB-LINKS.md) | Links GUIDB reference screenshots to specs |
| [PALETTE-TRACEABILITY.md](PALETTE-TRACEABILITY.md) | Maps GUIDB colours → spec hexes → runtime constants |
| [AUDIT-SPEC-SYNC.md](AUDIT-SPEC-SYNC.md) | Workflow for syncing audit findings to specs |

## Colour flow

```
GUIDB palette.json (reference screenshots)
    ↓
PALETTE-TRACEABILITY.md (curated mapping)
    ↓
component-library.md (spec hexes)
    ↓
generate_ui_assets.py (generator palette)
    ↓
assets/generated/ui/*.png (baked textures)
    ↓
src/colors.h (runtime constants)
```

## Related

- [[docs/UI_DESIGN|UI Design]]
- [[docs/UI_RESEARCH|UI Research]]
- [[docs/ASSETS|Assets]]
- [[HOME|Back to Home]]
