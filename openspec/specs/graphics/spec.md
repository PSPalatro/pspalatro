# Graphics System

## Texture Slots

- Fixed-size array: `g_textures[96]` (`MAX_TEXTURES`)
- Each slot: `bool in_use`, `int width/height`, `uint8_t *data`, `int format`
- Format: `GU_PSM_8888` (32-bit, 4bpp) or `GU_PSM_4444` (16-bit, 2bpp)
- Memory tracked via `g_allocated_graphic_bytes`
- Swizzled pixel data in malloc'd RAM, sent to GPU via `sceGuTexImage()` on first bind

## Texture Loading Pipeline

```
Archive (.love/exe ZIP) → archive_load_file_entry() → stbi_load_from_memory() → struct Image
  → graphics_load_texture_from_image[_16bit]()
      → get_closest_power_of_2() (round up: 200→256, 100→128)
      → malloc() linear buffer, copy sub-rect from source
      → swizzle_fast[_16bit]() — reorder into GE 16×8 blocks
      → store in g_textures[slot].data
```

## Quad Drawing

- Quads drawn as SPRITES (2 vertices: top-left + bottom-right)
- Batching: `g_quad_vertices[]` holds up to `MAX_QUADS` (1000) quads (PSP-234: 2000→1000 to match reclaimed vertex pool; was 500 pre-#1069)
- `graphics_flush_quads()` — calls `sceGumDrawArray(GU_SPRITES, ...)` and resets
- Texture switch auto-flushes; `graphics_draw_rotated_quad()` flushes for transform
- Color: `0xAABBGGRR` (ABGR byte order — PSP hardware native)

---
Last generated: 2026-07-18
