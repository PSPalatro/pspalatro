#!/usr/bin/env bash
# test_import_github_issues.sh — the importer's park must hold (#1576)
#
# The importer can start work: on a board whose dispatcher is live, a created
# row can be spawned within one tick, and a kind-less `block` is not a park.
# `--park` therefore schedules each row and then *verifies* it against the board
# DB, so a park the board ignores is a loud failure rather than a spawned
# worker. This test stubs `gh` and `hermes` (no network, no real board) and
# proves that verification bites.
#
# Usage: bash tests/unit/test_import_github_issues.sh [repo-root]
# Exit:  0 = all pass, 1 = failure

set -euo pipefail

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
IMPORTER="$ROOT/scripts/import-github-issues.sh"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/import-test.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

pass=0; fail=0; tests=0
ok()  { pass=$((pass+1)); tests=$((tests+1)); echo "  PASS: $1"; }
bad() { fail=$((fail+1)); tests=$((tests+1)); echo "  FAIL: $1"; }
check() { # <description> <expected> <actual>
  if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 (expected '$2', got '$3')"; fi
}

# ── stub gh: three issues, one per status path ─────────────────────────────
mkdir -p "$WORK/bin"
cat > "$WORK/bin/gh" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
case "${1:-}" in
  issue)
    case "${2:-}" in
      view)  # gh issue view <N> --repo … --json … --jq '.'
        n="$3"
        case "$n" in
          11) labels='[{"name":"task"},{"name":"tech-debt"}]' ;;
          12) labels='[{"name":"task"},{"name":"in-progress"}]' ;;
          13) labels='[{"name":"task"},{"name":"hardware"}]' ;;
          *)  labels='[{"name":"task"}]' ;;
        esac
        printf '{"title":"issue %s title","body":"body of %s","labels":%s}\n' "$n" "$n" "$labels"
        ;;
      list) printf '11\n12\n13\n' ;;
      *) exit 0 ;;
    esac
    ;;
  *) exit 0 ;;
esac
STUB
chmod +x "$WORK/bin/gh"

# ── stub hermes: writes to the temp board DB, like the real CLI does ───────
cat > "$WORK/bin/hermes" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
LOG="${STUB_LOG:?}"; DB="${STUB_DB:?}"
verb=""
for a in "$@"; do case "$a" in create|schedule|list) verb="$a"; break;; esac; done
case "$verb" in
  create)
    n=$(cat "$STUB_SEQ" 2>/dev/null || echo 0); n=$((n+1)); printf '%s' "$n" > "$STUB_SEQ"
    id=$(printf 't_%08x' "$n")
    body=""
    prev=""
    for a in "$@"; do
      [ "$prev" = "--body" ] && body="$a"
      prev="$a"
    done
    mkdir -p "$STUB_BODIES"
    printf '%s' "$body" > "$STUB_BODIES/$id.txt"
    sqlite3 "$DB" "INSERT INTO tasks (id,status) VALUES ('$id','ready');"
    printf 'create %s\n' "$id" >> "$LOG"
    echo "Created task $id"
    ;;
  schedule)
    id=""
    for a in "$@"; do case "$a" in t_*) id="$a"; break;; esac; done
    printf 'schedule %s %s\n' "$id" "${*: -1}" >> "$LOG"
    if [ "${STUB_PARK_HOLDS:-1}" = 1 ]; then
      sqlite3 "$DB" "UPDATE tasks SET status='scheduled' WHERE id='$id';"
    else
      sqlite3 "$DB" "UPDATE tasks SET status='ready' WHERE id='$id';" # the broken board
    fi
    echo "Scheduled $id: ${*: -1}"
    ;;
  list) echo "board listing (stub)" ;;
  *) : ;;
esac
STUB
chmod +x "$WORK/bin/hermes"

seq_reset() { printf '0' > "$WORK/seq"; : > "$WORK/calls.log"; rm -rf "$WORK/bodies"; mkdir -p "$WORK/bodies"; }
board_reset() { rm -f "$WORK/board.db"; sqlite3 "$WORK/board.db" "CREATE TABLE tasks (id TEXT PRIMARY KEY, status TEXT);"; }

run_import() { # <extra args…> ; sets RC + OUT
  set +e
  OUT=$(PATH="$WORK/bin:$PATH" \
        STUB_LOG="$WORK/calls.log" STUB_DB="$WORK/board.db" STUB_SEQ="$WORK/seq" \
        STUB_BODIES="$WORK/bodies" \
        STUB_PARK_HOLDS="${STUB_PARK_HOLDS:-1}" \
        KANBAN_DB="$WORK/board.db" HOME="$WORK/home" \
        bash "$IMPORTER" "$@" 2>&1)
  RC=$?
  set -e
}

calls() { grep -c "^$1 " "$WORK/calls.log" 2>/dev/null || true; }
mkdir -p "$WORK/home"

# ── dry run writes nothing ────────────────────────────────────────────────
echo "=== dry run ==="
seq_reset; board_reset
run_import --dry --only "11"
check "dry run exits 0" "0" "$RC"
check "dry run creates nothing" "0" "$(calls create)"
check "dry run schedules nothing" "0" "$(calls schedule)"
if printf '%s' "$OUT" | grep -q "\[dry\] hermes kanban --board psp-latro create"; then
  ok "dry run prints the create command it would run"
else
  bad "dry run prints the create command it would run"
fi

# ── pinned list, no park: creates only ────────────────────────────────────
echo "=== --only, no --park (legacy behaviour) ==="
seq_reset; board_reset
run_import --only "11 12"
check "import exits 0" "0" "$RC"
check "two issues imported" "2" "$(calls create)"
check "nothing scheduled without --park" "0" "$(calls schedule)"
if printf '%s' "$OUT" | grep -q "may start work on them"; then
  ok "warns that the dispatcher may start work when --park is absent"
else
  bad "warns that the dispatcher may start work when --park is absent"
fi
if grep -q "marked in-progress on GitHub" "$WORK/bodies/t_00000002.txt" 2>/dev/null; then
  ok "the in-progress status note reaches the created body (read back from the create call)"
else
  bad "the in-progress status note reaches the created body (read back from the create call)"
fi

# ── park holds: verified against the board DB ─────────────────────────────
echo "=== --only --park, honest board ==="
seq_reset; board_reset
run_import --only "11 12 13" --park
check "parked import exits 0" "0" "$RC"
check "three issues imported" "3" "$(calls create)"
check "three rows scheduled" "3" "$(calls schedule)"
check "all rows read scheduled in the DB" "3" \
  "$(sqlite3 "$WORK/board.db" "SELECT count(*) FROM tasks WHERE status='scheduled';")"
if printf '%s' "$OUT" | grep -q "Park verified"; then
  ok "reports the verified park"
else
  bad "reports the verified park"
fi
if grep -q "in-progress" "$WORK/calls.log" && grep "schedule" "$WORK/calls.log" | grep -q "already owns it"; then
  ok "parks an in-progress issue with a reason naming the owning session"
else
  bad "parks an in-progress issue with a reason naming the owning session"
fi

# ── the guard bites: a board that ignores the schedule ────────────────────
echo "=== --park against a board that ignores the park (must fail loudly) ==="
seq_reset; board_reset
STUB_PARK_HOLDS=0 run_import --only "11 12" --park
if [ "$RC" -ne 0 ]; then
  ok "exits non-zero when the park did not hold (rc=$RC)"
else
  bad "exits non-zero when the park did not hold (rc=$RC)"
fi
if printf '%s' "$OUT" | grep -q "PARK FAILED"; then
  ok "names the failure"
else
  bad "names the failure"
fi
if printf '%s' "$OUT" | grep -q "hermes kanban --board psp-latro schedule t_"; then
  ok "prints the recovery command for the escaped row"
else
  bad "prints the recovery command for the escaped row"
fi
check "the rows really are un-parked in the DB" "2" \
  "$(sqlite3 "$WORK/board.db" "SELECT count(*) FROM tasks WHERE status='ready';")"

# ── no --only: falls back to the open-issue list ──────────────────────────
echo "=== default: every open issue ==="
seq_reset; board_reset
run_import --park
check "default path exits 0" "0" "$RC"
check "imports every open issue from gh" "3" "$(calls create)"
check "parks every row" "3" "$(calls schedule)"

# ── bad flag is rejected ──────────────────────────────────────────────────
echo "=== argument handling ==="
set +e
PATH="$WORK/bin:$PATH" bash "$IMPORTER" --nonsense >/dev/null 2>&1; BADRC=$?
set -e
if [ "$BADRC" -eq 2 ]; then ok "unknown flag exits 2"; else bad "unknown flag exits 2 (got $BADRC)"; fi

echo ""
echo "=== $tests checks: $pass passed, $fail failed ==="
[ "$fail" -eq 0 ] || exit 1
