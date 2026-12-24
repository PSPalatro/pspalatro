#!/usr/bin/env bash
# test_issue_lease.sh — Git-ref lease race tests (#1454)
#
# Uses a throwaway bare remote to exercise the claim/release lifecycle
# without touching the real GitHub repo.  The race scenarios run two
# concurrent claimers and assert exactly one succeeds.
#
# NOTHING HERE CAN WAIT FOR EVER (#2639). Every claim is run under
# tests/unit/timeout_exec.py at LEASE_MAX_SECS (default 90 s), and the tool
# bounds each of its own subprocesses at ISSUE_LEASE_STEP_TIMEOUT (default
# 60 s) and names the one that expired. The `=== step cap ===` section proves
# both by stalling a git read and a gh probe on purpose.
#
# Usage: bash tests/unit/test_issue_lease.sh [repo-root]
# Exit:  0 = all pass, 1 = failure

set -euo pipefail

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
LEASE="$ROOT/scripts/issue-lease.sh"
# Scratch must not be a hardcoded path. It was one macOS agent-harness directory,
# which meant the suite that guards the lease CAS primitive — the mechanism
# AGENTS.md calls mandatory — could not create its work dir on Linux at all:
# `mktemp: failed to create directory via template '...T/opencode/lease-test.XXXXXX'`.
# On a Mac it only worked because that harness happened to have made the directory.
# Now take the platform's own temp dir, which mktemp defaults to.
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

pass=0; fail=0; tests=0
ok() { pass=$((pass+1)); tests=$((tests+1)); echo "  PASS: $1"; }
bad() { fail=$((fail+1)); tests=$((tests+1)); echo "  FAIL: $1"; }

# ── every lease invocation is capped (#2639) ────────────────────────────────
#
# The claim path used to be unbounded, so this test could hang where it could not
# fail: a `run_check_phase.sh` was found five hours old, blocked, with 0.1 s of
# CPU, because the phase was waiting inside `issue-lease.sh claim`. The tool now
# bounds each of its own steps (ISSUE_LEASE_STEP_TIMEOUT, default 60 s) and names
# the one that ran out — but a *check* must also be capped one layer out, so that
# running this file by hand (an agent does that) cannot wait either.
#
# The outer cap is deliberately above the tool's: the tool reports first, with the
# step, and this only catches a hang the tool itself could not reach. Both are far
# below the phase pool's 600 s, so the narrowest layer is the one that speaks.
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LEASE_MAX_SECS="${LEASE_MAX_SECS:-90}"
lease() {
    python3 "$SELF_DIR/timeout_exec.py" "$LEASE_MAX_SECS" bash "$LEASE" "$@"
}

# ── helper: throwaway bare remote + linked checkout ────────────────────────
make_repo() { # <name> → prints the checkout path
    local d="$WORK/$1"
    local bare="$WORK/$1.git"
    git init --bare -q "$bare" 2>/dev/null
    git clone -q "$bare" "$d" 2>/dev/null
    git -C "$d" remote rename origin github 2>/dev/null || true
    git -C "$d" config user.email "test@example.invalid"
    git -C "$d" config user.name "Test"
    echo "init" > "$d/.lease-init"
    git -C "$d" add -A && git -C "$d" commit -qm "init"
    # Push HEAD, not `main`: the branch this commit lands on is whatever the local
    # git's init.defaultBranch says, and that is `master` on the Ubuntu runners.
    # Pushing `main` there fails with "src refspec main does not match any", which
    # is what the first CI run of this suite did. HEAD:main is the remote ref
    # either way.
    git -C "$d" push -q github HEAD:main
    printf '%s' "$d"
}

# ── basic lifecycle ────────────────────────────────────────────────────────
echo "=== issue-lease basic lifecycle ==="
R=$(make_repo basic)

cd "$R"
OUT=$(lease status 100 2>&1) || true
echo "$OUT" | grep -q "unclaimed" && ok "status: unclaimed before any claim" || bad "status: expected unclaimed, got: $OUT"

cd "$R"
OUT=$(lease claim 100 session-alpha 2>&1)
echo "$OUT" | grep -q "OK" && ok "claim: first claim succeeds" || bad "claim: expected OK, got: $OUT"

cd "$R"
OUT=$(lease status 100 2>&1)
echo "$OUT" | grep -q "session-alpha" && ok "status: shows correct owner" || bad "status: expected session-alpha, got: $OUT"

cd "$R"
OUT=$(lease claim 100 session-beta 2>&1) || true
echo "$OUT" | grep -q "FAIL" && ok "claim: second session rejected" || bad "claim: expected FAIL, got: $OUT"

cd "$R"
OUT=$(lease release 100 session-beta 2>&1) || true
echo "$OUT" | grep -q "FAIL" && ok "release: wrong session cannot release" || bad "release: expected FAIL, got: $OUT"

cd "$R"
OUT=$(lease release 100 session-alpha 2>&1)
echo "$OUT" | grep -q "OK" && ok "release: owner releases" || bad "release: expected OK, got: $OUT"

cd "$R"
OUT=$(lease status 100 2>&1) || true
echo "$OUT" | grep -q "unclaimed" && ok "status: unclaimed after release" || bad "status: expected unclaimed, got: $OUT"

# ── concurrent race: exactly one winner ────────────────────────────────────
echo ""
echo "=== issue-lease concurrent race ==="
R2=$(make_repo race)

claim_race() {
    local session="$1" result_file="$2"
    local rc=0
    (cd "$R2" && lease claim 200 "$session" > /dev/null 2>&1) || rc=$?
    echo "$rc" > "$result_file"
}

claim_race race-session-A "$R2/../A-result" &
PID_A=$!
claim_race race-session-B "$R2/../B-result" &
PID_B=$!

wait $PID_A $PID_B || true  # background jobs may exit non-zero; we check results below

CODE_A=$(cat "$R2/../A-result" 2>/dev/null || echo "99")
CODE_B=$(cat "$R2/../B-result" 2>/dev/null || echo "99")

if [ "$CODE_A" = "0" ] && [ "$CODE_B" = "1" ]; then
    ok "race: session-A wins, session-B rejected"
elif [ "$CODE_A" = "1" ] && [ "$CODE_B" = "0" ]; then
    ok "race: session-B wins, session-A rejected"
else
    bad "race: unexpected outcome (A=$CODE_A, B=$CODE_B)"
fi

# Verify the winner's identity
OUT=$(cd "$R2" && lease status 200 2>&1)
if echo "$OUT" | grep -q "session-A"; then
    ok "race: winner is session-A"
elif echo "$OUT" | grep -q "session-B"; then
    ok "race: winner is session-B"
else
    bad "race: cannot determine winner: $OUT"
fi

# ── TTL expiry (sequential — no race needed) ───────────────────────────────
echo ""
echo "=== issue-lease TTL expiry ==="

# Sub-test A: claim while active → rejected
R3a=$(make_repo ttl-active)
cd "$R3a"
OUT=$(lease claim 300 session-active --ttl 60 2>&1)
echo "$OUT" | grep -q "OK" && ok "claim with long TTL succeeds" || bad "claim: $OUT"

OUT=$(lease claim 300 session-other 2>&1) || true
echo "$OUT" | grep -q "FAIL" && ok "claim while active: rejected" || bad "claim while active: $OUT"

# Sub-test B: TTL expiry → takeover
R3b=$(make_repo ttl-expire)
cd "$R3b"
OUT=$(lease claim 301 session-expiring --ttl 1 2>&1)
echo "$OUT" | grep -q "OK" && ok "claim with 1s TTL succeeds" || bad "claim with TTL: $OUT"

sleep 2

OUT=$(lease claim 301 session-other 2>&1) || true
echo "$OUT" | grep -q "OK" && ok "claim after TTL expiry: succeeds" || bad "claim after TTL: $OUT"

OUT=$(lease status 301 2>&1)
echo "$OUT" | grep -q "session-other" && ok "status after expiry takeover: correct owner" || bad "status after expiry: $OUT"

# ── push transport: the ref's state is the verdict (#1615) ─────────────────
echo ""
echo "=== issue-lease push transport (#1615) ==="

# The observed fault: `git push` of the freshly commit-tree'd lease commit exits
# non-zero (`error: RPC failed; HTTP 400 …`) — sometimes *after* the ref has been
# created, sometimes without creating it.  It is intermittent against the real
# remote, so both shapes are pinned here with a `git` shim on PATH that performs
# the push for real and then exits non-zero, exactly as the transport does.
SHIM="$WORK/shim"
REAL_GIT="$(command -v git)"
mkdir -p "$SHIM"
{
    printf '#!/usr/bin/env bash\nreal_git=%q\n' "$REAL_GIT"
    cat <<'SHIM_BODY'
# Simulates the observed push fault for the lease tests.  Only the claim-ref push
# is intercepted; every other invocation goes to the real git untouched.
# Also guards #2594: local file pushes skip pre-push hooks in git, so a wrapper
# stands in for the code hook and refuses a claim-ref push without --no-verify.
for a in "$@"; do
    if [ "$a" = "push" ]; then
        is_push=1
        case " $* " in
            *" refs/heads/claims/"*) has_claim=1 ;;
        esac
        break
    fi
done
if [ "${is_push:-0}" = "1" ] && [ "${has_claim:-0}" = "1" ]; then
    has_nv=0
    for a in "$@"; do [ "$a" = "--no-verify" ] && has_nv=1; done
    if [ "$has_nv" = "0" ]; then
        echo "pre-push hook refused: claim push lacks --no-verify" >&2
        exit 1
    fi
fi
mode="${LEASE_TEST_PUSH_MODE:-}"
[ -n "$mode" ] || exec "$real_git" "$@"

pos=()
for a in "$@"; do
    case "$a" in -*) ;; *) pos+=("$a") ;; esac
done
[ "${#pos[@]}" -eq 3 ] || exec "$real_git" "$@"
[ "${pos[0]}" = "push" ] || exec "$real_git" "$@"
remote="${pos[1]}"
refspec="${pos[2]}"
case "$refspec" in :*) exec "$real_git" "$@" ;; esac   # delete push (release)
refpart="${refspec#*:}"
sha="${refspec%%:*}"

case "$mode" in
    land-then-fail)    "$real_git" push "$remote" "$sha:$refpart" >/dev/null 2>&1 || true ;;
    foreign-then-fail) "$real_git" push "$remote" "${LEASE_TEST_FOREIGN_SHA}:$refpart" >/dev/null 2>&1 || true ;;
    fail-only)         : ;;
    land-on-retry)     # first attempt vanishes, second lands: the transport fault's
                       # shape B followed by a clean retry (#1624)
                       n=0
                       if [ -n "${LEASE_TEST_STATE:-}" ] && [ -f "$LEASE_TEST_STATE" ]; then
                           n=$(cat "$LEASE_TEST_STATE")
                       fi
                       n=$((n + 1))
                       [ -n "${LEASE_TEST_STATE:-}" ] && printf '%s' "$n" > "$LEASE_TEST_STATE"
                       if [ "$n" -ge 2 ]; then
                           "$real_git" push "$remote" "$sha:$refpart" >/dev/null 2>&1 && exit 0
                       fi ;;
    never-lands)       : ;;
esac

echo "error: RPC failed; HTTP 400 curl 22 The requested URL returned error: 400" >&2
echo "send-pack: unexpected disconnect while reading sideband packet" >&2
echo "fatal: the remote end hung up unexpectedly" >&2
echo "Everything up-to-date"
exit 1
SHIM_BODY
} > "$SHIM/git"
chmod +x "$SHIM/git"

OUT=""; RC=99
shim_claim() { # <repo> <issue> <session> <mode> [foreign-sha]
    local repo="$1" issue="$2" session="$3" mode="$4" foreign="${5:-}"
    local rc=0
    OUT=$(cd "$repo" && PATH="$SHIM:$PATH" LEASE_TEST_PUSH_MODE="$mode" \
              LEASE_TEST_FOREIGN_SHA="$foreign" \
              LEASE_TEST_STATE="${LEASE_TEST_STATE:-}" \
              lease claim "$issue" "$session" 2>&1) || rc=$?
    RC=$rc
}

# #2594: local file pushes skip pre-push hooks, so the wrapper above stands in
# for the code hook and refuses a claim push without --no-verify. The claim (and
# its release) must still succeed from a dirty checkout with the hook present.
echo "=== issue-lease claim bypasses code pre-push hook (#2594) ==="
R_HOOK=$(make_repo claim-hook)
printf 'dirty staged work\n' > "$R_HOOK/dirty.txt"
git -C "$R_HOOK" add dirty.txt
RC=0
OUT=$(cd "$R_HOOK" && PATH="$SHIM:$PATH" lease claim 101 session-hook 2>&1) || RC=$?
[ "${RC:-0}" = "0" ] && ok "claim: succeeds through the pre-push guard" \
    || bad "claim: failed through pre-push guard (rc=${RC:-0}): $OUT"
echo "$OUT" | grep -q "OK: issue #101 claimed by session-hook" \
    && ok "claim: reports OK after bypassing the hook" \
    || bad "claim: did not report OK: $OUT"
OUT=$(cd "$R_HOOK" && lease status 101 2>&1)
echo "$OUT" | grep -q "session-hook" && ok "claim: claim ref is readable" \
    || bad "claim: claim ref not readable: $OUT"
RC=0
OUT=$(cd "$R_HOOK" && PATH="$SHIM:$PATH" lease release 101 session-hook 2>&1) || RC=$?
[ "${RC:-0}" = "0" ] && ok "release: delete push also bypasses the code hook" \
    || bad "release: failed through pre-push guard (rc=${RC:-0}): $OUT"

# Shape A: the push exits non-zero but the ref lands carrying our commit.
# The claim *succeeded* — reporting FAIL here is the defect.
R4=$(make_repo push-landed)
shim_claim "$R4" 400 session-A land-then-fail
[ "$RC" = "0" ] && ok "transport: non-zero push that landed uses the ref's verdict (exit 0)" \
    || bad "transport: expected exit 0, got $RC: $OUT"
echo "$OUT" | grep -q "^OK" && ok "transport: non-zero push that landed reports OK" \
    || bad "transport: expected OK, got: $OUT"
echo "$OUT" | grep -q "FAIL" && bad "transport: shape A must not report FAIL: $OUT" \
    || ok "transport: shape A reports no FAIL"
TIP_A=$(git -C "$R4" ls-remote github refs/heads/claims/issue-400 | awk '{print $1}')
[ -n "$TIP_A" ] && ok "transport: shape A really landed the ref" \
    || bad "transport: shape A expected the ref to exist"
git -C "$R4" log -1 --format=%s "$TIP_A" 2>/dev/null | grep -q '"session_id":"session-A"' \
    && ok "transport: shape A ref carries our session" \
    || bad "transport: shape A ref does not carry our session"
echo "$OUT" | grep -q "RPC failed; HTTP 400" \
    && ok "transport: shape A keeps git's own error visible" \
    || bad "transport: shape A dropped git's error: $OUT"

# Shape B: the push exits non-zero and the ref really is absent.
# The claim genuinely failed — FAIL is right, but it has to carry git's reason.
R5=$(make_repo push-absent)
shim_claim "$R5" 401 session-B fail-only
[ "$RC" = "1" ] && ok "transport: non-zero push that did not land fails (exit 1)" \
    || bad "transport: expected exit 1, got $RC: $OUT"
echo "$OUT" | grep -q "could not push claim ref" \
    && ok "transport: shape B reports the push failure" \
    || bad "transport: expected the push-failure message, got: $OUT"
echo "$OUT" | grep -q "RPC failed; HTTP 400" \
    && ok "transport: shape B keeps git's own error in the message" \
    || bad "transport: shape B dropped git's error: $OUT"
git -C "$R5" ls-remote github refs/heads/claims/issue-401 | grep -q . \
    && bad "transport: shape B expected no ref, but one exists" \
    || ok "transport: shape B left no ref"

# Control: a push that loses the race to another session, while also exiting
# non-zero — still FAIL, and it must name the session that actually holds the ref.
R6=$(make_repo push-foreign)
FOREIGN=$(cd "$R6" && git commit-tree "$(git rev-parse HEAD^{tree})" \
    -m 'issue-lease {"session_id":"session-rival","claimed_at":"2026-01-01T00:00:00Z","expires_at":"2036-01-01T00:00:00Z"}')
shim_claim "$R6" 402 session-C foreign-then-fail "$FOREIGN"
[ "$RC" = "1" ] && ok "control: a rival's tip is not a win (exit 1)" \
    || bad "control: expected exit 1, got $RC: $OUT"
echo "$OUT" | grep -q "session-rival" \
    && ok "control: FAIL names the session holding the ref" \
    || bad "control: FAIL did not name the rival: $OUT"
git -C "$R6" ls-remote github refs/heads/claims/issue-402 | awk '{print $1}' | grep -qx "$FOREIGN" \
    && ok "control: the rival's commit is still the ref tip" \
    || bad "control: the rival's commit is not the ref tip"

# Retry: the transport fault that leaves the ref *absent* is retried once, and the
# retry is what lands the claim (#1624).  Two things must hold besides "it works":
# the retry must not fire when the CAS already succeeded, and it must not mask a
# push that never lands.
echo ""
echo "=== issue-lease retry (#1624) ==="

R7=$(make_repo push-retry)
export LEASE_TEST_STATE="$WORK/retry-state"; rm -f "$LEASE_TEST_STATE"
shim_claim "$R7" 403 session-R land-on-retry
[ "$RC" = "0" ] && ok "retry: a push that leaves the ref unset is retried and lands (exit 0)" \
    || bad "retry: expected exit 0 after the retry, got $RC: $OUT"
echo "$OUT" | grep -q "^OK" && ok "retry: the claim reports OK after the retry" \
    || bad "retry: expected OK, got: $OUT"
echo "$OUT" | grep -q "NOTE: the claim push left the ref unset" \
    && ok "retry: it says the claim took two attempts" \
    || bad "retry: did not report the retry: $OUT"
TIP_R=$(git -C "$R7" ls-remote github refs/heads/claims/issue-403 | awk '{print $1}')
[ -n "$TIP_R" ] && ok "retry: the ref landed on the second attempt" \
    || bad "retry: expected the ref to exist"

# The retry must not fire when the ref already carries our commit (shape A): a
# second push there is pointless, and the NOTE would be a false report.
R8=$(make_repo push-no-retry)
rm -f "$WORK/retry-state"
shim_claim "$R8" 404 session-R2 land-then-fail
[ "$RC" = "0" ] && ok "retry: shape A still exits 0" || bad "retry: shape A exit $RC: $OUT"
echo "$OUT" | grep -q "NOTE: the claim push" \
    && bad "retry: retried although the ref had already landed: $OUT" \
    || ok "retry: does not retry when the ref already carries our commit"

# Control: neither attempt lands — the claim must still fail, and say why.
R9=$(make_repo push-never)
LEASE_TEST_STATE="$WORK/never-state"; rm -f "$LEASE_TEST_STATE"
shim_claim "$R9" 405 session-N never-lands
[ "$RC" != "0" ] && ok "retry control: a push that never lands still fails" \
    || bad "retry control: expected a non-zero exit, got $RC: $OUT"
echo "$OUT" | grep -q "could not push claim ref" \
    && ok "retry control: reports the push failure" \
    || bad "retry control: expected the push-failure message, got: $OUT"
git -C "$R9" ls-remote github refs/heads/claims/issue-405 | grep -q . \
    && bad "retry control: a ref exists although no push ever landed" \
    || ok "retry control: no ref is left behind"
unset LEASE_TEST_STATE

# ── the lease commit is built on the empty tree (#1624) ─────────────────────
echo ""
echo "=== issue-lease commit shape (empty tree) ==="

# The claim push must not carry the checkout's tree.  A parentless commit gives the
# client no commit boundary against which HEAD's tree is provably common, so building
# the lease commit on HEAD's tree shipped ~1056 objects / 13.6 MiB and the remote
# answered `error: RPC failed; HTTP 400` — the fault #1624 is about.  The empty tree
# makes the same push two objects.
EMPTY_TREE=$(git hash-object -t tree --stdin </dev/null)

R10=$(make_repo lease-tree)
# Enough entries that "ships the checkout's tree" is a visible difference, not a
# one-object rounding error.
for i in $(seq 1 15); do echo "f$i" > "$R10/file$i.txt"; done
git -C "$R10" add -A && git -C "$R10" commit -qm "filler"
git -C "$R10" push -q github HEAD:main

OUT=$(cd "$R10" && lease claim 500 session-tree 2>&1) || true
echo "$OUT" | grep -q "^OK" && ok "shape: the claim lands" || bad "shape: claim failed: $OUT"

TIP=$(git -C "$R10" ls-remote github refs/heads/claims/issue-500 | awk '{print $1}')
[ -n "$TIP" ] && ok "shape: the claim ref exists" || bad "shape: expected the claim ref"

TREE=$(git -C "$R10" cat-file -p "$TIP" 2>/dev/null | awk '/^tree /{print $2}')
[ "$TREE" = "$EMPTY_TREE" ] && ok "shape: the lease commit is built on the empty tree" \
    || bad "shape: lease commit tree is '${TREE:-none}', expected the empty tree $EMPTY_TREE"

# Count against HEAD, not `--all`: a successful push also writes the remote-tracking
# ref that points at TIP, so `--all` would exclude the very commit being measured.
SHIPPED=$(git -C "$R10" rev-list --objects "$TIP" --not HEAD | grep -c . || true)
[ "$SHIPPED" -le 2 ] && ok "shape: the claim ships the commit and the empty tree, not the checkout's tree ($SHIPPED objects)" \
    || bad "shape: the lease commit introduces $SHIPPED objects beyond HEAD"

OUT=$(cd "$R10" && lease status 500 2>&1)
echo "$OUT" | grep -q "session-tree" && ok "shape: the payload still reads back from the message" \
    || bad "shape: status did not read the lease back: $OUT"

# `git hash-object -t tree --stdin` blocks until EOF unless it is handed an empty
# input, so a claim must not inherit a live stdin.  A FIFO gives us a writer that
# outlives the claim, and the assertion is on the CLAIM's own elapsed time.
#
# #2019: the previous probe ran `( exec 0< <(sleep 30); CLAIM ) &` and then polled
# with `kill -0`.  That measured the probe, not the claim — the backgrounded subshell
# could not exit while `sleep` was still its stdin, so `wait` always took the full 30s
# and the PASS was produced by the scaffolding.  `true` in place of the claim cost the
# same 30.01s.  Here the writer is a separate process the claim never owns, and the
# claim runs in the foreground where its duration is directly observable.
R11=$(make_repo lease-stdin)
STDIN_FIFO="$WORK/stdin.fifo"
mkfifo "$STDIN_FIFO"
sleep 30 > "$STDIN_FIFO" 2>/dev/null &     # holds the write end open past the claim
STDIN_WRITER=$!
STDIN_START=$(date +%s)
OUT=$(cd "$R11" && lease claim 501 session-stdin < "$STDIN_FIFO" 2>&1)
STDIN_ELAPSED=$(( $(date +%s) - STDIN_START ))
kill "$STDIN_WRITER" 2>/dev/null || true
rm -f "$STDIN_FIFO"
echo "$OUT" | grep -q "^OK" \
    || bad "stdin: claim failed with a live stdin: $OUT"
# The writer lives 30s.  A claim that reads stdin cannot return before it, so anything
# at or past the bound is a block rather than a slow machine.
if [ "$STDIN_ELAPSED" -ge 25 ]; then
    bad "stdin: the claim took ${STDIN_ELAPSED}s while a 30s writer held stdin open — it read stdin"
else
    ok "stdin: the claim returned in ${STDIN_ELAPSED}s with stdin held open for 30s (it did not read stdin)"
fi

# ── the remote the lease is arbitrated against (#2119) ─────────────────────
echo ""
echo "=== issue-lease reads and pushes against --remote (#2119) ==="

# The lease ref is per-remote: one remote holds it, another does not.  Every
# command used to read `github` no matter which remote it was arbitrating, so
# `--remote` was a switch for the *push* and never for the *read* — the command
# arbitrated against one remote while consulting another.
R12=$(make_repo remote-split)
# A second bare remote, wired up under its own name.
git init --bare -q "$WORK/side.git" 2>/dev/null
git -C "$R12" remote add side "$WORK/side.git"

OUT=$(cd "$R12" && lease claim 600 session-on-github 2>&1)
echo "$OUT" | grep -q "^OK" && ok "remote: the claim lands on the default remote" \
    || bad "remote: claim failed: $OUT"

# The same issue, read and written against the *other* remote.  It has no lease,
# so a correct read says unclaimed — and a claim there must succeed, which is
# impossible if the arbitration is really looking at `github`.
OUT=$(cd "$R12" && lease status 600 --remote side 2>&1)
echo "$OUT" | grep -q "unclaimed" && ok "remote: status --remote side reads *side*, not github" \
    || bad "remote: expected 'unclaimed' from side, got: $OUT"
OUT=$(cd "$R12" && lease status 600 2>&1)
echo "$OUT" | grep -q "session-on-github" && ok "remote: the default remote still reports its own lease" \
    || bad "remote: expected the github-side lease, got: $OUT"

# The disagreement that matters: claim the SAME issue on both remotes.  With the
# read and the push on the same remote both must succeed, one lease per remote;
# with the old hardcoded read the second claim would be rejected by a lease that
# lives on a remote it is not even pushing to.
OUT=$(cd "$R12" && lease claim 601 session-side --remote side 2>&1)
echo "$OUT" | grep -q "^OK" && ok "remote: a claim on the second remote succeeds" \
    || bad "remote: claim on side failed: $OUT"
OUT=$(cd "$R12" && lease status 601 2>&1)
echo "$OUT" | grep -q "unclaimed" && ok "remote: the other remote reads unclaimed for the same issue" \
    || bad "remote: the other remote saw the side lease: $OUT"
OUT=$(cd "$R12" && lease status 601 --remote side 2>&1)
echo "$OUT" | grep -q "session-side" && ok "remote: side reports its own holder for the same issue" \
    || bad "remote: side did not report its holder: $OUT"

# A lease on `side` does not block a claim against `github`, and vice versa —
# the arbitration is per-remote, which is what makes `--remote` mean anything.
OUT=$(cd "$R12" && lease claim 601 session-on-github 2>&1)
echo "$OUT" | grep -q "^OK" && ok "remote: a lease on side does not block the same issue on github" \
    || bad "remote: cross-remote arbitration leaked: $OUT"

# Issue 600 is leased on `github` by session-on-github.  Claiming it against
# `side` must succeed: the lease it would collide with lives on the remote it is
# not pushing to.  Before the fix this was rejected by the read, which consulted
# `github` while arbitrating `side`.
OUT=$(cd "$R12" && lease claim 600 session-against-side --remote side 2>&1) || true
echo "$OUT" | grep -q "^OK" && ok "remote: a github lease does not block a claim against side" \
    || bad "remote: a github lease blocked a side claim (read/push mismatch): $OUT"
OUT=$(cd "$R12" && lease status 600 --remote side 2>&1)
echo "$OUT" | grep -q "session-against-side" \
    && ok "remote: side now holds its own lease for the issue github also leases" \
    || bad "remote: side did not take its own lease: $OUT"

# ...and the converse: with both remotes holding a lease for 600, a claim against
# `side` is now genuinely blocked *by side's own lease*.  The rejection must come
# from the remote being pushed to, which is what makes the block mean anything.
OUT=$(cd "$R12" && lease claim 600 session-third --remote side 2>&1) || true
echo "$OUT" | grep -q "session-against-side" \
    && ok "remote: side's own lease is what blocks the next side claim" \
    || bad "remote: the block did not come from the remote being arbitrated: $OUT"

# ── a read failure is not "unclaimed" (#2119) ───────────────────────────────
echo ""
echo "=== issue-lease read failure fails closed (#2119) ==="

# A remote that cannot be reached: the ref cannot be read, so the lease's state
# is unknown.  Reporting that as "unclaimed" (exit 0) is the fail-open bug — a
# caller that trusts the exit code would start duplicate work on an issue another
# session holds.
DEAD="$WORK/not-a-remote.git"
mkdir -p "$DEAD"          # a directory that is not a repository

# Every command must exit non-zero and must not print "unclaimed".
read_fail_case() { # <label> <expected-extra-pattern> <args...>
    local label="$1" pattern="$2"; shift 2
    local out="" rc=0
    out=$(cd "$R13" && lease "$@" --remote deadremote 2>&1) || rc=$?
    if [ "$rc" = "0" ]; then
        bad "$label: expected a non-zero exit, got 0: $out"; return
    fi
    ok "$label: exits non-zero ($rc)"
    if echo "$out" | grep -q "unclaimed"; then
        bad "$label: reported 'unclaimed' for an unreadable ref: $out"
    else
        ok "$label: does not report 'unclaimed'"
    fi
    echo "$out" | grep -q "cannot read lease" \
        && ok "$label: names the failed read" \
        || bad "$label: does not say the read failed: $out"
    echo "$out" | grep -q "deadremote" \
        && ok "$label: names the remote it could not read" \
        || bad "$label: does not name the remote: $out"
    echo "$out" | grep -q "$pattern" \
        && ok "$label: keeps its usual $pattern wording for the read" \
        || bad "$label: expected $pattern in the failure message: $out"
}

R13=$(make_repo read-fail)
git -C "$R13" remote add deadremote "$DEAD"

read_fail_case "status"   "cannot read lease" status 700
read_fail_case "claim"    "cannot read lease" claim 700 session-x
read_fail_case "renew"    "cannot read lease" renew 700 session-x
read_fail_case "release"  "cannot read lease" release 700 session-x

# An *unknown remote name* must not be quietly replaced by another one.  The
# test repo has only `github` (origin was renamed away), so before this was fixed
# a typo'd `--remote` fell back to `origin` — which does not exist — and so to a
# read failure; it read as "handled" for the wrong reason.  Now the name itself
# is rejected, with git's own words.
OUT=""; RC=0
OUT=$(cd "$R13" && lease status 701 --remote no-such-remote 2>&1) || RC=$?
[ "$RC" != "0" ] && ok "unknown remote: exits non-zero ($RC)" \
    || bad "unknown remote: expected a non-zero exit, got 0: $OUT"
echo "$OUT" | grep -q "unclaimed" \
    && bad "unknown remote: reported 'unclaimed': $OUT" \
    || ok "unknown remote: does not report 'unclaimed'"
echo "$OUT" | grep -q "no-such-remote" \
    && ok "unknown remote: names the remote the caller asked for" \
    || bad "unknown remote: does not name the requested remote: $OUT"

# Every command must reject the name, not just `status` — a claim must never
# land on a remote the caller did not name.
for CMD in "claim 702 s" "renew 702 s" "release 702 s" "status 702"; do
    RC=0
    OUT=$(cd "$R13" && lease $CMD --remote no-such-remote 2>&1) || RC=$?
    [ "$RC" != "0" ] && ok "unknown remote ($CMD): exits non-zero ($RC)" \
        || bad "unknown remote ($CMD): expected a non-zero exit, got 0: $OUT"
done

# A remote that exists but has no URL is the same class: configured, unusable.
git -C "$R13" remote add url-less ""
RC=0
OUT=$(cd "$R13" && lease status 703 --remote url-less 2>&1) || RC=$?
[ "$RC" != "0" ] && ok "URL-less remote: exits non-zero ($RC)" \
    || bad "URL-less remote: expected a non-zero exit, got 0: $OUT"
echo "$OUT" | grep -q "unclaimed" \
    && bad "URL-less remote: reported 'unclaimed': $OUT" \
    || ok "URL-less remote: does not report 'unclaimed'"

# The fail-closed read must not have pushed anything: an unreadable remote is not
# a place a claim can be created.
[ -z "$(git -C "$R13" ls-remote "$DEAD" refs/heads/claims/issue-700 2>/dev/null || true)" ] \
    && ok "read failure: nothing was pushed to the unreadable remote" \
    || bad "read failure: a claim ref appeared on the unreadable remote"

# ── the CAS still yields exactly one winner (#2119) ─────────────────────────
# The refactor moved the reads around; the property that matters is unchanged —
# two sessions racing the same issue on the same remote: exactly one wins.  Run
# it several times, since the race window is narrow.
echo ""
echo "=== issue-lease CAS survives the remote threading (#2119) ==="

R14=$(make_repo cas-repeat)
winners=0; losers=0; races=0
for round in 1 2 3 4 5; do
    case_race_a=$((700 + round))
    race_claim() {
        local session="$1" rc=0
        (cd "$R14" && lease claim "$2" "$session" >/dev/null 2>&1) || rc=$?
        echo "$rc"
    }
    race_claim race-A "$case_race_a" > "$WORK/rc-a" &
    PIDA=$!
    race_claim race-B "$case_race_a" > "$WORK/rc-b" &
    PIDB=$!
    wait $PIDA $PIDB || true
    CA=$(cat "$WORK/rc-a"); CB=$(cat "$WORK/rc-b")
    # Exactly one winner means exactly one 0 and exactly one 1.  Exit 2 (error)
    # would be a regression too: it means the race produced a verdict we could not
    # read back.
    if { [ "$CA" = "0" ] && [ "$CB" = "1" ]; } || { [ "$CA" = "1" ] && [ "$CB" = "0" ]; }; then
        winners=$((winners+1))
    elif [ "$CA" = "2" ] || [ "$CB" = "2" ]; then
        races=$((races+1))
    else
        losers=$((losers+1))
    fi
done
[ "$winners" = "5" ] && ok "CAS: 5/5 concurrent rounds produced exactly one winner" \
    || bad "CAS: expected 5 clean rounds, got $winners winners / $races unreadable / $losers other"
echo "$OUT" | grep -q "" # no-op, keeps shellcheck quiet about OUT

# The ref must carry exactly one session after each round, and the loser must
# not have overwritten it.
LAST="$((700 + 5))"
OUT=$(cd "$R14" && lease status "$LAST" 2>&1)
echo "$OUT" | grep -q "race-A\|race-B" && ok "CAS: the surviving ref names one of the racers" \
    || bad "CAS: cannot read the winner back: $OUT"
TIPS=$(git -C "$R14" ls-remote github "refs/heads/claims/issue-$LAST" | wc -l | tr -d ' ')
[ "$TIPS" = "1" ] && ok "CAS: the claim ref exists exactly once at the end" \
    || bad "CAS: expected one ref for the final issue, got $TIPS"

# ── a stalled step is capped, named, and never waited on (#2639) ────────────
echo ""
echo "=== issue-lease step cap (#2639) ==="

# A `git` that never answers `ls-remote` is the shape of the reported hang: the
# command is alive, burning no CPU, holding the caller's pipe. Before the cap the
# claim waited on it for ever, which is how a *check* could stall a phase instead
# of failing it. `sleep 120` is far longer than either cap, so returning at all is
# the assertion.
STALL="$WORK/stall"
mkdir -p "$STALL"
{
    printf '#!/usr/bin/env bash\n'
    printf 'case " $* " in *" ls-remote "*) sleep 120 ;; esac\n'
    printf 'exec %q "$@"\n' "$REAL_GIT"
} > "$STALL/git"
chmod +x "$STALL/git"

R15=$(make_repo step-cap-stall)
CAP_START=$(date +%s)
RC=0
OUT=$(cd "$R15" && PATH="$STALL:$PATH" ISSUE_LEASE_STEP_TIMEOUT=2 \
          lease claim 900 session-stall 2>&1) || RC=$?
CAP_ELAPSED=$(( $(date +%s) - CAP_START ))

[ "$RC" = "2" ] && ok "cap: a stalled git read exits 2 (could-not-audit), not 0 or 1" \
    || bad "cap: expected exit 2 from a stalled read, got $RC: $OUT"
echo "$OUT" | grep -q "did not finish within 2s" \
    && ok "cap: the failure names the deadline it passed" \
    || bad "cap: the failure does not name the deadline: $OUT"
echo "$OUT" | grep -q "ls-remote" \
    && ok "cap: the failure names the step (git ls-remote)" \
    || bad "cap: the failure does not name the step: $OUT"
echo "$OUT" | grep -qi "NOT arbitrated" \
    && ok "cap: it says the lease was not arbitrated" \
    || bad "cap: it does not say the lease was not arbitrated: $OUT"
[ "$CAP_ELAPSED" -lt 15 ] \
    && ok "cap: the claim returned in ${CAP_ELAPSED}s under a 2s step cap" \
    || bad "cap: the claim took ${CAP_ELAPSED}s against a 2s step cap — it waited"

# The #1990 reachability probe shells out to `gh`. A stalled probe must not fail a
# claim — that gate is fail-open by design — but it must stop waiting for it, and
# the NOTE has to say which step it gave up on.
GHSTALL="$WORK/ghstall"
mkdir -p "$GHSTALL"
printf '#!/usr/bin/env bash\nsleep 120\n' > "$GHSTALL/gh"
chmod +x "$GHSTALL/gh"
R16=$(make_repo step-cap-gh)
CAP_START=$(date +%s)
RC=0
OUT=$(cd "$R16" && PATH="$GHSTALL:$PATH" ISSUE_LEASE_STEP_TIMEOUT=2 \
          lease claim 901 session-gh-stall 2>&1) || RC=$?
CAP_ELAPSED=$(( $(date +%s) - CAP_START ))
[ "$RC" = "0" ] && ok "cap: a stalled reachability probe still grants the lease (fail open)" \
    || bad "cap: a stalled gh probe blocked the claim (exit $RC): $OUT"
echo "$OUT" | grep -q "^OK" && ok "cap: the grant still lands after the stalled probe" \
    || bad "cap: no grant after the stalled probe: $OUT"
echo "$OUT" | grep -q "did not finish within 2s" \
    && ok "cap: the NOTE names the stalled gh step" \
    || bad "cap: the NOTE does not name the stalled step: $OUT"
[ "$CAP_ELAPSED" -lt 15 ] \
    && ok "cap: the claim returned in ${CAP_ELAPSED}s with a stalled gh" \
    || bad "cap: the claim took ${CAP_ELAPSED}s with a stalled gh — it waited"

# And the harness cap holds on its own: even with the tool's cap set far above it,
# the test kills the hang at its own bound and names the command. This is the layer
# that protects a hand-run of this file; the phase pool is a third, at 600 s.
RC=0
OUT=$(cd "$R15" && PATH="$STALL:$PATH" ISSUE_LEASE_STEP_TIMEOUT=60 LEASE_MAX_SECS=3 \
          lease claim 902 session-outer-cap 2>&1) || RC=$?
[ "$RC" = "124" ] \
    && ok "harness: a hang the tool's own cap would allow is killed at the test's cap (124)" \
    || bad "harness: expected the test's own cap to return 124, got $RC: $OUT"
echo "$OUT" | grep -q "exceeded, killed process group" \
    && ok "harness: the cap says it killed the process group, and names the command" \
    || bad "harness: the cap did not report the kill: $OUT"
echo "$OUT" | grep -q "ls-remote\|issue-lease.sh" \
    && ok "harness: the killed command is visible in the failure" \
    || bad "harness: the failure does not name what was killed: $OUT"

# ── summary ────────────────────────────────────────────────────────────────
echo ""
echo "=== $tests tests: $pass passed, $fail failed ==="
[ "$fail" -eq 0 ] && exit 0 || exit 1
