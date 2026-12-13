#!/usr/bin/env bash
# mainline.sh — resolve the integration line without guessing.
#
# WHY THIS EXISTS
# A bare name like `github/main` is ambiguous the moment a *local branch* shadows
# `refs/remotes/github/main`: git resolves `refs/heads/` first and prints only a warning,
# so every caller silently reads the wrong commit. That is not cosmetic. With a shadow
# one merge behind, `scripts/verify-fix-sha.sh` reported a landed fix as "NOT reachable
# from github/main", `scripts/session-start.sh` told the session it was "2 ahead, 0
# behind" a tree it was even with, and `scripts/check-chg-record.sh` judged record ids
# against a stale tree (#1470).
#
# So callers do not hand a short name to git. They ask here, get a FULL refname back,
# and are told (rc 3) when a shadow exists so they can shout instead of guess.
#
# USAGE (sourced, never executed)
#   . "$(dirname "${BASH_SOURCE[0]}")/lib/mainline.sh"
#
#   mainline_full_ref <name>
#     rc 0 → stdout is the full refname to use
#     rc 3 → stdout is still the full refname to use, but a local branch shadows the
#            short name (or a local branch is standing in for a missing remote-tracking
#            ref) and stderr carries the diagnostic. A gate must treat this as fatal:
#            a verdict computed through a shadow is the bug this file exists to kill.
#     rc 1 → unresolvable
#
#   mainline_integration_record [explicit-name]
#     The ONE answer to "what is the integration line here?". One tab-separated record
#     on stdout:  <state> <TAB> <name> <TAB> <full-ref> <TAB> <source> <TAB> <reason>
#       rc 0 → state OK       the line resolved; full-ref is the ref to use
#       rc 3 → state SHADOWED refuse to judge: a local branch wears the name (#1470).
#                             full-ref is still the remote-tracking ref (safe to *show*,
#                             never to *judge* through), reason is the shadow note
#       rc 1 → state MISSING  nothing resolved — NOT a diverged ref. reason names the
#                             candidates tried
#     The candidate precedence lives here (mainline_candidates) and nowhere else, so a
#     new candidate is one edit, not one per caller. Every caller that needs the line
#     asks this; none carries a list.
#
#   mainline_resolve_record <name>
#     The same record for one named ref (the escape hatch). A name passed explicitly is
#     resolved alone — never replaced by another candidate.
#
#   mainline_refusal <state>
#     The documented refusal sentence for a state, so seven callers cannot invent seven
#     wordings for the same fact.
#
#   mainline_shadow_note <name>
#     prints the diagnostic alone, for callers that report it in their own format.
#
#   mainline_cli <resolve|integration|candidates> [name]
#     The executable face of the same resolver, for consumers in another language
#     (scripts/lib/fix_reachability.py, tests/unit/check_golden_fixtures.py). They ask
#     this instead of porting the rule, so the two runtimes cannot drift.
#
#   mainline_canonical_repo
#     prints the repository that serves the integration line. A remote is the
#     integration line by URL, not by name (#2328): `origin` and `github` can both
#     serve it, and a remote *named* `github` can serve something else.
#
#   mainline_remote_is_canonical <remote>
#     rc 0 → that remote's URL is the canonical repository
#     rc 1 → not (an unknown remote, or one with no URL)
#
#   mainline_ref_is_canonical_fetch <full-ref>
#     rc 0 → refs/remotes/<r>/... on a remote whose URL is the canonical repo, so
#            the ref names the integration line ITSELF: any difference from the
#            tip is fetch freshness, not a second line (#2328)
#     rc 1 → not (a local branch, any non-remote ref, or a remote with another URL)
#
# `refs/*`, tags and shas pass through unchanged — an explicitly named ref is never
# ambiguous, so it is never second-guessed.

# The canonical repository. One definition, so the two callers that judge a ref by
# URL — scripts/check-mainline-checkout.sh and scripts/bootstrap-worktree.sh — cannot
# drift on which URL is the integration line.
mainline_canonical_repo() {
  printf '%s\n' 'github.com/scotthawes/PSP-latro'
}

mainline_remote_is_canonical() {
  local remote="${1:-}" url=""
  [ -n "$remote" ] || return 1
  url="$(git remote get-url "$remote" 2>/dev/null || echo '')"
  [ -n "$url" ] || return 1
  case "$url" in
    *"$(mainline_canonical_repo)"*) return 0 ;;
    *) return 1 ;;
  esac
}

mainline_ref_is_canonical_fetch() {
  local ref="${1:-}" remote
  case "$ref" in
    refs/remotes/*/*) ;;
    *) return 1 ;;
  esac
  remote="${ref#refs/remotes/}"
  remote="${remote%%/*}"
  mainline_remote_is_canonical "$remote"
}

mainline_shadow_note() {
  local name="${1:-}"
  printf "refs/heads/%s shadows refs/remotes/%s — git prefers refs/heads/, so a bare '%s' resolves to the wrong commit; remove it with 'git branch -D %s', or name the ref in full." \
    "$name" "$name" "$name" "$name"
}

mainline_full_ref() {
  local name="${1:-}" full
  [ -n "$name" ] || return 1

  case "$name" in
    refs/*)
      git rev-parse --verify --quiet "$name^{commit}" >/dev/null 2>&1 || return 1
      printf '%s' "$name"
      return 0
      ;;
  esac

  # The remote-tracking ref is the integration line; a local branch of the same name
  # never is. Resolve to it, but say so when the short name is therefore ambiguous.
  full="refs/remotes/$name"
  if git rev-parse --verify --quiet "$full^{commit}" >/dev/null 2>&1; then
    printf '%s' "$full"
    if git rev-parse --verify --quiet "refs/heads/$name^{commit}" >/dev/null 2>&1; then
      printf '%s\n' "$(mainline_shadow_note "$name")" >&2
      return 3
    fi
    return 0
  fi

  full="refs/heads/$name"
  if git rev-parse --verify --quiet "$full^{commit}" >/dev/null 2>&1; then
    printf '%s' "$full"
    case "$name" in
      */*)
        # No refs/remotes/<name>: a local branch wearing a remote's name. Using it
        # answers a question about the mainline with a branch that is not the mainline.
        printf "no refs/remotes/%s — falling back to the LOCAL branch refs/heads/%s, which is not the integration line; run 'git fetch %s' first.\n" \
          "$name" "$name" "${name%%/*}" >&2
        return 3
        ;;
    esac
    return 0
  fi

  # Tags, shas, HEAD — anything git resolves on its own, unambiguously.
  git rev-parse --verify --quiet "$name^{commit}" >/dev/null 2>&1 || return 1
  printf '%s' "$name"
  return 0
}

# ── the line itself ──────────────────────────────────────────────────────────
#
# The candidate precedence is stated HERE and consumed everywhere. It used to be
# written out by hand in a dozen modules, and three of them used a different list
# — which is how a caller drifts without anyone editing the rule.
#
# Order: the two names the repo documents for the line, then `main` on any other
# remote whose URL is the canonical repository. The URL half is #2328 and #1606:
# `origin` in CI's actions/checkout and `github` in the working clone serve the
# same repository, and a checkout that named it something else entirely still
# deserves a verdict about it.
mainline_candidates() {
  local remote
  # The two documented names first — in the order the repo documents them, so a
  # checkout with both keeps resolving `github` exactly as it did before #2462 —
  # then `main` on any other remote whose URL is the canonical repository (#1606).
  # A caller that must reject a mirror judges the returned ref by URL
  # (mainline_ref_is_canonical_fetch); the list itself stays about *names*.
  printf '%s\n' github/main origin/main
  for remote in $(git remote 2>/dev/null || true); do
    case "$remote" in
      github|origin) continue ;;
    esac
    mainline_remote_is_canonical "$remote" || continue
    printf '%s/main\n' "$remote"
  done
}

# Why this candidate is the one, in words the caller can print. One wording, so the
# golden check and any report cannot describe the same resolution differently.
mainline_candidate_source() {
  local name="${1:-}" remote url
  remote="${name%%/*}"
  url="$(git remote get-url "$remote" 2>/dev/null || echo '')"
  if [ -z "$url" ]; then
    printf '%s (no remote of that name is configured here)' "$name"
  elif mainline_remote_is_canonical "$remote"; then
    printf '%s -> %s (the canonical repository, by URL)' "$name" "$url"
  else
    printf '%s -> %s (the repo document the name, but that remote is NOT the canonical repository — this verdict may describe a mirror)' \
      "$name" "$url"
  fi
}

# One record, five tab-separated fields. Kept as a function so every entry point
# (sourced API, CLI, callers) emits the identical shape.
mainline_record() { # <state> <name> <full> <source> <reason>
  printf '%s\t%s\t%s\t%s\t%s\n' "$1" "$2" "$3" "$4" "$5"
}

# Read field <n> of a record from stdin. awk, not `read`, because IFS whitespace
# collapses consecutive empty fields — and a MISSING record has two of them.
mainline_record_field() {
  awk -F'\t' -v n="${1:-1}" '{ print $n }'
}

mainline_resolve_record() {
  local name="${1:-}" rc=0 full="" state reason source
  [ -n "$name" ] || { mainline_record MISSING "" "" "" "no ref name was given"; return 1; }
  full="$(mainline_full_ref "$name" 2>/dev/null)" || rc=$?
  source="$(mainline_candidate_source "$name")"
  case "$rc" in
    0)
      mainline_record OK "$name" "$full" "$source" ""
      return 0
      ;;
    3)
      reason="$(mainline_shadow_note "$name")"
      mainline_record SHADOWED "$name" "$full" "$source" "$reason"
      return 3
      ;;
  esac
  mainline_record MISSING "$name" "" "$source" \
    "'$name' does not resolve in this checkout — fetch the remote first"
  return 1
}

mainline_integration_record() {
  local explicit="${1:-}" rec state name full source reason tried="" cand
  if [ -n "$explicit" ]; then
    mainline_resolve_record "$explicit"
    return $?
  fi
  for cand in $(mainline_candidates); do
    rec="$(mainline_resolve_record "$cand")"
    state="${rec%%	*}"
    # A shadow stops the search: the name is taken by a local branch, and a verdict
    # through it is the #1470 bug. The record still carries the remote-tracking ref so
    # a *report* can show it while a *gate* refuses.
    case "$state" in
      OK)
        printf '%s\n' "$rec"
        return 0
        ;;
      SHADOWED)
        printf '%s\n' "$rec"
        return 3
        ;;
    esac
    tried="${tried}${tried:+, }$cand"
  done
  mainline_record MISSING "" "" "" \
    "no integration ref resolves in this checkout (tried: ${tried:-<none>})"
  return 1
}

# The one documented refusal. Callers choose the prefix and how loudly to say it;
# they do not choose the reason.
mainline_refusal() {
  local state="${1:-}" name="${2:-}"
  case "$state" in
    SHADOWED) mainline_shadow_note "$name" ;;
    MISSING)  printf 'no integration ref resolves in this checkout — nothing was judged, and a missing ref must not be read as a diverged one\n' ;;
    *)        printf 'the integration line is not available here\n' ;;
  esac
}

# Executable face, for consumers in another language. Sourced callers never reach
# this block; `bash scripts/lib/mainline.sh integration` does.
mainline_cli() {
  local cmd="${1:-}"
  case "$cmd" in
    integration) shift; mainline_integration_record "${1:-}" ;;
    resolve)     shift; mainline_resolve_record "${1:-}" ;;
    candidates)  mainline_candidates ;;
    *)
      echo "usage: $0 {integration [ref] | resolve <ref> | candidates}" >&2
      return 2
      ;;
  esac
}

if [ "${BASH_SOURCE[0]}" = "${0}" ]; then
  mainline_cli "$@"
  exit $?
fi
