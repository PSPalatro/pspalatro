#!/usr/bin/env bash
# check_design_artefact_selftest.sh — fixtures for scripts/verify-design-artefact.sh (#2692).
#
# No network and no tracker: the issue cases run against a stub `gh` that prints a
# fixed JSON payload, so the pool never reads the real issue and never needs auth.
cd "$(dirname "$0")" || exit 2
SCRIPT="../../scripts/verify-design-artefact.sh"
[ -x "$SCRIPT" ] || { echo "FAIL: $SCRIPT missing or not executable"; exit 1; }

tmp="$(mktemp -d "${TMPDIR:-/tmp}/design-artefact.XXXXXX")" || exit 2
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/artefacts" "$tmp/bin"
touch "$tmp/artefacts/agreed.html" "$tmp/artefacts/pending.html"
cat >"$tmp/artefacts/README.md" <<'EOF'
| file | shows | status |
|------|-------|--------|
| [agreed.html](agreed.html) | an agreed artefact | **agreed** |
| [pending.html](pending.html) | still awaiting sign-off | **for approval** |
EOF

cat >"$tmp/bin/gh" <<'EOF'
#!/usr/bin/env bash
cat "$GH_STUB_JSON"
EOF
chmod +x "$tmp/bin/gh"

fails=0
ok() { printf '  ok   %s\n' "$1"; }
bad() {
    printf '  FAIL %s\n' "$1"
    fails=$((fails + 1))
}

expect_rc() {
    label="$1"
    want="$2"
    shift 2
    "$@" >/dev/null 2>&1
    got=$?
    if [ "$got" -eq "$want" ]; then ok "$label (rc $got)"; else bad "$label (want rc $want, got $got)"; fi
}

run() { "$SCRIPT" "$@"; }

# ── artefact mode ───────────────────────────────────────────────────────────
expect_rc "agreed artefact passes" 0 run --artefact agreed.html --dir "$tmp/artefacts"
expect_rc "for-approval artefact fails" 1 run --artefact pending.html --dir "$tmp/artefacts"
expect_rc "unknown artefact fails" 1 run --artefact missing.html --dir "$tmp/artefacts"
expect_rc "a path is reduced to its basename" 0 run --artefact docs/design/wireframes/agreed.html --dir "$tmp/artefacts"
expect_rc "missing README is could-not-audit" 2 run --artefact agreed.html --dir "$tmp/absent"
expect_rc "no mode is a usage error" 2 run

# ── issue mode, against the stub gh ────────────────────────────────────────
stub() {
    printf '%s' "$1" >"$tmp/issue.json"
    export GH_STUB_JSON="$tmp/issue.json"
    export PATH="$tmp/bin:$PATH"
}

stub '{"body":"Artefact: agreed.html\n","comments":[]}'
expect_rc "issue cites an agreed artefact" 0 run --issue 1 --dir "$tmp/artefacts"

stub '{"body":"- Artefact: pending.html\n","comments":[]}'
expect_rc "issue cites a for-approval artefact" 1 run --issue 1 --dir "$tmp/artefacts"

stub '{"body":"no citation here","comments":[]}'
expect_rc "issue without a citation fails" 1 run --issue 1 --dir "$tmp/artefacts"

stub '{"body":"","comments":[{"body":"Artefact: agreed.html"}]}'
expect_rc "a citation in a comment counts" 0 run --issue 1 --dir "$tmp/artefacts"

stub '{"body":"Artefact: pending.html\nArtefact: agreed.html\n","comments":[]}'
expect_rc "one unapproved artefact fails the set" 1 run --issue 1 --dir "$tmp/artefacts"

if [ "$fails" -eq 0 ]; then
    echo "design-artefact: all checks passed"
    exit 0
fi
echo "design-artefact: $fails failed"
exit 1
