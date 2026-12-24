#!/bin/bash
# prune-ci-storage.sh — delete Actions artifacts and caches that no live ref can use
# Usage: bash scripts/workflow/prune-ci-storage.sh [--older-than-days N] [--repo OWNER/NAME]
#        [--apply] [--artifacts-only | --caches-only] [--selftest]
#
# Dry run by default. Actions artifacts AND caches share one storage allowance (500 MB on the free
# plan), so a tool that walks only one pool cannot get an account under the cap: #1498 pruned 1.5 GB
# of artifacts and uploads kept failing because 313 MB of caches sat on top of it. Artifacts are
# selected by age (default 3 days, matching the workflow's retention-days); caches by reachability —
# an entry on a ref no workflow will run again is unrestorable. For `refs/pull/<n>/merge` that means
# the PR is closed or merged (git deletes the merge ref on merge: `git ls-remote <remote>
# 'refs/pull/<n>/*'` shows `head` alone), and for `refs/heads/<b>` it means the branch is gone.
# `refs/heads/main` and open PRs are never selected, so nothing that a live build can restore is
# touched.

set -uo pipefail

REPO="${PSP_LATRO_REPO:-scotthawes/PSP-latro}"
DAYS=3
APPLY=0
POOLS=both
SELFTEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --apply) APPLY=1 ;;
        --older-than-days)
            DAYS="${2:?--older-than-days needs a number}"
            shift
            ;;
        --repo)
            REPO="${2:?--repo needs owner/name}"
            shift
            ;;
        --artifacts-only) POOLS=artifacts ;;
        --caches-only) POOLS=caches ;;
        --selftest) SELFTEST=1 ;;
        -h|--help)
            sed -n '2p' "$0"
            exit 0
            ;;
        *)
            echo "prune-ci-storage: unknown argument '$1'" >&2
            exit 2
            ;;
    esac
    shift
done

# ── cache-ref reachability ────────────────────────────────────────────────────
# $1 ref, $2 file of open PR numbers, $3 file of branch names.
# Returns 0 when the entry is dead (select it), 1 when it must be kept.
cache_ref_is_dead() {
    local ref="$1" prs="$2" brs="$3" n
    case "$ref" in
        refs/pull/*/merge)
            n="${ref#refs/pull/}"
            n="${n%%/*}"
            grep -qx "$n" "$prs" || return 0
            return 1
            ;;
        refs/heads/*)
            grep -qxF "${ref#refs/heads/}" "$brs" || return 0
            return 1
            ;;
    esac
    return 1 # unknown ref shape: keep it
}

if [ "$SELFTEST" = "1" ]; then
    prs=$(mktemp)
    brs=$(mktemp)
    printf '9999\n' > "$prs"
    printf 'main\nlive-branch\n' > "$brs"
    fails=0
    check() { # <expected rc> <ref> <label>
        local got
        if cache_ref_is_dead "$2" "$prs" "$brs"; then got=0; else got=1; fi
        if [ "$got" = "$1" ]; then
            printf '  ok   %s\n' "$3"
        else
            printf '  FAIL %s (want %s, got %s)\n' "$3" "$1" "$got"
            fails=$((fails + 1))
        fi
    }
    echo "=== prune-ci-storage selftest: cache-ref reachability ==="
    check 0 "refs/pull/1380/merge" "merged PR's merge ref -> dead"
    check 1 "refs/pull/9999/merge" "open PR's merge ref -> kept"
    check 0 "refs/heads/deleted-branch" "branch that no longer exists -> dead"
    check 1 "refs/heads/main" "main -> kept"
    check 1 "refs/heads/live-branch" "live branch -> kept"
    check 1 "refs/tags/v1" "unknown ref shape -> kept"
    rm -f "$prs" "$brs"
    if [ "$fails" -eq 0 ]; then
        echo "  ✅ selftest passed"
        exit 0
    fi
    echo "  ❌ selftest failed"
    exit 1
fi

# Artifact cutoff in UTC, portable across GNU date (CI/Linux) and BSD date (macOS).
if cutoff=$(date -u -d "${DAYS} days ago" +%Y-%m-%dT%H:%M:%SZ 2>/dev/null); then
    :
else
    cutoff=$(date -u -v-"${DAYS}"d +%Y-%m-%dT%H:%M:%SZ)
fi

echo "repository: $REPO"
if [ "$APPLY" -eq 1 ]; then
    echo "mode: APPLY"
else
    echo "mode: DRY RUN (pass --apply to delete)"
fi

a_count=0
a_bytes=0
c_count=0
c_bytes=0

if [ "$POOLS" != "caches" ]; then
    echo "artifacts older than: $cutoff"
    while read -r id created size _name; do
        [ -n "${id:-}" ] || continue
        [ "$created" \< "$cutoff" ] || continue
        a_count=$((a_count + 1))
        a_bytes=$((a_bytes + size))
        if [ "$APPLY" -eq 1 ]; then
            gh api -X DELETE "/repos/$REPO/actions/artifacts/$id" > /dev/null
        fi
    done < <(gh api --paginate "/repos/$REPO/actions/artifacts?per_page=100" \
        -q '.artifacts[] | "\(.id) \(.created_at) \(.size_in_bytes) \(.name)"')
fi

if [ "$POOLS" != "artifacts" ]; then
    prs=$(mktemp)
    brs=$(mktemp)
    gh pr list --repo "$REPO" --state open --limit 1000 --json number -q '.[].number' > "$prs"
    gh api --paginate "/repos/$REPO/branches?per_page=100" -q '.[].name' > "$brs"
    echo "caches on refs no workflow can run again ($(wc -l < "$prs" | tr -d ' ') open PR(s), $(wc -l < "$brs" | tr -d ' ') branch(es) considered live)"
    while read -r id size ref; do
        [ -n "${id:-}" ] || continue
        cache_ref_is_dead "$ref" "$prs" "$brs" || continue
        c_count=$((c_count + 1))
        c_bytes=$((c_bytes + size))
        printf '  %s  %s\n' "$ref" "$(awk -v b="$size" 'BEGIN { printf "%.1f MB", b / 1048576 }')"
        if [ "$APPLY" -eq 1 ]; then
            gh api -X DELETE "/repos/$REPO/actions/caches/$id" > /dev/null
        fi
    done < <(gh api --paginate "/repos/$REPO/actions/caches?per_page=100" \
        -q '.actions_caches[] | "\(.id) \(.size_in_bytes) \(.ref)"')
    rm -f "$prs" "$brs"
fi

printf 'artifacts: %d selected, %s\n' "$a_count" "$(awk -v b="$a_bytes" 'BEGIN { printf "%.1f MB", b / 1048576 }')"
printf 'caches:    %d selected, %s\n' "$c_count" "$(awk -v b="$c_bytes" 'BEGIN { printf "%.1f MB", b / 1048576 }')"
if [ "$APPLY" -eq 1 ]; then
    echo "deleted the above."
else
    echo "nothing deleted (dry run)."
fi
