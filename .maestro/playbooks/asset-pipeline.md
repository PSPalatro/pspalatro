# Asset Pipeline

## Role: Tools Programmer / Asset Engineer

PSP texture pipeline. Assets come from the Balatro `.love` archive and from source art
checked into `assets/`; every texture that ships goes through one manifest. Canonical
reference: [`docs/ASSETS.md`](../../docs/ASSETS.md) (pipeline + directory map).

## Texture constraints

- Power-of-2 dimensions, 512px max (the GE rejects NPOT uploads; the converter pads)
- ABGR4444 (16-bit) for carrays; ABGR8888 for fonts and runtime-decoded PNGs
- Swizzled 8×8 GE T-format by `tools/build_textures.py` — the only swizzle in the repo
- Budget: the PSP has **2 MB VRAM**. Carrays are compiled into the EBOOT (`.rodata`,
  zero runtime copy) and cost EBOOT size, not VRAM. There is no "8 MB texture budget";
  the ~8.5 MB figure in older notes is the amount *saved* by not baking the archive
  duplicates — an argument for keeping the archive path, not a cap.

## Asset sources

- `Balatro V0.11/game_unpacked/` — extracted Lua and assets (read-only)
- `assets/originals/` — our panels, `user-provided/`, and the derived `atlases/` and `textures/` that `make assets-from-game` writes locally (not committed)
- `assets/generated/` — `svg/` sources, `svg-out/` (svg2psp output), `ui/`, `recipes/`, `specs/`
- `assets/runtime/fonts/` — BMFont files copied to the deploy target
- `build/generated/` — carrays emitted by the build (gitignored, not committed)
- `tools/` — conversion scripts; `tools/build_textures.py` is the one converter

## Tasks

- [ ] Identify which Lua assets need PSP conversion
- [ ] Run extraction: `bash scripts/unpack_all_love.sh`
- [ ] Add the texture to `assets/manifest.json` — one entry: `name`, `src`, `role`,
      `format`, `max_dim`, `atlas`, `load_key`
- [ ] Run `make verify-assets` (PSP limits + drift/orphans; both must pass)
- [ ] Reference it in code via `graphics_load_texture_by_key("<load_key>")`
- [ ] Build and verify in PPSSPP: `make deploy-ppsspp`

`tools/convert_assets.py` is the legacy converter and produces **different pixels**
from the build path — do not hand-bake with it. `make check-assets.sh`-style limit
checks live in `scripts/check-assets.sh`.
