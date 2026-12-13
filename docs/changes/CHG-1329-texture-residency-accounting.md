---
type: change
status: archived
area: project
tags: [chg, texture,residency,accounting]
created: |
---

# CHG-1329-texture-residency-accounting

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

Issue #1329 ("texture residency is fiction"). `g_allocated_graphic_bytes` was reported to
the debug state dump as `texture_vram:` and treated as a memory budget. It was neither a
residency figure nor a budget. The claims in the issue were checked against source before
anything was changed, and one of them required a correction in the other direction — the
decrement path *did* exist (`graphics_destroy_texture()`):

- **Mislabelled.** `src/debug_state_dump.c:107` printed `texture_vram: %d bytes`. Nothing
  in this counter is VRAM. `sceGuTexImage()` is handed a main-RAM pointer and the GE reads
  the pixels over the bus; the texture set is never uploaded to VRAM.
- **Three quantities in one int.** Live heap pixels (`+= desired_width*desired_height*2|4`),
  ELF `.rodata` carray pixels (`+= pw*ph*2`, which `graphics_destroy_texture()` skips
  because `owns_data` is false — so the counter could never fall), and transient stb decode
  buffers charged and half-uncharged in the same function (`+= image.w*image.h*image.channels
  + file_size`, then `-= file_size`).
- **Unreachable release.** `graphics_destroy_texture()` is called only from `src/asset.c`,
  whose load/release path no live call site reaches. All seven procedural creators
  `malloc`/`memalign` their own pixels but never set `struct Texture.owns_data`, so the
  `free()` branch was dead for every texture the game creates at runtime. In practice
  nothing is ever freed in play, which is why the figure only rose.
- **No occupancy readout at all.** `g_texture_count` is a load-minus-destroy tally: it
  cannot answer "how many slots are in use", and a fragmented table can hold `count <
  MAX_TEXTURES` with no free slot — the shape of the #1251 defect.

## Approach

Decide, write the decision down, and make the readouts true. Moving textures into VRAM is
not a choice that is really on the table, and the reason is arithmetic rather than taste:

| | Bytes |
|---|---|
| PSP VRAM total | 2,097,152 |
| Three 512x272x4 framebuffers (`src/main.c:167`, 0x198600) | 1,671,168 |
| **Free VRAM** | **425,984** |

The remaining 416 KB cannot hold the texture set, so main-RAM sampling is the design, and
it was never recorded. Measured on the built ELF, the carray set is 29 symbols totalling
**8,904,708 B (8.5 MB)** — a fifth of the console's 32 MB of main RAM, and 20x the free
VRAM.

Implementation:

- **New host-linkable TU** `src/texture_stats.c` / `.h` — the same move as `src/swizzle.c`
  (#1331) and `src/quant.c` (#1326), so the unit test links the shipped arithmetic instead
  of a transcription of it. One conflated counter becomes two honest ones:
  `g_texture_heap_bytes` (pixels we own and can free) and `g_texture_static_bytes`
  (`.rodata` carray pixels; never freed, priced apart so the heap figure can actually fall).
- **One teardown path.** `texture_slot_release()` frees owned pixels, uncharges the right
  counter, decrements the tally, and clears the slot so a stale `data` pointer can never
  reach the GE again. `graphics_destroy_texture()` and `graphics_init()`'s reset loop both
  route through it; the reset loop previously cleared `in_use` and orphaned every buffer and
  every byte it had charged.
- **Ownership recorded.** All seven procedural creators now set `owns_data = true` and
  charge through `texture_stats_slot_add()`; carray loads charge the static counter.
- **Truthful telemetry.** `src/debug_state_dump.c` now prints `texture_heap:`,
  `texture_rodata:`, and `texture_slots: <census>/96`, where the census
  (`texture_stats_live_slots()`) counts `in_use` rather than trusting the tally.
- **Bytes-per-pixel rule.** `GU_PSM_5551` is deliberately not matched: `src/types.h`
  numbers formats project-locally (4444=0, 8888=1) while the real GU header numbers them
  differently, so a `5551` test would mean a different format on host and PSP.
- **Docs.** Corrected the same mislabelling where it had been copied:
  `docs/card_rendering.md` (§14.3 struct was also stale: 256 slots, no `owns_data`),
  `docs/texture-mapping.md`, `docs/ARCHITECTURE.md`, `docs/UI_RESEARCH.md`. The `~8MB
  shared` class in `.maestro/playbooks/` was already corrected by CHG-017; the audits that
  recorded the findings are left as historical records.

## Tasks

- [x] Verify every claim in the issue against source (one needed correcting: the decrement
      path exists, it is just unreachable)
- [x] Extract the accounting into `src/texture_stats.{c,h}` and split heap from `.rodata`
- [x] Route `graphics_destroy_texture()` and `graphics_init()`'s reset through one release
- [x] Set `owns_data` at all seven procedural creation sites
- [x] Replace the mislabelled telemetry with heap / `.rodata` / truthful slot census
- [x] Extend `tests/unit/test_graphics_procedural.c` to pin the invariants
- [x] Correct the copied mislabelling in the docs

## Verification

- [x] Build passes — `make` (unity, PSPSDK, x86 host) → `PSP_BUILD_RC=0`;
      `EBOOT.PBP` 10,908,639 B; no errors or new warnings.
- [x] Tests pass — `make test` → `SUITE_RC=0`, `All suites passed`, 76 PASS / 0 FAIL.
- [x] New invariants pinned in `tests/unit/test_graphics_procedural.c` (17 PASS, 5 of them
      new): heap budget returns to zero after release (8192 B round trip); release clears
      the slot; `.rodata` pixels priced apart from the heap budget; slot census counts what
      is in use; 4444 = 2 B/px vs 8888 = 4 B/px.
- [x] The new test asserts counters are zero after tearing every slot down, so a release
      that leaks or mis-charges cannot pass.
- [x] Telemetry labels verified where the dump actually compiles: `src/debug_state_dump.c`
      wraps the whole body in `#ifdef DEBUG` (lines 28-289) and `src/debug_state_dump.h`
      maps `game_dump_state()` to `((void)0)` without it, so the release ELF legitimately
      contains none of it. Compiling that TU with `-DDEBUG` and running `strings` on the
      object shows `texture_heap: %d bytes`, `texture_rodata: %d bytes (never freed)` and
      `texture_slots: %d/%d`, and no `texture_vram:`.
- [x] No UI change: the dump strings are the only user-visible surface, verified by the
      object-level check above rather than a screenshot.
- [x] `bash scripts/check-chg-record.sh` → passes.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [x] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- `src/asset.c` is dead code — `graphics_destroy_texture()`'s only caller is on a path no
  live call site reaches, and `docs/ARCHITECTURE.md` still documents its API as current.
  That is a separate removal (not this issue); the wording that implied it was live was
  corrected here, but the file was left alone.
- Found while verifying, not fixed here: the state dump is unreachable in the release
  build by design (`#ifdef DEBUG`), so anyone reading `texture_vram` was reading it out of
  a `DEBUG` build or out of the source. The label fix lands where the dump compiles; wiring
  the dump to a shipping entry point is a separate decision with its own UX trade-off and
  is not part of #1329.
- Deliberate non-goal: consolidating the seven procedural creators behind a single
  allocation helper. It would have touched more of `graphics_procedural.c` than the
  accounting defect warrants; the ownership flag plus the shared charge call is what the
  correctness argument needs.
- Follow-up available but not required: an on-device figure. PPSSPP was not running with
  the remote debugger, so the live dump was not read on this branch. The dump path is
  verified by the `strings` check and the arithmetic by unit tests, so the figure can be
  captured on the next emulator run without changing code.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
