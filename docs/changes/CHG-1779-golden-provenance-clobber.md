# CHG-1779-golden-provenance-clobber

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1779: `f2acba1d` rewrote the `blinds`/`shop`/`ingame` records in
`golden.json` while re-recording only the ingame `.raw`, so two screens
failed the provenance pre-check.

## Verdict

SUPERSEDED — no change from this lane. Two later landings re-recorded
every affected screen with raw+json together:

- `1eee51a7` (#1761, blinds bottom rail) → new blinds record
- `c03baf6b` (#1717, shop zone colours) → new shop + ingame records

Current `github/main` is fully self-consistent (scripted sha256 check
over all 10 screens: zero mismatches). #1779 closes against those SHAs.

## Notes

- This lane's original 4-line restore (against the older raws) was
  correct at the time and even passed a live blinds gate (0 pixels over),
  but rebasing onto the re-records showed it reverting legitimate work —
  dropped in favour of the lanes' own records.
- Filed #1780 separately: the smoke harness `cp -rf`s the `--runtime`
  dir over the hermetic home after deleting stale dumps, so a runtime
  containing old `frame_base.raw`/`sweep_*.raw` artifacts makes the gate
  compare a stale frame (~2h misdiagnosis on #1754). Triage owns it.
