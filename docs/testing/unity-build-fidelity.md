---
type: doc
status: done
area: project
tags: [testing, unity-build, fidelity]
---

# Unity-Build Fidelity in Host Unit Tests

**Current** — Unity-build fidelity expectations for host unit tests (GH #2325).

## Why this exists

The PSP binary is one unity translation unit: `src/main.c` `#include`s every other
`.c` in the tree, in a fixed order. Host unit tests cannot compile that TU, so
each `tests/unit` suite links a *hand-picked* subset of `src/*.c`. Two drift
modes follow (#2296, #2298, #2299, #2302):

1. **Orphan tested source** — a suite links a `src/game_util.c` the unity build never
   compiles. The suite green-tests code the binary never ships.
2. **Mirror / copy** — a suite re-implements a production function locally
   instead of linking the real source, then drifts silently (#2296: a `bg_tune`
   mirror shipped `spin_speed = 0.3f` where production ships `0.0f`).

## Rules for contributors

- A suite must exercise the **real** production source: link `../../src/game_util.c`
  in `*_SRCS`, or `#include` it, never paste its body (no "Mirror of ...").
- Every `src/*.c` a suite reaches must be reachable from `src/main.c`'s unity
  include graph. Orphans fail `scripts/check-unity-build-fidelity.py`.
- A changed production function is not tested unless a suite *calls* it through
  the linked source; linking alone is not coverage (#2109, #2299).
- Extract tables/lookup helpers into their own `src/` module when they are too
  heavy to link in place, so suites can link the module instead of mirroring
  (CHG-2296).

## Automated check

    python3 scripts/check-unity-build-fidelity.py        # soft gate: orphans fail
    python3 scripts/check-unity-build-fidelity.py --strict  # overlaps also fail

Run before a PR lands. Wire into a suite via `make check-unity-build-fidelity`
when available.
