---
type: decision
status: accepted
area: process
tags: [adr, verification, agents]
date: "2026-10-22"
---

**Current** — accepted architecture decision record. (Status note, #2585/#3031:
the 25-screen pixel golden baseline was refreshed on 2026-12-24 and is live;
`LANDING_GATE_ARGS=--no-pixels` remains an explicit skip when no runtime is
available.)

# ADR-0005: Verification is three tiers, and the full suite belongs to the release

## TL;DR
> A change is verified by the tier that matches the moment, not by the largest gate
> available: `make edit-gate` (seconds, no emulator) after an edit, `make landing-gate`
> (minutes, diff-scoped pixels plus a cold boot) on handoff, `make release-gate` (today's
> `pre-merge-check`, ~25 min) once per distributed PBP.

## Context

Every cost in the previous single-gate model was measured and written down, and
the numbers were never placed on a schedule: cppcheck alone 15–20 min
(`WORKFLOWS.md:142-147`), the host suite 4–7 min parallel (`CHG-2418:93-94`),
one PPSSPP boot ~56 s, all 25 golden screens 14–37 min. An agent editing one
`.c` file could pay any of these after every edit, and the corpus told it three
different things about which to pay (`CONTRIBUTING.md:75`, `WORKFLOWS.md:553`,
`.githooks/pre-commit`). It resolved the contradiction the safe way, which is
how a one-line change came to cost hours.

The repo had already tried a middle tier — `make pre-merge-fast`, ~7 min — and it
failed for a structural reason: it was the release gate with two compile surfaces
removed, so it still paid for the suite, the pixels and the analysis at once. A
tier is not "less of the big gate"; it is a different *question*.

## Decision

Verification is three tiers, each answering one question and owning the surfaces
that question needs:

| Tier | Question | Runs | Owns |
|---|---|---|---|
| `edit-gate` | does this diff compile, and do the suites it links still pass? | per edit | incremental build + path-selected host suites |
| `landing-gate` | did this diff move a rendered screen, or stop the game booting? | per handoff | `golden-fast` diff-scoped pixels + `[QA_STAGE]` boot markers |
| `release-gate` | is this artifact shippable? | per distributed PBP | clean unity build, cppcheck, `test-visual`, `make test`, scoped golden, memory budget |

Three properties make the tiers trustworthy rather than merely fast:

1. **Derived selection.** The suite set comes from inverting each suite's
   `*_SRCS` in `tests/unit/Makefile`, so it cannot name a suite that no longer
   links the file. Screen scope stays in `golden.json` (#2565); this ADR adds no
   second definition of it.
2. **A gap is a verdict.** An unmapped source exits 3 naming itself; a selection
   that cannot finish in budget exits 124 stating how much of the total ran. No
   tier truncates its work and reports the truncated run as a pass.
3. **Retired names fail.** `pre-merge-check` and `pre-merge-fast` print their
   replacement and exit 1. An alias preserves the habit that costs the hours.

## Consequences

- An edit loop finishes in seconds warm (measured: 3 s for a one-line `src/`
  change; 40 s on a cold `build/dev`), so an agent can afford to verify after
  every edit instead of at the end.
- Between edits and a release, the **full** host suite does not run on the whole
  tree. The interval is covered by landing-gate pixels and a cold boot, not by
  116 suites. Regressions that only a full run would catch surface at the release
  gate — later than before, and this is the price of the trade, not an oversight.
- `edit-gate` running no emulator means a change that breaks only rendering
  reaches handoff before anything notices. That is deliberate: a 56-second boot
  cannot live inside a 60-second budget.
- The 178 s `check-*` phase is a landing property, not an edit property, and runs
  at release. A branch can therefore accumulate a CHG/doc-index problem for a
  while and be told only at the release gate.
- A new `src/` file with no suite now produces exit 3 on the agent's next edit,
  which is louder than the previous silence. Expect the first weeks to add suites
  or path-map rows.

## Alternatives Considered

- **Keep one gate, make it faster** (ccache, parallelism, `--fast` flags):
  rejected as the primary fix — the measured 7-minute `pre-merge-fast` is what
  that path produces, and it is still ~7× over the budget an edit loop needs.
  ccache is used *within* the edit gate, not instead of the tiers.
- **Full suite nightly instead of release-only**: rejected — it moves the cost
  off the edit path but reports a regression the next morning, which for a
  solo-maintained port is indistinguishable from reporting it next week, and it
  adds a background job whose failures someone must triage.
- **Edit gate boots the emulator with a raised budget (~2 min)**: rejected — a
  boot is 56 s before any assertion, so the budget would be dominated by the
  thing least likely to have changed.
- **Curate the path map by hand**: rejected — 116 abbreviation-named suites go
  stale silently, and a stale map fails green.
