# check_test_targets.sh — ordering guard for tests/unit/Makefile.
#
# WHY THIS EXISTS
# make expands a rule's prerequisites at PARSE time, but a recipe body at RUN
# time. So a suite's *_SRCS/*_TARGET block placed AFTER the
# `all: $(TEST_TARGETS)` line expands to nothing there: the suite is never
# built, while the `run:` loop — expanding later, when the variables exist —
# still executes the missing binary and reports "./test_x: No such file or
# directory". A $(X_TARGET) reference with NO definition at all is worse: it
# vanishes from both lists, so the suite is silently skipped entirely (the
# #1310 merge dropped UIB_SRCS/UIB_TARGET while leaving $(UIB_TARGET) in
# TEST_TARGETS, so test_ui_builders never built and never ran).
#
# Both failures are visible in the file text, so this guard reads the Makefile
# and requires every $(..._TARGET) named by TEST_TARGETS to be defined ABOVE
# the `all:` line. Run it via `make check-test-targets` (wired into `run`).
#
# AND THE OTHER DIRECTION, which the first cut could not see (#1550):
# a `*_SRCS` that builds a suite — it names a `test_*.c` — whose `*_TARGET` is
# NOT named by TEST_TARGETS is a suite that is never built and never run, while
# this checker and `make test` both stay green. Measured 2026-09-17:
# `SBD_SRCS`/`SBD_TARGET = test_sidebar` (#1285's twelve cases) sat in exactly
# that state while a similarly-named `test_sidebar_bake` *was* wired, which is
# what hid it. The signature when someone runs it directly is make falling
# through to its built-in `%: %.c` rule and failing to link with undefined
# symbols naming the OTHER sources in that `*_SRCS` (`_g_game_state`,
# `_ui_build_sidebar`) rather than anything in the test file.
#
# AND THE THIRD DIRECTION (#1565), which both of the above walk straight past:
# a target that IS defined before `all:` and IS named by TEST_TARGETS, but has
# no build rule at all. Neither the forward check (it asks only that the name be
# defined early) nor the reverse check (it asks only that a defined suite be
# named) can see this, and `make test` cannot either — so the checker stayed
# green while `make -C tests/unit` fell through to make's built-in `%: %.c`
# pattern, which compiles the single test file WITHOUT `test_stubs.c` and dies
# linking it. Measured 2026-09-19: the #1481 merge dropped the §5.8 block's rule
# but left `$(TEF_TARGET)` in TEST_TARGETS, so `make test` exited 2 with
# "Undefined symbols ... _g_settings, referenced from
# _graphics_draw_text_bmfont_impl" (restored by 3287da43). Undefined symbols
# naming something OTHER than the test file are the signature of this shape:
# the compile did not include the suite's own sources.
#
# AND THE FOURTH DIRECTION (#2052), which is a deletion rather than an
# omission: the Makefile assigned TEST_TARGETS TWICE, so which list `all:`
# expanded depended on assignment order, and five PRs collided appending to the
# same shared line. The list is now DERIVED by `make targets.mk` and `include`d
# at exactly one place, so adding a suite edits no shared line and a stale
# checked-in copy can no longer disagree with the suite blocks. Because the
# derived file still spells the names as `$(X_TARGET)` references, every check
# above keeps working unchanged — see the `refs` seed below, which is the one
# place the derivation is taught about.
#
# Usage: check_test_targets.sh [path/to/Makefile]   # default: Makefile
set -u

MK="${1:-Makefile}"

# #2052: when TEST_TARGETS is an `include` of the generated list, this script's
# own text no longer contains the $(..._TARGET) references, so resolve them from
# the generated file too. `include` makes the generated file's contents part of
# this Makefile as far as make is concerned, and a guard that cannot see the
# list cannot check it — so read both, and let the generated file contribute
# exactly what the literal line used to.
#
# The include's ARGUMENT is the path, not FILENAME: awk is reading the Makefile,
# so FILENAME would hand back the Makefile itself and the generated list would
# never be opened. Strip an optional `-include` prefix and any `$(dir)`-free
# relative form, and resolve against the Makefile's own directory.
LIST_DEPS="$(awk '/^[ -]*include[ \t]+[^ ]*targets\.mk/ { print $2; exit }' "$MK")"
if [ -n "${LIST_DEPS:-}" ]; then
    case "$LIST_DEPS" in
        /*) LIST_PATH="$LIST_DEPS" ;;
        *)  LIST_PATH="$(dirname "$MK")/$LIST_DEPS" ;;
    esac
    if [ -f "$LIST_PATH" ]; then
        MK="$MK $LIST_PATH"
    else
        printf "check-test-targets: FATAL: %s includes %s but that file is missing — run `make targets`\n" \
            "$MK" "$LIST_PATH" >&2
        exit 2
    fi
fi

awk '
  # #2052: a running index across every file read, so the "defined before all:"
  # check keeps working now that the list lives in an included file. awk resets
  # FNR per file but not NR, so NR alone is monotonic across the concatenation —
  # which is exactly the ordering make itself sees, since `include` splices the
  # generated file in at the include point.
  # Collect the target-variable names referenced by the single source of truth.
  /^TEST_TARGETS[ \t]*=/ {
      s = $0
      while (match(s, /\$\([A-Z_]+_TARGET\)/)) {
          refs[substr(s, RSTART + 2, RLENGTH - 3)] = 1
          s = substr(s, RSTART + RLENGTH)
      }
  }
  # The generated list spells out the same references on its own line, because
  # `include` splices it in ahead of `all:` — so it is read like any other line
  # of the Makefile and needs no special case above.
  # Where the parse-time expansion happens.
  /^all:[ \t]*\$\(TEST_TARGETS\)/ { allline = NR }
  # Suite source lists: a *_SRCS whose value names a test_*.c builds a suite, so its
  # sibling *_TARGET must be wired into TEST_TARGETS (#1550). Conservative on purpose:
  # a list that only reaches its test file through a variable is not judged here.
  match($0, /^[A-Z_]+_SRCS[ \t]*[:?]?=/) {
      v = substr($0, 1, RLENGTH)
      sub(/[ \t]*[:?]?=[ \t]*$/, "", v)
      sub(/_SRCS$/, "", v)
      if ($0 ~ /test_[A-Za-z0-9_]*\.c/) { suite[NR] = v; suitefile[NR] = FILENAME; suiteln[NR] = FNR }
  }
  # Definition lines look like `DUI_TARGET = test_draw_ui` (not `$(DUI_TARGET):`).
  match($0, /^[A-Z_]+_TARGET[ \t]*[:?]?=/) {
      v = substr($0, 1, RLENGTH)
      sub(/[ \t]*[:?]?=[ \t]*$/, "", v)
      if (!(v in def)) { def[v] = NR; defat[v] = FILENAME; defln[v] = FNR }
  }
  # Build-rule lines: `$(DUI_TARGET): $(DUI_SRCS)`. A wired, early-defined target with no
  # rule of its own still links — through the built-in `%: %.c` pattern — but only from its
  # own test file, which is the #1565 shape. (No apostrophes in this block: it is a
  # single-quoted awk program, and one would terminate it.)
  /^\$\([A-Z_]+_TARGET\)[ \t]*:/ {
      if (match($0, /\$\([A-Z_]+_TARGET\)/)) {
          v = substr($0, RSTART + 2, RLENGTH - 3)
          if (!(v in rule_nr)) { rule_nr[v] = FILENAME ":" NR }
      }
  }
  END {
      if (!allline) {
          printf "check-test-targets: FATAL: no `all: $(TEST_TARGETS)` rule found in %s\n", FILENAME
          exit 2
      }
      fail = 0; fail_fwd = 0; fail_rev = 0; fail_rule = 0; n = 0
      for (v in refs) {
          n++
          if (!(v in def)) {
              printf "ERROR: %s is named by TEST_TARGETS but never defined — its suite is silently skipped\n", v
              fail = 1; fail_fwd = 1
          } else if (def[v] > allline) {
              printf "ERROR: %s (%s:%d) is defined after all: — make expands it too early, so its suite is never built\n", v, defat[v], def[v], allline
              fail = 1; fail_fwd = 1
          } else if (!(v in rule_nr)) {
              printf "ERROR: %s is wired into TEST_TARGETS and defined at %s:%d but has no build rule — make falls through to the built-in `%%: %%.c` pattern, compiles only that test file, and dies at link (#1565)\n", v, defat[v], def[v]
              fail = 1; fail_rule = 1
          }
      }
      # Reverse direction (#1550): a suite whose target is never wired at all. The forward
      # check above cannot see this, and neither can `make test` — it prints "All suites
      # passed" over a suite that was never built.
      for (line in suite) {
          v = suite[line] "_TARGET"
          if (!(v in refs)) {
              printf "ERROR: %s_SRCS (%s:%d) builds a suite, but $(%s) is not in TEST_TARGETS — the suite is never built and never run\n", suite[line], suitefile[line], suiteln[line], v
              fail = 1; fail_rev = 1
          }
      }
      if (fail) {
          if (fail_fwd)
              printf "  fix: move the block above the include of targets.mk, alongside the other *_SRCS/*_TARGET definitions\n"
          if (fail_rev)
              printf "  fix: regenerate targets.mk (`make targets`), or delete the block — a defined suite that nothing names is a check in name only\n"
          if (fail_rule)
              printf "  fix: give the wired target its own rule — `$(X_TARGET): $(X_SRCS)` — or drop the block\n"
          exit 1
      }
      printf "check-test-targets: OK — %d suites, every one wired, defined before all:, and carrying its own rule\n", n
  }
' $MK
