---
type: doc
status: done
area: build
tags: [pspsdk, memory, psp]
priority: p1
---

# PSP Memory Model

**Reference** — PSP memory layout: VRAM, user memory, and what the port puts where.

**TL;DR:** PSP has 4MB VRAM and 32MB user memory. VRAM is for GPU data, user memory is for code and data.

## Overview

Understanding PSP memory is critical for:
- Optimizing memory usage
- Debugging memory issues
- Understanding GPU data flow

## Memory Layout

```
0x00000000 - 0x0000FFFF : Scratchpad (16KB, fast)
0x04000000 - 0x04FFFFFF : VRAM (4MB, video)
0x08000000 - 0x08FFFFFF : Kernel memory (reserved)
0x08800000 - 0x08FFFFFF : User memory (32MB)
```

## VRAM (Video RAM)

### Purpose

- Framebuffer (what's displayed)
- Textures (GPU resources)
- Display lists (GPU commands)

### Allocation

```c
// Allocate VRAM
void *vram = vrelptr(vmalloc(size));

// VRAM pointer is relative (0x04000000 offset)
// Use vrelptr() to convert to absolute address
```

### Framebuffer

```c
// Typical framebuffer setup
#define FB_WIDTH 480
#define FB_HEIGHT 272
#define FB_SIZE (FB_WIDTH * FB_HEIGHT * 4)  // 32-bit color

void *fb0 = vrelptr(vmalloc(FB_SIZE));  // Front buffer
void *fb1 = vrelptr(vmalloc(FB_SIZE));  // Back buffer
```

## User Memory

### Purpose

- Game code (compiled C)
- Game data (assets, levels)
- Runtime heap (dynamic allocation)

### Layout

```
0x08800000 : Program start
            ↓ Code + static data
            ↓ Heap (grows up)
            ↓ Stack (grows down)
0x08FFFFFF : End of memory
```

### Allocation

```c
// Standard malloc
void *ptr = malloc(size);

// With alignment
void *ptr = memalign(16, size);

// Check available
int free = sceKernelTotalFreeMemSize();
```

## Memory Debugging

### Check Usage

```c
// Total free memory
int free = sceKernelTotalFreeMemSize();

// Largest free block
int largest = sceKernelLargestFreeMemSize();

printf("Free: %d bytes\n", free);
printf("Largest block: %d bytes\n", largest);
```

### Memory Map

```c
// Dump memory map
SceKernelMemoryPartition *part = sceKernelQueryMemoryPartitionInfo(0);
while (part) {
    printf("Partition: %08x - %08x (%d bytes)\n",
           part->start, part->start + part->size, part->size);
    part = part->link;
}
```

## Optimization Tips

### VRAM

1. **Use 16-bit textures** when possible (50% memory savings)
2. **Reuse VRAM** for different textures across screens
3. **Avoid VRAM fragmentation** by allocating large blocks

### User Memory

1. **Use static allocation** over dynamic when possible
2. **Free unused assets** before loading new ones
3. **Profile memory usage** regularly

### Scratchpad

- **16KB fast memory** for critical data
- Use for frequently accessed small buffers
- Don't store large data here

## Common Issues

### Out of Memory

```
ERROR: Out of memory
```

**Solutions:**
1. Free unused assets
2. Use 16-bit textures
3. Reduce texture sizes
4. Use streaming for large assets

### VRAM Full

```
ERROR: Not enough VRAM
```

**Solutions:**
1. Reduce framebuffer count
2. Use smaller textures
3. Unload unused textures

### Memory Leak

```
ERROR: Memory leak detected
```

**Solutions:**
1. Check all `malloc()` have matching `free()`
2. Use memory debugging tools
3. Profile allocation patterns

## See Also

- [[docs/pspsdk/README|PSP SDK Reference]]
- [[docs/pspsdk/building|Build System]]
- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
