#pragma once
#ifndef TEST_ATLAS_H
#define TEST_ATLAS_H

// ponytail: test-stub only. Real atlas is asset-generated at PSP build time.
struct AtlasRegion { float u, v, uw, vh; };
extern struct AtlasRegion g_atlas_regions[256];
extern int g_atlas_texture;
void atlas_set_region(int region_id, int filter);
const struct AtlasRegion *atlas_get_region(int region_id);

#endif
