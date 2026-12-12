/*
 * texture_stats.h — live texture accounting (GH #1329).
 *
 * One counter used to conflate three different things and was labelled with a
 * fourth: "texture_vram". Nothing here is VRAM, and the numbers were not even a
 * live figure. Split out:
 *
 *   g_texture_heap_bytes   — pixels the game malloc'd/memalign'd. Freed on
 *                            release, so this is a real budget signal.
 *   g_texture_static_bytes — carray pixels pointing into ELF .rodata. Never
 *                            freed; they cost EBOOT size, not heap.
 *
 * Both are MAIN RAM. sceGuTexImage() hands the GE a pointer and the GE samples
 * it from there (src/graphics.c), and PSP VRAM is 2 MB total, of which the
 * three 512x272x4 framebuffers already take 1.6 MB (src/main.c). "texture_vram"
 * in older dumps and docs was a mislabel, not a residency claim.
 *
 * Lives in its own TU — like src/swizzle.c (GH #1331) and src/quant.c
 * (GH #1326) — so tests/unit can link the shipped accounting instead of a
 * transcription of it. No GE, stb, or HAL dependency.
 */
#ifndef TEXTURE_STATS_H
#define TEXTURE_STATS_H

#include <stdbool.h>

struct Texture;

/* Live heap bytes held by texture slots (allocated and freed by us). */
extern int g_texture_heap_bytes;

/* Live bytes of texture pixels that live in ELF .rodata (carray slots). */
extern int g_texture_static_bytes;

/* Bytes a slot of this size/format holds: 2 B/px for 4444, 4 B/px otherwise.
 * Mirrors the allocation the loaders actually make. Callers charge the slot's own
 * `format` field, the same one the release path reads, so the two cannot disagree
 * about bytes per pixel (a 8888 slot charged as 4444 would drift the budget by 2x). */
int texture_stats_slot_bytes(int width, int height, int format);

/* Charge/uncharge a slot that has just become live (add) or is being torn down
 * (remove). `heap_owned` is the caller's own ownership flag
 * (struct Texture.owns_data): only heap-owned pixels are charged to
 * g_texture_heap_bytes. Deltas are exact — a negative counter is a real
 * accounting bug and must stay visible rather than be clamped away. */
void texture_stats_slot_add(int width, int height, int format, bool heap_owned);
void texture_stats_slot_remove(int width, int height, int format, bool heap_owned);

/* Slots in use right now — the honest headcount. g_texture_count is a
 * load-minus-destroy tally and disagrees with the slot table once it is
 * fragmented (GH #1251). */
int texture_stats_live_slots(void);

/* Release a slot: free heap-owned pixels, uncharge them (either counter, per
 * owns_data), decrement g_texture_count, and clear every field so a stale data
 * pointer can never be handed to the GE again. */
void texture_slot_release(struct Texture *texture);

#endif /* TEXTURE_STATS_H */
