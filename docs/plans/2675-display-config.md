---
type: doc
status: done
area: architecture
tags: [graphics, testing]
---

# Plan: #2675 — display configuration as a pure function

**Current** — implemented for #2675; once landed it is the record of the decision.
**Issue:** [#2675](https://github.com/scotthawes/PSP-latro/issues/2675)

## Problem

`graphics_init()` computed the GE frame-buffer offsets, stride, viewport,
projection offset and scissor inline among PSP-only `sceGu*` calls. No host
suite can link `graphics.c`, so the display setup was device-observed only and
could drift silently.

## Fix

- Add `src/display_config.h`: a pure header with `struct DisplayConfig`,
  `display_config_make()` and `display_config_default()`. It computes buffer
  offsets (`0`, `frame_bytes`, `2 * frame_bytes`), stride, viewport centre,
  GE offsets, scissor and ortho rectangle from its arguments.
- `src/graphics.c` consumes `display_config_default()` in `graphics_init()`
  and applies the fields to the GU calls instead of inline arithmetic.
- Add `tests/unit/test_display_config.c` (`DCFG` suite): pins the default
  geometry, EDRAM frame layout, derived values from non-default arguments and
  non-aliasing buffers.
- Extend `scripts/check-boot-order.py` to assert `graphics_init()` reads the
  pure config before `sceGuDrawBuffer`/`sceGuDisplay` and applies every field.
- Regenerate `tests/unit/targets.mk` with `make -C tests/unit targets`.

## Verification

- `make -C tests/unit test_display_config && ./tests/unit/test_display_config`
- `python3 scripts/check-boot-order.py`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
