---
type: doc
status: done
area: build
tags: [assets, pipeline, textures]
priority: p1
---

# Asset Pipeline

**Superseded** — replaced by `docs/ASSETS.md`, which is the canonical account of how source art
becomes a shipped texture name in this repository.

This page described a generic flow (source PNGs → optional atlas → manifest → EBOOT) driven by a
generator script that was meant to write the manifest into the source tree. That is not how this
repo works and never was: the manifest is generated into the build directory by
`tools/build_textures.py`, which the Makefile runs as a prerequisite of the build, and the texture
pipeline as it actually stands is documented in `docs/ASSETS.md` — read that page, not this one.

## Where the real answers are

| Question | Document |
|---|---|
| How source art becomes a shipped texture | `docs/ASSETS.md` |
| Which source texture maps to which PSP texture | `docs/texture-mapping.md` |
| How to verify a texture change visually | `docs/texture-visual-check.md` |
| Texture memory budget and formats | `docs/ASSETS.md`, `docs/pspsdk/memory.md` |

## See Also

- [[docs/ASSETS|Asset Pipeline (canonical)]]
- [[docs/texture-mapping|Texture Mapping]]
- [[docs/pspsdk/memory|Memory Model]]
- [[HOME|Back to Home]]
