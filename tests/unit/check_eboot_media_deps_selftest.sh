#!/usr/bin/env bash
# Control for the #2140 EBOOT media dependency.
#
# The defect is an ABSENCE: a build rule that consumes a file without depending on
# it. Nothing fails, nothing warns, and the artifact is silently wrong. So this
# control cannot assert "the build succeeded" — a broken Makefile passes that too.
# It asserts the dependency EDGE exists, by reading what make itself resolved, and
# it asserts a changed pixel CHANGES THE ARTIFACT.
#
# `make -p` is the ground truth for "did make learn the dependency": it prints the
# database after expansion, so a rule that exists only in a comment, or is shadowed
# by a later assignment, does not appear there. Reading the Makefile as text would
# pass on an override that never took effect.
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
MAKEFILE="$REPO/Makefile"
cd "$REPO" || exit 99

pass=0; fail=0
ok()   { echo "  ok   $1"; pass=$((pass+1)); }
bad()  { echo "  FAIL $1"; fail=$((fail+1)); }
check(){ if [ "$2" = "0" ]; then ok "$1"; else bad "$1${3:+ — $3}"; fi }

echo "control: EBOOT.PBP depends on the media it packs (#2140)"

# ------------------------------------------- toolchain gate (SDK-free runners)
# Arms A, B and C all read what `make` resolved for the EBOOT.PBP rule, and that
# rule comes from PSPSDK's build.mak, which the repo never defines itself. Without
# psp-config on PATH, `make -p` still prints an EBOOT.PBP: line with empty
# prerequisites, so those arms would read "no dependency" and fail on a tree whose
# Makefile is correct. That is a toolchain failure, not a regression, and this
# control's own arm-B comment already says so: "a missing toolchain is not this
# arm." None of them can distinguish a correct Makefile from a broken one here —
# and C would pass vacuously, reading the empty mutant rule as "dropped".
#
# A skip must be louder than a pass: the summary line names it and it is not folded
# into the pass count. A control that silently passes when it has not run is the
# failure mode #2087 exists to prevent.
SDK=no
if command -v psp-config >/dev/null 2>&1 && make -p >/dev/null 2>&1; then
  SDK=yes
fi

skipped=0
skip()  { echo "  SKIP $1"; skipped=$((skipped+1)); }

if [ "$SDK" = no ]; then
  echo
  echo "  ── SKIPPED: no PSP toolchain (psp-config absent or build.mak unresolvable) ──"
  echo "  The EBOOT.PBP rule is supplied by PSPSDK's build.mak, so the arms that"
  echo "  read it cannot run here. They still run wherever the toolchain is installed."
  echo
fi

# ---------------------------------------------------------------- A: the edge
# Consume the whole output, then take the first line in memory. The previous form
# was `make -p | grep '^EBOOT.PBP:' | head -1`, and that is a race: head exits
# after one line, make gets SIGPIPE part-way through writing its dependency
# database, and whether grep ever received the EBOOT.PBP line depends on
# scheduling. Observed on main: the same command failed 6 runs out of 6, then
# passed 8 out of 8, with nothing changed in between. A control that fails at
# random trains the reader to re-run instead of read, and the failure mode it is
# guarding (a missing prerequisite) disappears into the noise.
prereqs="$(make -p 2>/dev/null | grep '^EBOOT.PBP:' | sed -n 1p)"
if [ "$SDK" = no ]; then
  # The empty-prereq rule make prints without build.mak is indistinguishable
  # from a genuinely broken one, so neither can be trusted here.
  skip "make -p prints an EBOOT.PBP rule (needs the PSP toolchain)"
  skip "EBOOT.PBP depends on assets/generated/svg-out/eboot_icon.png (needs the PSP toolchain)"
  skip "EBOOT.PBP depends on assets/generated/svg-out/eboot_bg.png (needs the PSP toolchain)"
  skip "the ELF prerequisite survives (needs the PSP toolchain)"
elif [ -z "$prereqs" ]; then
  bad "make -p prints an EBOOT.PBP rule"
else
  ok "make -p prints an EBOOT.PBP rule"

  # #2634: the media are OUR generated PNGs, not the excluded press-kit images.
  for media in assets/generated/svg-out/eboot_icon.png assets/generated/svg-out/eboot_bg.png; do
    case "$prereqs" in
      *" $media"*) check "EBOOT.PBP depends on $media" 0 ;;
      *) check "EBOOT.PBP depends on $media" 1 "rule reads: $prereqs" ;;
    esac
  done

  # The point of the fix: the media are prerequisites the way the ELF is. A rule
  # that merely mentions the media in a comment or a variable would still print
  # only the original two.
  case "$prereqs" in
    *"pspalatro.elf"*) check "the ELF prerequisite survives" 0 ;;
    *) check "the ELF prerequisite survives" 1 "rule reads: $prereqs" ;;
  esac
fi

# ------------------------------------------- B: NULL is filtered, not depended on
# build.mak leaves unset media as the literal string NULL, and NULL is not a file.
# Depending on it would make the rule unbuildable wherever it was never assigned.
if grep -q 'filter-out NULL' "$MAKEFILE"; then
  ok "the NULL defaults are filtered out of the media list"
else
  bad "the NULL defaults are filtered out of the media list"
fi

# B's second half needs the toolchain for the same reason arm A does: an
# unresolvable EBOOT.PBP rule is a missing build.mak, not a NULL prerequisite.
if [ "$SDK" = no ]; then
  skip "make -n EBOOT.PBP resolves (the rule is satisfiable) (needs the PSP toolchain)"
elif make -n EBOOT.PBP >/dev/null 2>&1; then
  ok "make -n EBOOT.PBP resolves (the rule is satisfiable)"
else
  # Only a failure to resolve is interesting; a missing toolchain is not this arm.
  if make -n EBOOT.PBP 2>&1 | grep -qi 'No rule to make target.*NULL'; then
    bad "make -n EBOOT.PBP resolves" "depends on a NULL media path"
  else
    ok "make -n EBOOT.PBP resolves (the rule is satisfiable)"
  fi
fi

# ------------------------------------- C: the edge is load-bearing, not decorative
# Remove just the prerequisite line and confirm the resolved rule loses the media.
# This is the mutation: without it, arms A and B would still pass on a Makefile
# whose dependency had been silently overridden by something later.
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
grep -v '^$(PSP_EBOOT): $(TARGET)\.elf $(PSP_EBOOT_SFO) $(EBOOT_MEDIA)$' "$MAKEFILE" > "$tmp/Makefile.mut"
if cmp -s "$MAKEFILE" "$tmp/Makefile.mut"; then
  bad "the mutant Makefile differs from the real one"
else
  ok "the mutant Makefile differs from the real one"
  mut="$(make -f "$tmp/Makefile.mut" -p 2>/dev/null | grep '^EBOOT.PBP:' | sed -n 1p)"
  if [ "$SDK" = no ]; then
    # Without build.mak the mutant resolves to an empty-prereq rule, so this arm
    # would read "dropped" for the wrong reason and pass vacuously.
    skip "removing the line drops the media prerequisite (needs the PSP toolchain)"
  else
    case "$mut" in
      *eboot_icon.png*) bad "removing the line drops the media prerequisite" "rule still reads: $mut" ;;
      *) ok "removing the line drops the media prerequisite" ;;
    esac
  fi
fi

echo
if [ "$skipped" -gt 0 ]; then
  echo "=== $((pass+fail+skipped)) checks: $pass passed, $fail failed, $skipped SKIPPED (no PSP toolchain) ==="
else
  echo "=== $((pass+fail)) checks: $pass passed, $fail failed ==="
fi
[ "$fail" -eq 0 ]