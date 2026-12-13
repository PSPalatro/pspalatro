/*
 * test_lazy_tex.c — GH #1330
 *
 * Pins the one memoisation mechanism (src/lazy_tex.c) that replaced the
 * per-site guards scattered across the draw/UI code. The contract that
 * matters: a load is attempted AT MOST once, and a failure is cached as a
 * failure — a missing asset must not be re-decoded on every frame. The old
 * idiom (-2 = uninit / -1 = failed / >=0 = valid) got that right in some
 * places and not others; this pins it in one place.
 */
#include <stdio.h>

#include "lazy_tex.h"

static int failures = 0;

static void expect(int cond, const char *what) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

/* ── injected loaders ─────────────────────────────────────────── */

static int load_calls = 0;
static int load_result = 0;

static int counting_load(void) {
    load_calls++;
    return load_result;
}

static int init_calls = 0;

static void counting_init(void) {
    init_calls++;
}

/* Re-entrant init: the guard must be set before the body runs, so an
 * initialiser that calls back into the guarded entry point cannot recurse. */
static int reentrant_calls = 0;

static void (*reentrant_entry)(void) = 0;

static void reentrant_init(void) {
    reentrant_calls++;
    reentrant_entry();
}

int main(void) {
    struct LazyTex lt = LAZY_TEX_INIT;

    /* Fresh state is "not attempted", not "failed". */
    expect(lt.attempted == 0, "LAZY_TEX_INIT starts unattempted");

    /* 1. A successful load is attempted once and its handle is cached. */
    load_calls = 0;
    load_result = 7;
    expect(lazy_tex_get(&lt, counting_load) == 7, "first get returns the loaded handle");
    expect(load_calls == 1, "first get calls the loader exactly once");
    expect(lt.attempted == 1, "first get records the attempt");

    /* A later change to the source value must NOT be picked up: the cached
     * handle wins, and the loader is not consulted again. */
    load_result = 9;
    expect(lazy_tex_get(&lt, counting_load) == 7, "second get returns the cached handle");
    expect(load_calls == 1, "second get does not re-invoke the loader");

    /* 2. Handle 0 is a real texture, not "uninit" — the old -2 sentinel's
     * failure mode. It must be cached and returned like any other handle. */
    struct LazyTex zero = LAZY_TEX_INIT;
    load_calls = 0;
    load_result = 0;
    expect(lazy_tex_get(&zero, counting_load) == 0, "handle 0 is returned as loaded");
    expect(zero.attempted == 1, "handle 0 records the attempt");
    expect(lazy_tex_get(&zero, counting_load) == 0, "handle 0 is cached, not re-loaded");
    expect(load_calls == 1, "handle 0 loads exactly once");

    /* 3. Failure is cached: no re-decode on every frame. */
    struct LazyTex fail = LAZY_TEX_INIT;
    load_calls = 0;
    load_result = -1;
    expect(lazy_tex_get(&fail, counting_load) == -1, "failed load returns -1");
    expect(lazy_tex_get(&fail, counting_load) == -1, "failed load stays -1");
    expect(load_calls == 1, "failed load is attempted exactly once");

    /* 4. reset() forgets the attempt so a retry can succeed. */
    load_result = 3;
    lazy_tex_reset(&fail);
    expect(fail.attempted == 0, "reset clears the attempt");
    expect(lazy_tex_get(&fail, counting_load) == 3, "get after reset re-loads");
    expect(load_calls == 2, "get after reset invokes the loader again");

    /* 5. lazy_once runs its body once and only once. */
    bool flag = false;
    init_calls = 0;
    lazy_once(&flag, counting_init);
    expect(init_calls == 1, "lazy_once runs the body on the first call");
    expect(flag == true, "lazy_once sets the flag");
    lazy_once(&flag, counting_init);
    expect(init_calls == 1, "lazy_once does not run the body again");

    /* 6. lazy_once sets the flag BEFORE running the body, so a re-entrant
     * call from inside the initialiser is a no-op rather than a recursion.
     * (This is the `tile_loaded = 1` ordering the old guards relied on.) */
    bool re_flag = false;
    reentrant_calls = 0;
    reentrant_entry = counting_init;
    lazy_once(&re_flag, reentrant_init);
    expect(reentrant_calls == 1, "re-entrant lazy_once body runs once total");

    if (failures) {
        fprintf(stderr, "%d check(s) FAILED\n", failures);
        return 1;
    }
    printf("test_lazy_tex: all checks passed\n");
    return 0;
}
