---
type: change
status: active
area: gfx
tags: [chg, splash, texture, archive]
created: |
---

# CHG-1751-localthunk-prescaled-logo

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

The boot splash drew the LocalThunk publisher logo as a solid orange rect
(missing fallback) while Playstack rendered. Instrumented RENDER_TEST run
(temp `scale_load` events, since reverted): every scaled-from-archive load
succeeds except `localthunk-logo.png`, whose archive decode returns NULL —
siblings (640x128 gamepad, 128x128 playstack, 637x358 background) all decode.
The file itself is valid (chunk CRCs + zlib verified on host); the 1390x560
source is the outlier, so the scaled path can never serve this logo.

## Approach

Ship a pre-scaled 512x206 copy (`assets/originals/textures/`,
`runtime_png` role like ShopSignAnimation): manifest entry, `deploy-assets.sh`
line, and load by key (`graphics_load_texture_by_key("localthunk-logo-512")`
→ deployed file). Dims are the committed file's (512x206), set on success.
No 3MB transient decode at boot anymore. The archive source stays the
reference; nothing is deleted.

## Tasks

- [x] Pre-scaled PNG (PIL LANCZOS from the archive source)
- [x] Manifest + deploy wiring; reachability guard green (37/37)
- [x] Load path switch in `draw_core.c`, MISSING fallback kept
- [x] Rebuild + headless splash capture: logo visible
- [x] Change record, `check-chg-record.sh`

## Verification

- [x] `python3 tools/check_asset_reachability.py` → OK 37/37
- [x] Fresh splash capture crop: LocalThunk pixel logo beside Playstack, no orange rect
- [x] `bash scripts/check-chg-record.sh` — record ok
- [x] Temp diag removed (`git status` shows only the lane's files)

## Context sync

- [x] No — asset + load-path fix, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
