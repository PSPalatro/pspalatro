---
type: doc
status: done
area: project
tags: [documentation, quality, linting]
priority: p1
---

# Documentation Quality

**Current** — the checks that keep the documentation corpus reachable, marked and honest, and the
conventions those checks encode.

## What is enforced, and where

| Rule | Enforced by |
|---|---|
| Every document under `docs/` is reachable from the entry point, or named by a corpus index | `scripts/check-doc-index.py` (check 1) |
| Every file in a dated-record corpus is named by that corpus's own index | `scripts/check-doc-index.py` (check 2) |
| Every live document, and every corpus index, leads a line with a status marker | `scripts/check-doc-index.py` (check 3) |
| Every relative link in a live document resolves | `scripts/check-doc-index.py` (check 4) |
| The root README links the entry point | `scripts/check-doc-index.py` (check 5) |
| Every backticked repo path in a live document resolves — or the line says why it is absent | `scripts/check-doc-index.py` (check 6) |
| The figures on `docs/STATUS.md` match the commit they claim | `scripts/doc-status.py --check` |

Both run from `make check-docs`, and the corpus check also runs in the commit lane and in the
pre-push hook; each script's own header is the reference for what it asserts and why.

```sh
python3 scripts/check-doc-index.py     # gate form: 0 clean, 1 violations, 2 usage/IO error
make check-docs                        # check-doc-index + doc-status --check
```

## Conventions that are not enforced

These are house style rather than gates. A document that ignores them is not a red build, and
nothing should be added to the checker for them without a decision:

- **Frontmatter** — `type`, `status`, `area`, `tags`, and where it helps `priority` / `effort`. The
  vault's Dataview queries read these.
- **TL;DR** — a one-line summary under the title, above the detail.
- **See Also** — `[[wikilinks]]` to the neighbouring documents, and `[[HOME|Back to Home]]` last.

## Status markers

The marker line the checker looks for leads a line in the document's first lines:

- `**Current**` — guidance the repo stands behind today.
- `**Reference**` — look-up material: mappings, inventories, research.
- `**Historical**` — a dated record; true when written, not guidance now.
- `**Proposed**` — written, never ratified. Nothing should be built on it without a decision.
- `**Superseded**` — replaced by a named document, which the marker links.

`docs/changes/`, `docs/audit/` and `docs/pipeline/` are exempt from the per-file marker rule: the
date of a record is its status. Their indexes are checked instead.

## Not here

This page used to carry inline listings for a `lint-docs.sh` and a `check-links.sh`, plus a
quality-metrics file to write into and a GitHub Actions workflow to run them. None of those files
was ever written, and the CI they assumed has been retired; the checks above are the ones that
exist.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/project/CHANGE_RECORDS|Change Records]]
- [[HOME|Back to Home]]
