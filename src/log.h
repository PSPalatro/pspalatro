// log.h — Lightweight logging for PSP-latro
//
// Usage:
//   LOG_DEBUG("font_id changed: %d -> %d", old, new);
//   LOG_INFO("loaded %d textures", count);
//   LOG_WARN("font %s not found, using default", name);
//   LOG_ERROR("out of memory allocating %d bytes", size);
//
// DEBUG output is compiled out when NDEBUG is defined.
// All output goes to stderr (host) or pspDebugScreen (PSP runtime).

#pragma once

#include <stdio.h>

// LOG_DEBUG — verbose, only when DEBUG enabled
#ifdef DEBUG
#define LOG_DEBUG(fmt, ...) \
    do { fprintf(stderr, "[DEBUG] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); } while (0)
#else
#define LOG_DEBUG(fmt, ...) do {} while (0)
#endif

// LOG_INFO — informational, always on
#define LOG_INFO(fmt, ...) \
    do { fprintf(stderr, "[INFO]  " fmt "\n", ##__VA_ARGS__); } while (0)

// LOG_WARN — warning, always on
#define LOG_WARN(fmt, ...) \
    do { fprintf(stderr, "[WARN]  %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); } while (0)

// LOG_ERROR — error, always on
#define LOG_ERROR(fmt, ...)                                                                                            \
    do {                                                                                                               \
        fprintf(stderr, "[ERROR] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__);                                \
    } while (0)
