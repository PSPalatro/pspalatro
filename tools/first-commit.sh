#!/usr/bin/env bash
# first-commit.sh — build one of the two candidate first public commits (#2613)
#
#   squash   git archive <ref> | one root commit.  No history by construction.
#   curated  rewrite <ref>'s history, dropping the game-derived paths, then publish it.
#
# Dry-run by default: without --apply it prints the plan and writes nothing.  With
# --apply it writes a repository into --out and verifies it; it creates no GitHub
# repository and pushes nothing.
#
# Both modes end with the same three checks, which are the point of the ticket:
#   1. no excluded path in the tree (git ls-files against the guard's rules);
#   2. no excluded blob anywhere in the object graph (git rev-list --objects --all),
#      and the game archive's sha256 does not appear among the blobs;
#   3. git log --all -- 'Balatro V0.11/game.love' 'game_unpacked/*' '*.love' \
#         'assets/originals/atlases/*' is empty.
#
# The rule table is scripts/check-no-game-assets.sh's own classify() arms, parsed
# through scripts/lib/guard_rules.py.  See tools/first_commit.py for the rest.

set -euo pipefail
exec python3 "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/first_commit.py" "$@"
