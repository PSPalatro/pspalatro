---
type: change
status: archived
area: project
tags: [chg, visual,capture,protocol]
created: |
---

# CHG-013: Visual capture & review protocol (macOS)

| Field | Value |
|-------|-------|
| Owner | build agent |
| Created | 2026-09-10 |

## Context

`docs/qa/README.md` requires a Vision review of a captured frame for any visual change, but
no capture path was documented — and the obvious tool (`ppsspp_screenshot`) is broken on
macOS. Investigating a game-review pass surfaced this gap: without a verified capture route
and corroboration rules, a visual review files hallucinated defects rather than real ones.

Not issue-scoped; this continues the sequential CHG series (CHG-012 was the CI-gate fix).
Related: #1296, #1063, #1315.

## Changes

- **Added `docs/qa/visual-capture-protocol.md`** — the verified macOS capture protocol:
  - Failure modes measured against PPSSPP v1.20.4: MCP `ppsspp_screenshot` returns
    `PPSSPP error: Could not download output`; `CGWindowListCopyWindowInfo` sees no PPSSPP
    window without Screen Recording permission; `System Events` reports SDL's window as
    `Invalid index (-1719)`; `ppsspp.ini` `WindowX`/`WindowY` are a stale default.
  - Working routes: `screencapture -x` (full screen, PPSSPP frontmost) and
    `screencapture -x -R...` — with the measured semantics that `-R` takes **points** and
    writes **2x pixels** on Retina.
  - Review discipline: crop before asking, corroborate every finding on a second tighter
    crop, and record the build under test so findings are attributable.
- **Linked it from `docs/qa/README.md`** beside the evidence policy.
- **Added this record to `docs/changes/INDEX.md`.**

Documentation only — no source, build, asset, or workflow changes.

## Verification

- [x] Capture facts reproduced on this host against PPSSPP v1.20.4 (`ppsspp_ping` ok,
      `ppsspp_screenshot` fails, `screencapture -R240,177,480,272` → 960x544)
- [x] Docs-only: no source or build inputs touched, so `make test` is unaffected
- [ ] `make pre-merge-check` not run — no build inputs changed

## Checklist

- [x] Docs-only change; no C or Lua touched, no linters applicable
- [x] No asset changes
- [x] No changelog/version impact (no behaviour change)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
