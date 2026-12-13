#include "lazy_tex.h"

int lazy_tex_get(struct LazyTex *lt, int (*load)(void)) {
    if (lt->attempted)
        return lt->handle;

    lt->attempted = true;
    lt->handle = load();
    return lt->handle;
}

void lazy_tex_reset(struct LazyTex *lt) {
    lt->handle = -1;
    lt->attempted = false;
}

void lazy_once(bool *flag, void (*init)(void)) {
    if (*flag)
        return;

    *flag = true;
    init();
}
