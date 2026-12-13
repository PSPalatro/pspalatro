---
type: change
status: archived
area: ui
tags: [chg, ui,asset,pipeline,audit]
created: |
---
> **Citations are as-of this record's date.** Some `file:line` references below name code that has
> since moved or been removed — that is what the record is about. They are not stale references
> and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-014-ui-asset-pipeline-audit

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

The asset generation pipeline (`tools/`, `assets/manifest.json`), the runtime asset-loading
layer (`src/graphics*.c`, `src/archive.c`) and the UI construction layer (`src/ui/`) grew
independently and now contradict their own documentation. Repeated regressions in this area
(black sidebar, blind-select flicker, missing icons) were being fixed per-instance, and the
regression gate intended to catch them cannot fail.

Asked for by the maintainer: review how assets are loaded and generated and how the UI is
built, identify gaps / poor architecture / poor design, and produce a document.

## Approach

Three parallel read-only deep-dives (asset generation, runtime loading, UI construction),
each returning findings with `path:line` evidence, followed by independent re-verification of
every HIGH finding by the orchestrator against the source. No build was run and no
implementation code was modified.

Result is a single audit document at `docs/audit/UI-ASSET-PIPELINE-2026-09-10.md` (36 findings
across generation / loading / UI, cross-cutting causes, an inventory of what is well built,
a phased direction, and open questions). This CHG covers the document only — the remediation
phases in §7 are explicitly unscheduled.

## Tasks

- [x] Delegate the three area deep-dives (read-only)
- [x] Re-verify every HIGH finding directly against source
- [x] Reconcile contradictions between area reports and prior working notes
- [x] Write `docs/audit/UI-ASSET-PIPELINE-2026-09-10.md`
- [ ] Triage findings into issues (pending maintainer decision)

## Verification

- [ ] Build passes (`make clean && make`) — not applicable, docs-only
- [ ] Tests pass (`make test`) — not applicable, docs-only
- [ ] Visual verification — not applicable, docs-only
- [x] Every HIGH finding re-checked at `file:line`; numbers independently re-derived
      (dead-carray count, pool capacity, swizzle equality, build-chain dependency)

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated: (deferred to remediation; this change only records the findings)
  - [ ] `.opencode/agents/context/<role>.md`
  - [ ] `.opencode/project/CONTEXT.md`
  - [ ] `.opencode/project/REFERENCES.md`
  - [ ] `docs/ARCHITECTURE.md` (§15 contradicts the code — see finding G12/L12)
  - [ ] Ran `bash scripts/check-context.sh`

## Notes

- Two corrections to the existing record came out of this audit:
  - `make bake` **does** exist (`Makefile:546`) — it bakes animation frames, not textures.
    The `.maestro` playbook's error is using it for the texture workflow.
  - `docs/ARCHITECTURE.md:563` ("Asset Loading — Single Source of Truth") omits the
    ~50 compiled-in carrays, which are the newest and largest delivery mechanism.
- The dead-carray count was reported as 14 by the area analysis and re-derived here as
  12 strict (no string literal anywhere in `src/`) / 14 by effect (`tile` is only a debug
  category label; `chips` only appears in a commented-out registration at `src/asset.c:157`).
- `VERSION` does not exist on `main`; it is present only on the `project-isolation` line.
- Follow-up issues are deliberately not filed from this session — see §7 phases for the
  proposed order so that Phase 0/1 (no runtime change) can land before any structural work.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
