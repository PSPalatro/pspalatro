---
type: doc
status: done
area: architecture
tags: [graphics, testing]
---

# CHG-2675-display-config

Issue: https://github.com/scotthawes/PSP-latro/issues/2675

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Issue #2675 item 3: display configuration was inline in `src/graphics.c`, a
PSP-only shell no host suite links. Buffer width, stride, viewport and offsets
could not be asserted without a device, and a revert to hardcoded values would
have stayed invisible.

## Approach

- Add a pure header `src/display_config.h` with `DisplayConfig`,
  `display_config_make()` and `display_config_default()`. It computes the
  three packed frame-buffer offsets, pixel stride, GE offset/viewport centre,
  scissor and ortho rectangle from the screen and buffer dimensions.
- `graphics_init()` now applies those fields to the GU calls; no host-linkable
  PSP code is needed to judge the values.
- Add `tests/unit/test_display_config.c` + `DCFG_SRCS`/`DCFG_TARGET` in
  `tests/unit/Makefile`; regenerate `tests/unit/targets.mk` (`124 suites`).
- Extend `scripts/check-boot-order.py` to assert `graphics_init()` uses
  `display_config_default()` before drawing and applies every field.
- Update the path-map overlay comment for the display seam and refresh
  `tests/gates/path-map.toml` via `make path-map` (picks up existing suite
  additions so `check-path-map` is clean).

## Verification

- [x] `make -C tests/unit test_display_config && ./tests/unit/test_display_config`
- [x] `python3 scripts/check-boot-order.py`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] Yes — updated:
  - [x] `tests/gates/path-map.overlay.toml`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
