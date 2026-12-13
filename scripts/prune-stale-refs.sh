#!/usr/bin/env bash
#
# prune-stale-refs.sh — delete refs whose work is already on main, by compare-and-swap.
#
# WHY THIS EXISTS (#2433, #2452, #2622)
# The #2433 survey found 61 patch-identical or stale-tip branches that are safe to
# drop, and the #2622 rehearsal found the four ways a delete batch goes wrong:
#
#   * a plain `update-ref -d` deleted a claim that landed in the window (the CAS is
#     the only thing that refuses it);
#   * a lease rejection says `stale info` and nothing else — absent and moved look
#     identical, so the operator learns *that* it refused, never why;
#   * `--dry-run` of a plain delete prints `- [deleted]` and exits 0 even for a ref
#     that never existed — it reviews the decision set, it is not a preflight;
#   * a batch of branches each safe alone can be unsafe together, because two of
#     them may be the last two refs for one cited sha (#2452). The set is the unit.
#
# So this script does five things, in this order, and nothing else:
#
#   1. reads the audit set (`<ref> <sha>` per line) and one `ls-remote`;
#   2. re-fetches every live ref to the audited tip and refuses any whose tip moved
#      (printing the new commit's payload, because the wire message will not);
#   3. holds every `claims/` ref whose lease expired less than two TTLs ago;
#   4. refreshes the remote's branch tracking refs, runs
#      scripts/check-citation-guard.sh on the WHOLE remaining delete set, and
#      refuses if it objects;
#   5. prints the set (dry-run, the default) or deletes it with
#      `git push --force-with-lease=<ref>:<sha> <remote> :<ref>`.
#
# What it will never do: a plain delete. The lease is the safety property.
#
# The guard's survivor set is the local clone's refs, so the script does a
# `fetch --prune` of the remote's branches before asking it. That makes the
# guard's view of *branches* the remote's, not the last fetch's; tags, local
# branches and other remotes' refs are still as this clone holds them, and the
# run says so.
#
# Usage:
#   prune-stale-refs.sh --audit-set FILE [--apply] [options]
#
#   --audit-set FILE   lines of `<ref> <sha>`; blank lines and `#` comments ignored.
#                      <ref> may be `refs/heads/x`, `<remote>/x`, or `x` (a branch);
#                      other ref namespaces must be full refnames. <sha> may be an
#                      abbreviation of the live tip (the audit tables print 8 chars);
#                      it is expanded only when it matches that tip.
#   --apply            delete. Without it the run is a dry-run: it deletes nothing,
#                      though it does fetch to read the audited payloads (updating
#                      refs/remotes/<remote>/* locally, never a remote ref).
#   --remote NAME      remote to delete from (default: origin).
#   --repo DIR         repository to read and fetch into (default: this checkout).
#   --base REF         baseline passed to the citation guard (default: guard's own).
#   --as-of ISO|EPOCH  evaluate lease grace at this instant (default: now).
#   --backend push|update-ref
#                      `push` is the shipped path. `update-ref` is the rehearsal
#                      backend: it applies the same old-value transaction directly
#                      on --delete-repo, for a throwaway clone where `git push
#                      --force*` is denied. It is not for origin.
#   --delete-repo DIR  the bare repository the update-ref backend acts on.
#
# Output: stdout carries only the delete set, as `<ref> <sha>` — the lines in a
# dry-run, the deleted refs in an apply. Every verdict (ABSENT, HELD, REFUSED,
# UNAUDITABLE, the guard's answer and the summary) goes to stderr, so the set can
# be piped without the commentary.
#
# Exit codes — fail closed:
#   0  clean: nothing was refused and nothing could not be audited. A dry-run with
#      a pending set still exits 0 (the work is printed); an apply exits 0 when the
#      run completed. Absent refs and held leases are normal, not failures.
#   1  REFUSED: a tip moved, a claims lease is too young, or the citation guard
#      objects. The ref and the reason are named; nothing further was deleted.
#   2  COULD NOT AUDIT: bad input, ls-remote/fetch failure, an unreadable lease
#      payload, a guard that could not judge, or a delete whose outcome cannot be
#      re-read. Before the apply loop this stops the run with nothing deleted;
#      inside it the affected ref is named as UNKNOWN (not absent) and the rest of
#      the set is still attempted, because each delete is its own CAS.
#
# Read-only until the one push per ref; the audit, the fetch, the grace check and
# the guard all run before it.

set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

REMOTE=origin
WORK="$(git rev-parse --show-toplevel 2>/dev/null || pwd)"
AUDIT_SET=""
MODE=dry-run
BACKEND=push
DELETE_REPO=""
BASE=""
AS_OF=""
TTL=21600          # scripts/lib/issue_lease.py DEFAULT_TTL_SECS
GRACE=$((2 * TTL)) # two TTLs, as #2622 specifies

usage() {
  awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"
}

die_usage() { echo "prune-stale-refs: $*" >&2; echo "try --help" >&2; exit 2; }
could_not() { echo "prune-stale-refs: COULD NOT AUDIT: $*" >&2; exit 2; }
refuse()    { echo "prune-stale-refs: REFUSED: $*" >&2; exit 1; }

while [ $# -gt 0 ]; do
  case "$1" in
    --audit-set)   AUDIT_SET="${2:-}"; [ -n "$AUDIT_SET" ] || die_usage "--audit-set needs a file"; shift 2 ;;
    --apply)       MODE=apply; shift ;;
    --remote)      REMOTE="${2:-}"; [ -n "$REMOTE" ] || die_usage "--remote needs a name"; shift 2 ;;
    --repo)        WORK="${2:-}"; [ -n "$WORK" ] || die_usage "--repo needs a directory"; shift 2 ;;
    --base)        BASE="${2:-}"; shift 2 ;;
    --as-of)       AS_OF="${2:-}"; shift 2 ;;
    --backend)     BACKEND="${2:-}"; shift 2 ;;
    --delete-repo) DELETE_REPO="${2:-}"; shift 2 ;;
    -h|--help)     usage; exit 0 ;;
    *)             die_usage "unknown argument: $1" ;;
  esac
done

[ -n "$AUDIT_SET" ] || die_usage "--audit-set is required"
[ -r "$AUDIT_SET" ] || die_usage "cannot read $AUDIT_SET"
case "$BACKEND" in push|update-ref) ;; *) die_usage "bad --backend: $BACKEND" ;; esac
if [ "$BACKEND" = update-ref ] && [ -z "$DELETE_REPO" ]; then
  die_usage "--backend update-ref needs --delete-repo (the throwaway bare clone)"
fi

command -v python3 >/dev/null 2>&1 || could_not "python3 is required to compare lease timestamps"
git -C "$WORK" rev-parse --git-dir >/dev/null 2>&1 || could_not "not inside a git repository: $WORK"

iso() {
  python3 -c 'import datetime,sys; print(datetime.datetime.fromtimestamp(int(sys.argv[1]), datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"))' "$1" 2>/dev/null
}

to_epoch() {
  python3 -c 'import datetime,sys
try:
    print(int(datetime.datetime.strptime(sys.argv[1], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=datetime.timezone.utc).timestamp()))
except Exception:
    pass' "$1" 2>/dev/null
}

if [ -n "$AS_OF" ]; then
  case "$AS_OF" in
    *[!0-9]*) AS_OF_EPOCH="$(to_epoch "$AS_OF")"
              [ -n "$AS_OF_EPOCH" ] || could_not "--as-of is not YYYY-MM-DDTHH:MM:SSZ: $AS_OF" ;;
    *)        AS_OF_EPOCH="$AS_OF" ;;
  esac
else
  AS_OF_EPOCH="$(date -u +%s)"
fi

normalize_ref() {
  case "$1" in
    "refs/remotes/$REMOTE/"*) printf 'refs/heads/%s\n' "${1#refs/remotes/"$REMOTE"/}" ;;
    refs/*)                   printf '%s\n' "$1" ;;
    "$REMOTE"/*)              printf 'refs/heads/%s\n' "${1#"$REMOTE"/}" ;;
    *)                        printf 'refs/heads/%s\n' "$1" ;;
  esac
}

is_claim_ref() { case "$1" in refs/heads/claims/*) return 0 ;; esac; return 1; }

# ── read the audit set ───────────────────────────────────────────────────────

REF=(); SHA=(); AUD=(); DEST=()
lineno=0
while IFS= read -r line || [ -n "$line" ]; do
  lineno=$((lineno + 1))
  line="${line%%#*}"
  line="$(printf '%s' "$line" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')"
  [ -n "$line" ] || continue

  ref_in="${line%%[[:space:]]*}"
  rest="${line#"$ref_in"}"
  sha="${rest#"${rest%%[![:space:]]*}"}"
  sha="${sha%%[[:space:]]*}"
  extra="${sha:+${rest#*"$sha"}}"
  extra="$(printf '%s' "$extra" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')"
  [ -z "$extra" ] || could_not "audit-set line $lineno has more than two fields: $line"

  [ -n "$ref_in" ] || could_not "audit-set line $lineno names no ref"
  [ -n "$sha" ] || could_not "audit-set line $lineno has no sha"
  case "$sha" in *[!0-9a-f]*) could_not "audit-set line $lineno: '$sha' is not a lowercase hex sha" ;; esac
  [ "${#sha}" -ge 7 ] && [ "${#sha}" -le 40 ] \
    || could_not "audit-set line $lineno: '$sha' is not 7-40 hex characters"

  ref="$(normalize_ref "$ref_in")"
  i=${#REF[@]}
  j=0
  while [ "$j" -lt "$i" ]; do
    [ "${REF[$j]}" != "$ref" ] || could_not "audit-set names $ref twice (lines are not allowed to overlap)"
    j=$((j + 1))
  done
  REF+=("$ref"); SHA+=("$sha"); AUD+=(""); DEST+=("")
done < "$AUDIT_SET"

[ "${#REF[@]}" -gt 0 ] || { echo "summary: audit set is empty; nothing to do" >&2; exit 0; }

if [ "$BACKEND" = update-ref ]; then
  git -C "$DELETE_REPO" rev-parse --git-dir >/dev/null 2>&1 \
    || could_not "not a git repository: $DELETE_REPO"
  echo "prune-stale-refs: rehearsal backend, update-ref on $DELETE_REPO (no network write)" >&2
fi

echo "prune-stale-refs: $MODE, remote=$REMOTE, as-of=$(iso "$AS_OF_EPOCH") (grace=${GRACE}s)" >&2

# ── one read of the true remote state ────────────────────────────────────────

LIVE="$(git -C "$WORK" ls-remote --refs "$REMOTE")" \
  || could_not "git ls-remote $REMOTE failed; nothing was judged"
echo "prune-stale-refs: ls-remote $REMOTE read ${#REF[@]} audited ref(s)" >&2

ABSENT=(); PRESENT=()
for ((i = 0; i < ${#REF[@]}; i++)); do
  live="$(printf '%s\n' "$LIVE" | awk -v r="${REF[$i]}" '$2 == r { print $1; exit }')"
  if [ -z "$live" ]; then
    ABSENT+=("$i")
    echo "ABSENT   ${REF[$i]}  (already gone; audit sha was ${SHA[$i]:0:12}) -- not attempted" >&2
    continue
  fi
  if [ "${#SHA[$i]}" -lt 40 ]; then
    case "$live" in
      # An abbreviation is only expanded when it matches the live tip. On a
      # mismatch the short sha stays as the expectation, so the fetched tip can
      # never equal it and the ref is refused like any other moved tip.
      "${SHA[$i]}"*) AUD[$i]="$live" ;;
      *)             AUD[$i]="${SHA[$i]}" ;;
    esac
  else
    AUD[$i]="${SHA[$i]}"
  fi
  case "${REF[$i]}" in
    refs/heads/*)
      DEST[$i]="refs/remotes/$REMOTE/${REF[$i]#refs/heads/}"
      ;;
    *)
      DEST[$i]="refs/prune/audit/$i"
      ;;
  esac
  PRESENT+=("$i")
done

if [ "${#PRESENT[@]}" -eq 0 ]; then
  echo "summary: would_delete=0 held=0 absent=${#ABSENT[@]} refused=0 unauditable=0  (nothing left to do)" >&2
  exit 0
fi

# ── re-audit: fetch every live ref, then judge the tip that was actually read ─
#
# One fetch, so the payload and the guard both read the same tip. A ref that moved
# between ls-remote and here is refused on its new tip — the CAS would also catch
# it, but only with `stale info`, which says nothing about why.

specs=()
for idx in "${PRESENT[@]}"; do
  specs+=("+${REF[$idx]}:${DEST[$idx]}")
done
git -C "$WORK" fetch --no-tags -q "$REMOTE" "${specs[@]}" \
  || could_not "fetching the audited refs from $REMOTE failed; nothing was judged"

cleanup_audit_refs() {
  local k
  for k in "${PRESENT[@]}"; do
    case "${DEST[$k]}" in
      refs/prune/audit/*) git -C "$WORK" update-ref -d "${DEST[$k]}" 2>/dev/null || true ;;
    esac
  done
}
trap cleanup_audit_refs EXIT

REFUSED=(); HELD=(); UNAUD=(); DEL=()

for idx in "${PRESENT[@]}"; do
  ref="${REF[$idx]}"
  # Compare the ref's own object id (a tag object for an annotated tag, a commit
  # for a branch) — that is what the lease and the delete act on.
  raw="$(git -C "$WORK" rev-parse --verify --quiet "${DEST[$idx]}" 2>/dev/null)" \
    || { UNAUD+=("$idx"); echo "UNAUDITABLE $ref  (fetched ref cannot be read)" >&2; continue; }
  tip="$(git -C "$WORK" rev-parse --verify --quiet "${raw}^{commit}" 2>/dev/null)" \
    || { UNAUD+=("$idx"); echo "UNAUDITABLE $ref  (fetched ref does not peel to a commit)" >&2; continue; }

  commit_obj="$(git -C "$WORK" cat-file commit "$tip" 2>/dev/null)" \
    || { UNAUD+=("$idx"); echo "UNAUDITABLE $ref  (cannot read commit $tip)" >&2; continue; }

  if [ "$raw" != "${AUD[$idx]}" ]; then
    subject="$(git -C "$WORK" log -1 --format='%s' "$tip" 2>/dev/null)"
    lease_line="$(printf '%s\n' "$commit_obj" | grep -m1 '^issue-lease ' || true)"
    echo "REFUSED  $ref  (tip moved since the audit: audited ${AUD[$idx]:0:12}, now ${raw:0:12})" >&2
    echo "  new tip: ${subject:-<no subject>}" >&2
    if [ -n "$lease_line" ]; then
      echo "  new payload: $lease_line" >&2
    else
      echo "  new payload: none (not a lease commit)" >&2
    fi
    REFUSED+=("$idx")
    continue
  fi

  # The grace period is a claims-only rule. A claims ref is eligible only when its
  # own payload expired MORE than two TTLs ago; a claim that landed in the window
  # has an old-looking sha and a fresh payload, and this is what holds it.
  if is_claim_ref "$ref"; then
    expires="$(printf '%s\n' "$commit_obj" | sed -n 's/.*"expires_at":"\([^"]*\)".*/\1/p' | head -1)"
    if [ -z "$expires" ]; then
      UNAUD+=("$idx")
      echo "UNAUDITABLE $ref  (claims ref, but tip $tip carries no expires_at payload)" >&2
      continue
    fi
    exp_epoch="$(to_epoch "$expires")"
    if [ -z "$exp_epoch" ]; then
      UNAUD+=("$idx")
      echo "UNAUDITABLE $ref  (unparseable expires_at '$expires')" >&2
      continue
    fi
    eligible_at=$((exp_epoch + GRACE))
    if [ "$AS_OF_EPOCH" -le "$eligible_at" ]; then
      HELD+=("$idx")
      echo "HELD     $ref  (expires $expires, eligible $(iso "$eligible_at"))" >&2
      continue
    fi
  fi

  DEL+=("$idx")
done

if [ "${#UNAUD[@]}" -gt 0 ]; then
  echo "summary: would_delete=0 held=${#HELD[@]} absent=${#ABSENT[@]} refused=${#REFUSED[@]} unauditable=${#UNAUD[@]}" >&2
  could_not "${#UNAUD[@]} ref(s) could not be audited; nothing was deleted"
fi
if [ "${#REFUSED[@]}" -gt 0 ]; then
  echo "summary: would_delete=0 held=${#HELD[@]} absent=${#ABSENT[@]} refused=${#REFUSED[@]} unauditable=0" >&2
  refuse "${#REFUSED[@]} ref(s) moved since the audit; nothing was deleted — re-audit them"
fi

# ── the citation guard, on the whole set ─────────────────────────────────────
#
# The set is the argument, not one ref at a time: two branches can each be safe
# alone and unsafe together when they are the last two refs for a cited sha
# (#2452). A refusal here stops the run before anything is printed as deletable.

if [ "${#DEL[@]}" -gt 0 ]; then
  # The guard's rule 2 asks what still holds a cited commit, and reads the local
  # clone to answer. Refresh (and prune) the remote's branch tracking refs first,
  # so it judges the remote's branches rather than whatever the last fetch saw.
  echo "prune-stale-refs: refreshing $REMOTE branch refs for the guard" >&2
  refresh_out="$(git -C "$WORK" fetch --prune --no-tags "$REMOTE" "+refs/heads/*:refs/remotes/$REMOTE/*" 2>&1)"
  refresh_rc=$?
  if [ "$refresh_rc" -ne 0 ]; then
    printf '%s\n' "$refresh_out" | sed 's/^/  /' >&2
    could_not "refreshing $REMOTE branch refs for the citation guard failed (exit $refresh_rc); nothing was deleted"
  fi
  pruned="$(printf '%s\n' "$refresh_out" | awk '/\[deleted\]/ { n++ } END { print n+0 }')"
  echo "prune-stale-refs: guard freshness: $REMOTE branch refs refreshed, ${pruned} stale tracking ref(s) pruned; tags, local branches and other remotes' refs are as this clone holds them" >&2

  guard_args=()
  for idx in "${DEL[@]}"; do
    case "${REF[$idx]}" in
      refs/heads/*)
        guard_args+=("$REMOTE/${REF[$idx]#refs/heads/}")
        ;;
      *)
        if [ "$(git -C "$WORK" rev-parse --verify --quiet "${REF[$idx]}" 2>/dev/null)" = "${AUD[$idx]}" ]; then
          guard_args+=("${REF[$idx]}")
        else
          guard_args+=("${DEST[$idx]}")
        fi
        ;;
    esac
  done

  guard_cmd=(bash "$SCRIPT_DIR/check-citation-guard.sh" --repo "$WORK")
  [ -n "$BASE" ] && guard_cmd+=(--base "$BASE")
  guard_cmd+=("${guard_args[@]}")

  echo "prune-stale-refs: running the citation guard on all ${#DEL[@]} ref(s)" >&2
  guard_out="$("${guard_cmd[@]}" 2>&1)"
  guard_rc=$?
  printf '%s\n' "$guard_out" | sed 's/^/  /' >&2

  case "$guard_rc" in
    0) ;;
    1) refuse "the citation guard objects to the delete set; nothing was deleted" ;;
    *) could_not "the citation guard could not judge (exit $guard_rc); nothing was deleted" ;;
  esac
else
  echo "prune-stale-refs: citation guard skipped — the delete set is empty" >&2
fi

# ── dry-run: print the set and stop ──────────────────────────────────────────

if [ "$MODE" = dry-run ]; then
  if [ "${#DEL[@]}" -gt 0 ]; then
    for idx in "${DEL[@]}"; do
      printf '%s %s\n' "${REF[$idx]}" "${AUD[$idx]}"
    done
  fi
  echo "summary: would_delete=${#DEL[@]} held=${#HELD[@]} absent=${#ABSENT[@]} refused=0 unauditable=0  (dry-run; --apply to delete)" >&2
  exit 0
fi

# ── apply: one compare-and-swap per ref ──────────────────────────────────────
#
# THE POINT OF NO RETURN. Everything above is read-only and safe to re-run.

deleted=0; late_absent=0; late_refused=0; unknown=0; failed=0

if [ "${#DEL[@]}" -gt 0 ]; then
for idx in "${DEL[@]}"; do
  ref="${REF[$idx]}"; sha="${AUD[$idx]}"

  if [ "$BACKEND" = push ]; then
    out="$(git -C "$WORK" push --force-with-lease="$ref:$sha" "$REMOTE" ":$ref" 2>&1)"
  else
    out="$(git -C "$DELETE_REPO" update-ref -d "$ref" "$sha" 2>&1)"
  fi
  rc=$?

  if [ "$rc" -eq 0 ]; then
    printf '%s %s\n' "$ref" "$sha"
    deleted=$((deleted + 1))
    continue
  fi

  # A rejection does not say whether the ref is gone or moved. Ask, then explain.
  # A re-read that CANNOT ANSWER is not "absent": reporting it as absent would
  # exit 0 with the ref still on the remote. Name the ref and fail closed.
  if [ "$BACKEND" = update-ref ]; then
    if git -C "$DELETE_REPO" show-ref --verify --quiet "$ref" 2>/dev/null; then
      now="$(git -C "$DELETE_REPO" rev-parse --verify "$ref" 2>/dev/null)"
      if [ -z "$now" ]; then
        unknown=$((unknown + 1))
        echo "COULD NOT AUDIT  $ref  (re-read after the rejected delete returned no sha; state UNKNOWN, not deleted)" >&2
        continue
      fi
    else
      show_rc=$?
      if [ "$show_rc" -eq 1 ]; then
        now=""   # genuinely absent: show-ref's "not found", not a read failure
      else
        unknown=$((unknown + 1))
        echo "COULD NOT AUDIT  $ref  (re-read of $DELETE_REPO failed, exit $show_rc; state UNKNOWN, not deleted)" >&2
        continue
      fi
    fi
  else
    reread="$(git -C "$WORK" ls-remote --refs "$REMOTE" "$ref" 2>&1)"
    reread_rc=$?
    if [ "$reread_rc" -ne 0 ]; then
      unknown=$((unknown + 1))
      echo "COULD NOT AUDIT  $ref  (re-read of $REMOTE failed, exit $reread_rc; state UNKNOWN, not deleted)" >&2
      printf '  %s\n' "$(printf '%s\n' "$reread" | head -2)" >&2
      continue
    fi
    now="$(printf '%s\n' "$reread" | awk -v r="$ref" '$2 == r { print $1; exit }')"
  fi

  if [ -z "$now" ]; then
    late_absent=$((late_absent + 1))
    echo "ABSENT   $ref  (gone between the audit and the delete -- another pruner?)" >&2
    continue
  fi

  if [ "$now" = "$sha" ]; then
    failed=$((failed + 1))
    echo "FAILED   $ref  (ref still at the audited sha; the delete failed for another reason)" >&2
    printf '  %s\n' "$(printf '%s\n' "$out" | head -3)" >&2
    continue
  fi

  # It moved. Re-fetch and print the payload the wire message cannot.
  payload="<unreadable>"
  if [ "$BACKEND" = update-ref ]; then
    payload="$(git -C "$DELETE_REPO" cat-file commit "$now" 2>/dev/null | sed -n 's/.*issue-lease //p' | head -1)"
  else
    if git -C "$WORK" fetch --no-tags -q "$REMOTE" "+$ref:refs/prune/audit/reject-$idx" 2>/dev/null; then
      payload="$(git -C "$WORK" cat-file commit "refs/prune/audit/reject-$idx" 2>/dev/null | sed -n 's/.*issue-lease //p' | head -1)"
      git -C "$WORK" update-ref -d "refs/prune/audit/reject-$idx" 2>/dev/null || true
    fi
    [ -n "$payload" ] || payload="<unreadable>"
  fi
  late_refused=$((late_refused + 1))
  echo "REFUSED  $ref  (tip moved in the window; ref kept -- re-audit next run)" >&2
  echo "  new tip: $now" >&2
  echo "  new payload: ${payload:-none}" >&2
done
fi

echo "summary: deleted=$deleted late_absent=$late_absent late_refused=$late_refused unknown=$unknown failed=$failed  (held=${#HELD[@]} absent=${#ABSENT[@]})" >&2

if [ "$unknown" -gt 0 ]; then
  could_not "${unknown} ref(s) could not be re-read after a rejected delete; their state is UNKNOWN, not deleted"
fi
if [ "$failed" -gt 0 ]; then
  could_not "${failed} ref(s) are still at the audited sha; the delete did not complete"
fi
[ "$late_refused" -eq 0 ] || exit 1
exit 0
