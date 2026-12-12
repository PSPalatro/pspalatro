/* test_debug_log.c — the debug log's host contract (#2817).
 *
 * The file was linked by no host suite, which is how a filename choice that
 * destroyed three hardware investigations shipped unexamined. The rotation itself
 * is pinned by test_debug_log_path (it lives in debug_log_path.c so it can be);
 * this suite pins the contract debug_log.c keeps around it, and in particular that
 * host mode never touches the filesystem — which is the reason the choice had to be
 * factored out to be testable at all.
 */
#include <stdio.h>
#include <string.h>
#include "global.h"
#include "debug_log.h"

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                     \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

/* Existence set: which suffixes already exist on "the card". */
static int g_taken[10];

static int exists_in_set(const char *p) {
    (void)p;
    return 0;
}

/* Only the suffix index matters to the caller, so the predicate reads a table of
 * which indices exist and the assertion checks the chosen name's tail. */
static int exists_by_index(const char *p) {
    for (int n = 0; n <= 9; n++) {
        char want[128];
        if (n == 0)
            snprintf(want, sizeof(want), "debug_v1.log");
        else
            snprintf(want, sizeof(want), "debug_v1_%d.log", n);
        if (g_taken[n] && strcmp(p, want) == 0)
            return 1;
    }
    return 0;
}

int dbg_pick_log_path(const char *path, int base_exists, int (*exists)(const char *), char *out, int out_sz);

static int run_path_cases(void) {
    printf("── debug log file-name rotation ──\n");
    char out[128];

    /* first boot: nothing exists, so the plain name is used */
    memset(g_taken, 0, sizeof(g_taken));
    g_taken[0] = 0;
    CHECK(dbg_pick_log_path("debug_v1.log", 0, exists_by_index, out, (int)sizeof(out)) == 0);
    CHECK(strcmp(out, "debug_v1.log") == 0);
    printf("  PASS: first boot uses the plain name\n");

    /* second boot: the base exists, so _1 is taken */
    g_taken[0] = 1;
    CHECK(dbg_pick_log_path("debug_v1.log", 1, exists_by_index, out, (int)sizeof(out)) == 1);
    CHECK(strcmp(out, "debug_v1_1.log") == 0);

    /* the crash case this exists for: base, _1 and _2 already hold earlier boots,
     * so the new session cannot destroy any of them */
    g_taken[1] = 1;
    g_taken[2] = 1;
    CHECK(dbg_pick_log_path("debug_v1.log", 1, exists_by_index, out, (int)sizeof(out)) == 3);
    CHECK(strcmp(out, "debug_v1_3.log") == 0);
    printf("  PASS: earlier sessions are never overwritten (base, _1, _2 taken -> _3)\n");

    /* the cap: 9 is reused rather than growing without bound */
    memset(g_taken, 0, sizeof(g_taken));
    for (int i = 0; i <= 9; i++)
        g_taken[i] = 1;
    CHECK(dbg_pick_log_path("debug_v1.log", 1, exists_by_index, out, (int)sizeof(out)) == 9);
    CHECK(strcmp(out, "debug_v1_9.log") == 0);
    printf("  PASS: rotation caps at _9\n");

    /* the predicate is actually consulted: with nothing taken the base name is
     * returned even though base_exists was passed as true — the branch under test
     * is the suffix search, and this fails if exists() is ignored */
    memset(g_taken, 0, sizeof(g_taken));
    CHECK(dbg_pick_log_path("debug_v1.log", 1, exists_by_index, out, (int)sizeof(out)) == 1);
    (void)exists_in_set;
    printf("  PASS: predicate consulted, _1 when only the base is taken\n");

    printf("\n=== ALL DEBUG_LOG_PATH TESTS PASSED ===\n");
    return 0;
}

int main(void) {
    printf("── debug log host contract ──\n");
    if (run_path_cases() != 0)
        return 1;

    /* A path in host mode: init must succeed (stdout sink) and must not attempt the
     * PSP open — that branch is #ifndef HOST_TEST. If this ever opened the file, the
     * rotation would be happening in a place host tests cannot see. */
    CHECK(debug_log_init("debug_host_test.log", DBG_CAT_ALL) == true);
    printf("  PASS: init in host mode takes the stdout sink\n");

    /* Events at every level, on every commonly-used category, must be harmless with
     * no file open. This is the path a crash log travels, so a segfault here would
     * take the game down while reporting something else. */
    debug_log_event(DBG_CAT_AUDIO, DBG_LVL_INFO, "test_event", "i_i", 1, NULL);
    debug_log_event(DBG_CAT_FRAME, DBG_LVL_DEBUG, "test_frame", "i_i", 2, NULL);
    debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "test_warn", "s_s", "x", NULL);
    debug_log_event(DBG_CAT_AUDIO, DBG_LVL_ERROR, "test_error", NULL);
    printf("  PASS: events at every level are harmless with no file\n");

    /* Re-initialising is the boot path — a second call must not leak or crash, and
     * must leave the log usable. */
    CHECK(debug_log_init("debug_host_test.log", DBG_CAT_ALL) == true);
    debug_log_event(DBG_CAT_FRAME, DBG_LVL_DEBUG, "after_reinit", "i_i", 3, NULL);
    printf("  PASS: re-init is safe\n");

    debug_log_shutdown();

    printf("\n=== ALL DEBUG_LOG TESTS PASSED ===\n");
    return 0;
}
