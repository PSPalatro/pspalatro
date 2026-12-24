#!/usr/bin/env bash
# check_edit_gate_base.sh — edit-gate base resolution must refuse, never false-pass (#2588).
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GATE="$ROOT/scripts/gates/edit-gate.sh"
RESOLVER="$ROOT/scripts/gates/resolve_paths.py"
MAINLINE="$ROOT/scripts/lib/mainline.sh"
for f in "$GATE" "$RESOLVER" "$MAINLINE"; do
    [ -f "$f" ] || { echo "FATAL: missing $f" >&2; exit 2; }
done
WORK="$(mktemp -d "${TMPDIR:-/tmp}/edit-gate-base.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT
FIX="$WORK/repo"
mkdir -p "$FIX/scripts/gates" "$FIX/scripts/lib" "$FIX/tests/gates" "$FIX/docs"
cp "$GATE" "$FIX/scripts/gates/edit-gate.sh"
cp "$RESOLVER" "$FIX/scripts/gates/resolve_paths.py"
cp "$MAINLINE" "$FIX/scripts/lib/mainline.sh"
cat > "$FIX/scripts/check-python-env.sh" <<'SH'
#!/usr/bin/env bash
exit 0
SH
chmod +x "$FIX/scripts/check-python-env.sh"
cat > "$FIX/tests/gates/path-map.toml" <<'TOML'
[files]
"docs/note.md" = []
TOML
cat > "$FIX/tests/gates/path-map.overlay.toml" <<'TOML'
[prefixes."docs/"]
build = false
[files_build]
"docs/note.md" = false
TOML
printf 'build/\n' > "$FIX/.gitignore"
printf 'base note\n' > "$FIX/docs/note.md"
git -C "$FIX" init -q -b main
git -C "$FIX" config user.email test@example.com
git -C "$FIX" config user.name test
git -C "$FIX" add -A
git -C "$FIX" commit -qm "base"
BASE=$(git -C "$FIX" rev-parse HEAD)
git -C "$FIX" checkout -q -b topic
printf 'changed note\n' >> "$FIX/docs/note.md"
git -C "$FIX" add docs/note.md
git -C "$FIX" commit -qm "change note"
git -C "$FIX" remote add github https://github.com/scotthawes/PSP-latro.git

fails=0; pass=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fails=$((fails + 1)); printf '  FAIL: %s\n' "$1"; }
run_gate() {
    OUT="$(cd "$FIX" && bash scripts/gates/edit-gate.sh --budget 60 2>&1)"; RC=$?
}

# 1. no integration ref resolves -> refuse and name the fetch command.
run_gate
if [ "$RC" -eq 2 ] && printf '%s' "$OUT" | grep -q 'git fetch github'; then
    ok "no integration ref exits 2 and names git fetch github"
else
    bad "no integration ref should exit 2 naming git fetch github (rc=$RC): $OUT"
fi

# 2. a local branch shadowing github/main -> refuse rather than judge through it.
git -C "$FIX" update-ref refs/remotes/github/main "$BASE"
git -C "$FIX" branch github/main "$BASE"
run_gate
if [ "$RC" -eq 2 ] && printf '%s' "$OUT" | grep -qi 'shadow'; then
    ok "shadowed integration name exits 2 and names the shadow"
else
    bad "shadowed github/main should exit 2 naming the shadow (rc=$RC): $OUT"
fi

# 3. clean commit-bearing branch -> reports its changed path, not "nothing to prove".
git -C "$FIX" branch -D github/main >/dev/null
run_gate
if [ "$RC" -eq 0 ] && printf '%s' "$OUT" | grep -q '^base: refs/remotes/github/main' \
   && printf '%s' "$OUT" | grep -q '^paths: 1' \
   && printf '%s' "$OUT" | grep -q 'changed note\|paths: 1'; then
    ok "clean topic branch reports its changed path against the integration base"
else
    bad "clean topic branch should report paths: 1 against refs/remotes/github/main (rc=$RC): $OUT"
fi
if printf '%s' "$OUT" | grep -q 'nothing to prove'; then
    bad "clean topic branch was reported as nothing to prove"
else
    ok "clean topic branch is never reported as nothing to prove"
fi

printf '\nedit-gate-base: %d passed, %d failed\n' "$pass" "$fails"
[ "$fails" -eq 0 ]
