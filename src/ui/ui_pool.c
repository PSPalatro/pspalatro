// UINode Pool Allocator — fixed-size block pool for PSP heap fragmentation
// Unity-built: included from ui/ui.c via #include "ui_pool.c"
//
// Pre-allocates POOL_CAPACITY UINodes in a contiguous array. ui_create()
// pops from the free list; ui_destroy() pushes back. No system malloc/free
// for node structs, preventing heap fragmentation across stage transitions.
//
// Children arrays (UINode**) still use realloc — they're small (avg 4,
// max ~20 pointers) and freed within a single stage, so fragmentation
// impact is negligible. If needed later, a secondary small-block pool
// can be added.

#include "global.h"
#include "log.h"
#include <string.h>

// PSP-180: reduced from 512→384 to reclaim ~48 KB .bss. Peak usage tracked
// via g_pool_peak. #1252: exhaustion degrades gracefully — alloc returns
// NULL (LOG_WARN fires as the dev signal) and all builders/creation sites
// propagate NULL instead of dereferencing; no assert so release, debug and
// host-test builds all survive.
#define POOL_CAPACITY 384

static struct UINode g_node_pool[POOL_CAPACITY];
static int g_free_head;                     // index of first free node, -1 = empty
static int g_free_next[POOL_CAPACITY];      // linked list of free indices
static int g_pool_used;                     // current number of nodes in use
static int g_pool_peak;                     // peak concurrent usage since init
static bool g_pool_initialized = false;

// #1335: pool generation. Bumped whenever a slot is released or the pool is
// reset, so a holder of a node reference can tell "the tree I cached is
// still the tree in the pool" from "a slot I cached has since been freed and
// may have been handed to a different screen". Node text no longer needs this
// (nodes own their text), but cached *node pointers* do: without it, a stale
// pointer silently aliases whatever node reuses the slot.
static int g_pool_generation;
static bool g_free_present[POOL_CAPACITY]; // true = slot is in the free list

void ui_pool_init(void)
{
    // #2302: a true reset. The old body rebuilt the free list without touching
    // live slots: a tree abandoned across init kept malloc'd children arrays
    // (orphaned — LeakSanitizer fired in #2299) AND its slots were handed out
    // again while still referenced, so a later destroy of that tree pushed the
    // same indices twice and one slot served two live nodes. Free every
    // children array and clear every slot here; the bitmap below makes a
    // destroy-after-init a safe no-op instead of a double-add.
    for (int i = 0; i < POOL_CAPACITY; i++) {
        if (g_node_pool[i].children)
            free(g_node_pool[i].children);
        memset(&g_node_pool[i], 0, sizeof(struct UINode));
        g_free_next[i] = i + 1;
        g_free_present[i] = true;
    }
    g_free_next[POOL_CAPACITY - 1] = -1;
    g_free_head = 0;
    g_pool_used = 0;
    g_pool_peak = 0;
    g_pool_initialized = true;
    g_pool_generation++;
}

struct UINode *ui_pool_alloc(void)
{
    if (!g_pool_initialized)
        ui_pool_init();                     // lazy init — safe even after explicit init
    if (g_free_head < 0) {
        LOG_WARN("UI NODE POOL EXHAUSTED (%d/%d)", g_pool_used, POOL_CAPACITY);
        return NULL;
    }
    int idx = g_free_head;
    g_free_head = g_free_next[idx];
    g_free_present[idx] = false;
    g_pool_used++;
    if (g_pool_used > g_pool_peak)
        g_pool_peak = g_pool_used;
    memset(&g_node_pool[idx], 0, sizeof(struct UINode));
    g_pool_generation++; // #1335: a new node may be a name a cache is missing
    return &g_node_pool[idx];
}

void ui_pool_free(struct UINode *node)
{
    if (!node) return;
    int idx = (int)(node - g_node_pool);    // pointer-offset into pool
    if (idx < 0 || idx >= POOL_CAPACITY)
        return;                             // not from our pool (e.g. stack-allocated test node)
    memset(node, 0, sizeof(struct UINode));
    if (g_free_present[idx])
        return; // already free (#2302: destroy-after-init must not double-add)
    g_free_present[idx] = true;
    g_free_next[idx] = g_free_head;
    g_free_head = idx;
    g_pool_used--;
    g_pool_generation++; // #1335: any cached reference may now be stale
}

int ui_pool_generation(void) {
    if (!g_pool_initialized)
        ui_pool_init();
    return g_pool_generation;
}

int ui_pool_get_peak(void)
{
    if (!g_pool_initialized)
        ui_pool_init();
    return g_pool_peak;
}

int ui_pool_get_used(void)
{
    if (!g_pool_initialized)
        ui_pool_init();
    return g_pool_used;
}
