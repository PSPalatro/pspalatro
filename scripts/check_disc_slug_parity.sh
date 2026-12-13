#!/usr/bin/env bash
# check_disc_slug_parity.sh — the in-shell slug derivation must equal make's, on
# every branch in the repo. This is what makes the #2161 optimisation safe: it
# claims to be an equivalence, and this proves it rather than assuming it.
#
# The awk program below is copied VERBATIM from Makefile:489 (_DISC_SLUG). If the
# Makefile's derivation changes, this must change with it or the guard is
# comparing against a stale copy of the thing it guards.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 2

slug() {  # #2656: four letters + five digits, hashed from the branch
    printf '%s' "$1" | cksum | awk '{ printf "PSPA%05d", $1 % 100000 }'
}

# The shared lines map to a single PSPALATRO, not to a slug (Makefile:488).
is_shared() {
    case "$1" in
        main|developer|project-isolation/psp-self-contained) return 0 ;;
        *) return 1 ;;
    esac
}

n=0
mismatch=0
while IFS= read -r b; do
    [ -n "$b" ] || continue
    n=$((n + 1))
    want=$(make -s --no-print-directory disc-id DISC_BRANCH="$b" 2>/dev/null)
    if is_shared "$b"; then
        got=PSPA00001
    else
        got="$(slug "$b")"
    fi
    if [ "$want" != "$got" ]; then
        printf '  MISMATCH %-46s make=%s in-shell=%s\n' "$b" "$want" "$got"
        mismatch=$((mismatch + 1))
    fi
done < <(git branch -a --format='%(refname:short)')

if [ "$mismatch" -gt 0 ]; then
    echo "disc-slug-parity: $mismatch mismatch(es) across $n branch(es)"
    exit 1
fi
echo "disc-slug-parity: $n branch(es), 0 mismatches — in-shell derivation equals make's"
exit 0