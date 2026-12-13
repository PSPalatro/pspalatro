---
type: doc
status: done
area: tooling
tags: [audit, obsidian, plugins]
---

# Obsidian Plugin Audit

**Reference** — which Obsidian community plugins are viable for this vault, and why (audited 2026-09-20).

## TL;DR
> Full audit of viable Obsidian community plugins for the PSP-latro vault. Categorized by use case with reasoning and recommendations.

## Audit Date
2026-09-20

## Context

The PSP-latro vault contains 313+ markdown docs (architecture, porting guides, changelogs, audits, roadmaps). We need plugins that serve a **developer-focused project vault** — not a personal knowledge base. Focus areas: code documentation, task tracking, diagramming, formatting consistency, and AI-agent usability.

---

## Installed

| Plugin | Version | Status |
|--------|---------|--------|
| **Dataview** | 0.5.68 | ✅ Installed — live queries, metadata filtering |
| **Templater** | latest | ✅ Installed — smart templates with JS |
| **Calendar** | latest | ✅ Installed — visual daily notes |
| **Kanban** | latest | ✅ Installed — issue/task boards |
| **Excalidraw** | latest | ✅ Installed — architecture diagrams |
| **Tag Wrangler** | latest | ✅ Installed — batch tag rename |

---

## Tier 1: Recommended (Install)

### Templater
| | |
|---|---|
| **What** | Advanced template engine with JS scripting |
| **Why** | Built-in templates are limited. Templater can auto-fill frontmatter, generate date-based filenames, run JS for dynamic content, and create linked notes from selections. Essential for consistent doc structure. |
| **Relevance** | High — we have 4 templates already; Templater makes them smarter (auto-fill `area` based on folder, generate issue numbers, etc.) |
| **Pros** | JS scripting, folder-based templates, cursor placement, date math |
| **Cons** | Steeper learning curve than built-in templates |
| **Verdict** | ✅ **Install** — replaces built-in templates |

### Calendar
| | |
|---|---|
| **What** | Visual calendar view for daily notes |
| **Why** | Click a date → open/create that day's note. Visual overview of activity. |
| **Relevance** | Medium — useful for tracking session logs and daily progress |
| **Pros** | Simple, visual, integrates with core daily notes |
| **Cons** | Only useful if you actually use daily notes |
| **Verdict** | ✅ **Install** — low overhead, high utility |

### Kanban
| | |
|---|---|
| **What** | Trello-like boards from markdown files |
| **Why** | Visual issue tracking inside Obsidian. Cards link to notes. |
| **Relevance** | High — replaces needing a separate project board for quick task visualization |
| **Pros** | Native markdown, drag-drop, links to notes, integrates with Tasks plugin |
| **Cons** | Can get messy without discipline |
| **Verdict** | ✅ **Install** — use for sprint boards, issue triage |

### Excalidraw
| | |
|---|---|
| **What** | Whiteboard/diagram tool inside Obsidian |
| **Why** | Architecture diagrams, flowcharts, wireframes — all stored as markdown links in vault |
| **Relevance** | High — porting docs reference architecture; diagrams make it visual |
| **Pros** | Hand-drawn style, embeds in notes, exports to PNG, huge feature set |
| **Cons** | Large plugin size; can be slow on complex drawings |
| **Verdict** | ✅ **Install** — essential for architecture visualization |

### Tag Wrangler
| | |
|---|---|
| **What** | Rename tags across entire vault |
| **Why** | When tag taxonomy evolves, rename everywhere in one click |
| **Relevance** | Medium — we just set up tags; they will change |
| **Pros** | Batch rename, preview before commit, preserves history |
| **Cons** | None significant |
| **Verdict** | ✅ **Install** — cheap insurance |

---

## Tier 2: Useful (Consider)

### Tasks
| | |
|---|---|
| **What** | Query and track tasks with due dates, recurrence, priorities |
| **Why** | Dataview can query tasks, but Tasks plugin adds due dates, done dates, recurring tasks, and a dedicated task view |
| **Relevance** | Medium — useful if you want Gantt-like views or deadline tracking |
| **Pros** | Powerful query language, integrates with Kanban, supports custom statuses |
| **Cons** | Overkill if you only have a few tasks; Kanban may be enough |
| **Verdict** | ⚠️ **Consider** — install if Kanban feels insufficient |

### Linter
| | |
|---|---|
| **What** | Auto-format markdown (YAML, headings, spacing, lists) |
| **Why** | Enforces consistent style across 313+ docs |
| **Relevance** | Medium — prevents style drift, auto-fixes on save |
| **Pros** | Configurable rules, YAML formatting, heading capitalization, auto-fix |
| **Cons** | Can reformat things you didn't want changed; needs tuning |
| **Verdict** | ⚠️ **Consider** — install if consistency matters more than control |

### Periodic Notes
| | |
|---|---|
| **What** | Weekly/monthly/quarterly notes alongside daily |
| **Why** | Adds weekly review workflow |
| **Relevance** | Low — daily notes are enough for this project |
| **Pros** | Extends Calendar, separate templates per period |
| **Cons** | Unnecessary complexity for a single-person dev project |
| **Verdict** | ⚠️ **Skip for now** — revisit if workflow grows |

### Code Styler
| | |
|---|---|
| **What** | Better code block rendering with syntax highlighting |
| **Why** | C and Lua code blocks look better with language-specific styling |
| **Relevance** | Medium — vault has lots of code snippets |
| **Pros** | Language-aware, customizable themes, line numbers |
| **Cons** | Minor visual improvement; not essential |
| **Verdict** | ⚠️ **Consider** — cosmetic but nice |

### Omnisearch
| | |
|---|---|
| **What** | Fuzzy search across all content (files, headings, images) |
| **Why** | Better than built-in search for large vaults |
| **Relevance** | Medium — 313 docs is borderline; useful if you scale up |
| **Pros** | Fast, fuzzy matching, search images by OCR |
| **Cons** | Built-in search is fine at this scale |
| **Verdict** | ⚠️ **Skip for now** — revisit at 500+ docs |

### QuickAdd
| | |
|---|---|
| **What** | Quick capture notes, append to files, multi-step workflows |
| **Why** | Fast note creation without leaving keyboard |
| **Relevance** | Medium — useful for quick capture during coding sessions |
| **Pros** | Macro system, template filling, append to daily note |
| **Cons** | Overlaps with Templater; learning curve |
| **Verdict** | ⚠️ **Skip** — Templater covers most use cases |

---

## Tier 3: Skip (Not Relevant)

### Smart Connections
| | |
|---|---|
| **What** | AI-powered semantic search across vault |
| **Why** | We have OpenLore for structural memory; this adds AI semantic search |
| **Relevance** | Low — OpenLore + Dataview covers this; AI agents don't need this |
| **Verdict** | ❌ **Skip** — redundant with OpenLore |

### Copilot (Obsidian)
| | |
|---|---|
| **What** | ChatGPT-like AI inside Obsidian |
| **Why** | We have OpenCode for AI assistance; this would be a parallel tool |
| **Relevance** | Low — duplicative with our agent workflow |
| **Verdict** | ❌ **Skip** — OpenCode is the AI layer |

### Git (Obsidian)
| | |
|---|---|
| **What** | Git sync, commit, branch from inside Obsidian |
| **Why** | The vault IS a git repo; we use CLI for git operations |
| **Relevance** | Low — conflicts with our git-safety skill and workflow |
| **Verdict** | ❌ **Skip** — git workflow is CLI-managed |

### Reminders
| | |
|---|---|
| **What** | Notification-based task reminders |
| **Why** | We don't need desktop notifications for tasks |
| **Relevance** | Low — Kanban + Tasks is enough |
| **Verdict** | ❌ **Skip** — overkill |

### Advanced Tables
| | |
|---|---|
| **What** | Spreadsheet-like table editing |
| **Why** | Tables in this vault are simple; no need for spreadsheet UI |
| **Relevance** | Low |
| **Verdict** | ❌ **Skip** — not needed |

### Obsidian Projects
| | |
|---|---|
| **What** | Database/board views from note properties |
| **Why** | Kanban is simpler and sufficient |
| **Relevance** | Low — Kanban covers this |
| **Verdict** | ❌ **Skip** — Kanban is enough |

### Various AI Plugins (Copilot, Text Generator, etc.)
| | |
|---|---|
| **What** | AI chat, text generation inside Obsidian |
| **Why** | We have OpenCode as our AI layer |
| **Relevance** | Low — duplicative |
| **Verdict** | ❌ **Skip** — OpenCode is the AI layer |

---

## Summary

### Install (Tier 1)
| Plugin | Why |
|--------|-----|
| **Templater** | Smart templates with JS |
| **Calendar** | Visual daily notes navigation |
| **Kanban** | Visual issue/task boards |
| **Excalidraw** | Architecture diagrams |
| **Tag Wrangler** | Rename tags across vault |

### Consider (Tier 2)
| Plugin | Why |
|--------|-----|
| **Tasks** | Advanced task querying (if Kanban insufficient) |
| **Linter** | Auto-format markdown consistency |
| **Code Styler** | Better code block rendering |

### Skip (Tier 3)
| Plugin | Why |
|--------|-----|
| Smart Connections | Redundant with OpenLore |
| Copilot | Redundant with OpenCode |
| Git | CLI-managed workflow |
| Reminders | Overkill |
| Advanced Tables | Not needed |
| Obsidian Projects | Kanban is enough |

---

## References

- [[HOME|Back to Home]]
- [[TAGS|Tag Registry]]
