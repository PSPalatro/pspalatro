/* sanitizer_lane_probe.c — the body check_sanitizer_lane.sh runs (#2327).
 *
 * Its ONLY correct verdict under an instrumented build is a diagnostic: it
 * indexes a stack array out of bounds, which UBSan reports as
 *   runtime error: index 5 out of bounds for type 'int[2]'
 * and ASan reports as a stack-buffer-overflow. An instrumented lane therefore
 * prints something; an un-instrumented one is silent. That difference is the
 * whole gate — see check_sanitizer_lane.sh for why a CFLAGS string is not
 * evidence that a suite was built with it.
 *
 * Deliberately NOT named test_*.c: check_suites_can_fail.sh reads every
 * test_*.c as a suite and would correctly call this vacuous (it returns 0 and
 * asserts nothing), which is true — it is a probe, not a suite.
 *
 * UB rather than a heap error because ASan cannot start on macOS (Apple clang
 * aborts in sanitizer_malloc_mac.inc before main; tests/unit/Makefile, #2327),
 * while UBSan runs on both platforms. One probe, one diagnostic on either lane.
 */
int main(void) {
    int a[2] = {0, 0};
    a[5] = 1; /* out of bounds on purpose */
    return 0;
}
