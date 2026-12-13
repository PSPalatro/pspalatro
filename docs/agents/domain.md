---
type: reference
status: done
area: tooling
---

# Domain Docs

**Reference** — how the engineering skills consume this repo's domain documentation.

Layout: **single-context** — one glossary and one ADR directory at the repo root.

## Before exploring, read these

- **`GLOSSARY.md`** at the repo root — the project's own vocabulary for the game, the port and the
  build.
- **`docs/adr/`** — read the ADRs that touch the area you are about to work in.

There is no `GLOSSARY-MAP.md`: this repo is one context, so there is nothing to map.

If a file is missing, proceed silently. Don't flag its absence or propose creating it: the
`domain-modeling` skill creates glossary entries and ADRs lazily, when a term or a decision is
actually resolved.

## Use the glossary's vocabulary

When output names a domain concept — an issue title, a refactor proposal, a hypothesis, a test
name — use the term as `GLOSSARY.md` defines it. Don't drift to synonyms the glossary avoids.

A concept the glossary does not hold is a signal: either it is language the project does not use
(reconsider it) or it is a real gap (note it for `domain-modeling`).

## Flag ADR conflicts

If your output contradicts an existing ADR, say so rather than silently overriding it:

> _Contradicts ADR-0007 (event-sourced orders), but worth reopening because…_
