#include "asset_root.h"

#include <stdio.h>
#include <string.h>

// Implementation of the invariant described in asset_root.h. Deliberately
// dependency-free (no PSP headers) so tests/unit can link the exact code the
// game runs - the same reason src/swizzle.c was split out.

static int is_absolute(const char *name) {
    if (name[0] == '/') return 1;                  // POSIX-style
    if (strncmp(name, "ms0:", 4) == 0) return 1;   // PSP memory stick
    return 0;
}

int asset_root_join(const char *root, const char *name, char *out, size_t out_sz) {
    if (root == NULL || name == NULL || out == NULL || out_sz == 0) return 0;
    if (root[0] == '\0') return 0;   // host build: nothing to prefix
    if (name[0] == '\0') return 0;
    if (is_absolute(name)) return 0;

    size_t root_len = strlen(root);
    while (root_len > 0 && root[root_len - 1] == '/') root_len--;   // never double the slash

    int n = snprintf(out, out_sz, "%.*s/%s", (int)root_len, root, name);
    return (n > 0 && (size_t)n < out_sz) ? 1 : 0;
}

int asset_root_candidate(const char *name, char *out, size_t out_sz) {
    return asset_root_join(ASSET_ROOT, name, out, out_sz);
}

int asset_root_path(const char *root, const char *name, char *out, size_t out_sz) {
    if (name == NULL || out == NULL || out_sz == 0)
        return 0;
    // A non-empty root carries a relative name — and its refusal (overflow) is
    // final, never a silent fall back to the bare name. An absolute name, and
    // an empty root (host), fall through to the copy below.
    if (root != NULL && root[0] != '\0' && !is_absolute(name))
        return asset_root_join(root, name, out, out_sz);

    int n = snprintf(out, out_sz, "%s", name);
    return (n > 0 && (size_t)n < out_sz) ? 1 : 0;
}
