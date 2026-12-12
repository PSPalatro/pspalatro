# CHG-1813-booster-host-test

| Field | Value |
|-------|-------|
| Created | 2026-09-25 |
| Last updated | 2026-09-25 |
| Owner | build agent |

## Context

#1813: the booster-open panel had no host test of the real builder, and
the one booster test opened the wrong arity.

## Change

**1. The real builder is now host-visible** (`src/ui/ui_builders.c`).
`ui_overlay_builder` and `ui_create_overlay_backdrop` moved ABOVE the
`#ifndef HOST_TEST` block that starts at line 126. They are pure node
construction — a ZSTACK plus a backdrop node, no GPU call, no PSP call —
so there was never a reason to hide them. The rest of that block
(1700 lines with real `graphics_*` calls) stays behind the guard.

Consequence: `tests/unit/test_booster_open.c` no longer carries a
hand-rolled copy of the builder, and `BOOST_SRCS` links
`ui/ui_builders.c` so the suite exercises production code. Before this, a
defect in backdrop construction, node creation under pool pressure
(#1252), or overlay layer assignment was invisible to the whole host
suite — the stub could not fail the way the real builder can.

**2. Arity coverage** (`test_booster_open.c`). The suite now opens three
pack configurations through the real builder and asserts, for every slot
in range: visible, alpha > 0, **non-zero w AND h**, on-screen, and
carrying a real texture — plus that slots past the arity exist and are
hidden:

- BUFFOON / NORMAL → 2 slots (the pre-existing case)
- STANDARD / NORMAL → 3 slots — **the arity the booster golden actually
  captures** (RENDER_TEST_SCREEN 9 warps to a STANDARD pack), which had
  no host assertion behind it at all
- STANDARD / MEGA size → 5 slots (MAX_BOOSTER_SLOTS), so a slot array
  one short shows 4 and fails

## Verification

- All three arities pass; `make all` (82 suites) green.
- **Mutant control**: `si->min_w = 0.0f` forced on slot 2 — exactly the
  zero-width slot the issue says a count-only assertion would miss —
  aborts the suite (RC=134) at `standard slot 2: w=0.0`. The new
  assertion bites on the case that matters, and the mutant was reverted
  (clean run RC=0 afterwards).

## Notes

- The 5-slot arity is a SIZE (`BOOSTER_PACK_SIZE_MEGA`), not a pack type;
  there is no `BOOSTER_PACK_TYPE_MEGA`. An earlier draft of this test
  used one and did not compile.
- `ui_sort_layer_walk` remains shimmed in the test — it lives further
  down the same file, inside the guard, beside the GPU-backed helpers.
