#!/usr/bin/env bash
# #1561: exercise the shipped documentation-corpus checker against throwaway
# corpora, never this tree.
#
# A checker whose only evidence is that the corpus happens to be clean proves
# nothing: the state this one was written about (2 of 253 documents reachable,
# 248 unmarked, three copies of a supersede banner pasted onto documents it was
# never true of) was measured, so each rule is driven to failure here — the
# unreachable document, the unmarked one, the unindexed one, the broken link, the
# front page that never names the entry point, (#1563) the backticked repo path
# that resolves to nothing, with the allow-listed generated path accepted only when
# the line still says it is generated, (#1611) the code span carrying a line
# suffix, whose file half and line half are now both asserted — a citation past the
# end of the file it names fails, one inside it passes — and (#1613) the same
# location written without a directory prefix, whose file half is resolved by
# looking the basename up in the tree: the line is bounded against every file of
# that name, and a basename the tree does not have at all is not a repo path.
set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
D=$(mktemp -d "${TMPDIR:-/tmp}/doc-index.XXXXXX")
trap 'rm -rf "$D"' EXIT
FIX="$D/tree"

checks=0
failures=0

mkcorpus() {
    rm -rf "$FIX"
    mkdir -p "$FIX/docs/changes" "$FIX/docs/audit" "$FIX/docs/pipeline" "$FIX/scripts/lib"
    cp "$ROOT/scripts/check-doc-index.py" "$FIX/scripts/"
    # The game-derived rule table is read from the guard, not mirrored in the checker,
    # so the fixture carries the shipped guard and the shared parser beside it (#2606).
    cp "$ROOT/scripts/check-no-game-assets.sh" "$FIX/scripts/"
    cp "$ROOT/scripts/lib/guard_rules.py" "$FIX/scripts/lib/"
    cat >"$FIX/README.md" <<'EOF'
# Fixture

See [docs/README.md](docs/README.md) for the map.
EOF
    cat >"$FIX/docs/README.md" <<'EOF'
# Docs

**Current** — the entry point.

| | |
|---|---|
| [`live.md`](live.md) | the live document |
| [`changes/INDEX.md`](changes/INDEX.md) | the change records |
| [`audit/README.md`](audit/README.md) | the audits |
| [`pipeline/README.md`](pipeline/README.md) | the parked artefacts |
EOF
    cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — a live document that links [the entry point](README.md).
EOF
    cat >"$FIX/docs/changes/INDEX.md" <<'EOF'
# Change Documents Index

**Reference** — the records.

| CHG | Record |
|---|---|
| 1 | CHG-1-fixture.md |
EOF
    cat >"$FIX/docs/changes/CHG-1-fixture.md" <<'EOF'
# CHG-1-fixture
EOF
    cat >"$FIX/docs/audit/README.md" <<'EOF'
**Reference** — the audits.

| Audit |
|---|
| [`AUDIT-1.md`](AUDIT-1.md) |
EOF
    cat >"$FIX/docs/audit/AUDIT-1.md" <<'EOF'
# An audit
EOF
    cat >"$FIX/docs/pipeline/README.md" <<'EOF'
**Reference** — parked artefacts.

| Artefact |
|---|
| [`verdict1.md`](verdict1.md) |
EOF
    cat >"$FIX/docs/pipeline/verdict1.md" <<'EOF'
Verdict: PASS
EOF
}

run() {
    local rc=0
    python3 "$FIX/scripts/check-doc-index.py" --root "$FIX" >"$D/out" 2>&1 || rc=$?
    echo "$rc"
}

expect() {
    local want="$1" got
    got=$(run)
    checks=$((checks + 1))
    if [ "$got" -ne "$want" ]; then
        echo "FAIL: ${2:-case} expected exit $want, got $got"
        cat "$D/out"
        failures=$((failures + 1))
    fi
}

expect_text() {
    if ! grep -Fq -- "$1" "$D/out"; then
        echo "FAIL: missing diagnostic: $1"
        failures=$((failures + 1))
    fi
}

# 1. a clean corpus passes.
mkcorpus
expect 0 "clean corpus"

# 2. a document no index names is unreachable.
mkcorpus
cat >"$FIX/docs/stray.md" <<'EOF'
# Stray

**Current** — nobody links this.
EOF
expect 1 "unreachable document"
expect_text 'unreachable: docs/stray.md'

# 3. a document with no status marker.
mkcorpus
printf '# Live\n\nNo marker here.\n' >"$FIX/docs/live.md"
expect 1 "unmarked document"
expect_text 'unmarked: docs/live.md'

# 4. a relative link that resolves to nothing.
mkcorpus
printf '# Live\n\n**Current** — links [gone](gone.md).\n' >"$FIX/docs/live.md"
expect 1 "broken link"
expect_text 'broken link: docs/live.md -> gone.md'

# 5. a record inside a corpus that its own index does not name.
mkcorpus
rm "$FIX/docs/changes/CHG-1-fixture.md"
printf '# CHG-2-orphan\n' >"$FIX/docs/changes/CHG-2-orphan.md"
expect 1 "unindexed record"
expect_text 'unindexed: docs/changes/CHG-2-orphan.md'

# 6. a corpus index itself without a marker. (docs/changes/INDEX.md is exempt — the
# change-record gate accepts row lines only — so the audit index is the case.)
mkcorpus
printf '# Audits\n\n| Audit |\n|---|\n| [`AUDIT-1.md`](AUDIT-1.md) |\n' \
    >"$FIX/docs/audit/README.md"
expect 1 "unmarked corpus index"
expect_text 'unmarked: docs/audit/README.md'

# 7. a repository front page that never names the entry point.
mkcorpus
printf '# Fixture\n\nNo map here.\n' >"$FIX/README.md"
expect 1 "undiscoverable entry point"
expect_text 'root README.md does not link docs/README.md'

# 8. a missing entry point fails closed rather than passing quietly.
mkcorpus
rm "$FIX/docs/README.md"
expect 2 "missing entry point"

# 9. --warn reports without blocking, so the worklist can be read before it is cleared.
mkcorpus
printf '# Live\n\nNo marker here.\n' >"$FIX/docs/live.md"
rc=0
python3 "$FIX/scripts/check-doc-index.py" --root "$FIX" --warn >"$D/out" 2>&1 || rc=$?
checks=$((checks + 1))
if [ "$rc" -ne 0 ] || ! grep -Fq 'unmarked: docs/live.md' "$D/out"; then
    echo "FAIL: --warn expected exit 0 with the worklist, got $rc"
    cat "$D/out"
    failures=$((failures + 1))
fi

# 10. a backticked repo path that resolves to nothing (#1563). The document is
# marked, indexed and links fine — only the path in prose is dead.
mkcorpus
printf '# Live\n\n**Current** — the grid is built in `src/ui/ui_grid.c`.\n' >"$FIX/docs/live.md"
expect 1 "dead repo path in prose"
expect_text 'dead path: docs/live.md names `src/ui/ui_grid.c`'

# 11. an allow-listed generated path is accepted only while the line says it is
# generated. The path itself is in ABSENT, so silence here reads as a live path.
mkcorpus
printf '# Live\n\n**Current** — measured on `src/generated/` on 2026-08-15.\n' >"$FIX/docs/live.md"
expect 1 "unmarked allow-listed path"
expect_text 'unmarked dead path: docs/live.md names `src/generated/`'

# 12. ...and passes when the line says so, so the escape is a sentence and not a
# name on a list the reader cannot see.
mkcorpus
printf '# Live\n\n**Current** — the carrays are generated into `src/generated/` at build time.\n' \
    >"$FIX/docs/live.md"
expect 0 "allow-listed path marked as generated"

# 13. a code span carrying a line suffix whose *file* resolves to nothing (#1611).
# The suffix used to take the whole token out of check 6's reach, so neither half of
# `src/sidebar.c:381-387` was asserted — the real defect that stayed invisible.
mkcorpus
printf '# Live\n\n**Current** — the sidebar draws it in `src/sidebar.c:381-387`.\n' >"$FIX/docs/live.md"
expect 1 "line-suffixed span whose file is dead"
expect_text 'dead path: docs/live.md names `src/sidebar.c`'

# 14. a citation whose start line is past the end of the file it names (#1611) — the
# file half resolves, so only the line half can fail. The fixture carries a real
# 10-line source file for the document to cite.
mkcorpus
mkdir -p "$FIX/src"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/ui.c"
printf '# Live\n\n**Current** — the grid is built at `src/ui.c:20`.\n' >"$FIX/docs/live.md"
expect 1 "citation starting past EOF"
expect_text 'stale line: docs/live.md cites `src/ui.c:20`, past the end of src/ui.c'

# 15. the same for a range whose *end* runs past the file, with a start line inside
# it — the range form the specs used (`src/input/input_shop.c:272-535`).
mkcorpus
mkdir -p "$FIX/src"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/ui.c"
printf '# Live\n\n**Current** — the grid is built at `src/ui.c:8-40`.\n' >"$FIX/docs/live.md"
expect 1 "citation range ending past EOF"
expect_text 'stale line: docs/live.md cites `src/ui.c:8-40`, past the end of src/ui.c'

# 16. ...and a citation inside the file passes, so the rule is a bound and not a ban
# on naming a line at all.
mkcorpus
mkdir -p "$FIX/src"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/ui.c"
printf '# Live\n\n**Current** — the grid is built at `src/ui.c:3-7`.\n' >"$FIX/docs/live.md"
expect 0 "citation inside the file"

# 17. the same citation written without a directory prefix (#1613). A basename does
# not identify a file, so the file half is resolved by looking the name up in the
# tree; the line half is then bounded exactly as the prefixed form's is.
mkcorpus
mkdir -p "$FIX/src"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/ui.c"
printf '# Live\n\n**Current** — the grid is built at `ui.c:20`.\n' >"$FIX/docs/live.md"
expect 1 "prefix-less citation starting past EOF"
expect_text 'stale line: docs/live.md cites `ui.c:20`, past the end of src/ui.c'

# 18. ...and inside the file it passes, so the prefix-less bound is a bound and not
# a ban on writing a location without a directory.
mkcorpus
mkdir -p "$FIX/src"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/ui.c"
printf '# Live\n\n**Current** — the grid is built at `ui.c:3-7`.\n' >"$FIX/docs/live.md"
expect 0 "prefix-less citation inside the file"

# 19. a basename this tree does not have is not a repo path: it is the LÖVE
# sources' own name (`card.lua`), and 114 live citations of that shape are correct
# as written. There is nothing to bound, so it is left alone.
mkcorpus
printf '# Live\n\n**Current** — the tag queue is `card.lua:1831`.\n' >"$FIX/docs/live.md"
expect 0 "prefix-less citation whose basename is nowhere in the tree"

# 20. a basename that names two files (`main.c` names two in this repo) is bounded
# against both rather than skipped: the line only has to be inside one of them.
mkcorpus
mkdir -p "$FIX/src" "$FIX/sprite_poc"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/main.c"
for i in 1 2 3; do echo "line $i"; done >"$FIX/sprite_poc/main.c"
printf '# Live\n\n**Current** — the exit path is `main.c:8`.\n' >"$FIX/docs/live.md"
expect 0 "ambiguous basename, line inside one candidate"

# 21. ...and fails when no file of that name has the line at all, which is the state
# a reader cannot recover from whatever was meant.
mkcorpus
mkdir -p "$FIX/src" "$FIX/sprite_poc"
for i in 1 2 3 4 5 6 7 8 9 10; do echo "line $i"; done >"$FIX/src/main.c"
for i in 1 2 3; do echo "line $i"; done >"$FIX/sprite_poc/main.c"
printf '# Live\n\n**Current** — the exit path is `main.c:20`.\n' >"$FIX/docs/live.md"
expect 1 "ambiguous basename, line past every candidate"
expect_text 'stale line: docs/live.md cites `main.c:20`, past the end of every file with that name'

# 22. a record named twice by its own corpus index (#1657). docs/changes/INDEX.md
# carries `merge=union` so two lanes appending a row stop conflicting on every
# rebase; union only ever ADDS, so a lane that edited a row already on main keeps
# both versions with no marker. That is silent corruption, and this is its detector.
mkcorpus
printf '| 1 | CHG-1-fixture.md |\n' >>"$FIX/docs/changes/INDEX.md"
expect 1 "duplicate corpus row"
expect_text 'duplicate row: docs/changes/INDEX.md names CHG-1-fixture.md twice'

# 23. REVERSED by #1979, and deliberately so. This case used to assert that two
# records under one id are NOT a duplicate, on the reasoning that "one issue whose
# work lands in two changes gets two records under one id by design" — citing
# CHG-1545-boss-rule-parity / CHG-1545-boss-rules as a legitimate pair on main.
#
# That premise was wrong, and the project has since said so: #1965 found id 1545
# doubled, #1978 re-filed the audit as CHG-1976, and the CHG index now states that
# one issue holds one record because the id IS the issue number. So the pair is a
# defect, not a design, and the rule this file protects (one row per RECORD) is
# untouched while a second rule (one record per ID) now covers what this case
# wrongly excused. The case is replaced by 34-36 below, which assert the opposite.
# Kept as a comment rather than deleted so the reversal and its reason are legible.
mkcorpus
printf '# CHG-1-second\n' >"$FIX/docs/changes/CHG-1-second.md"
printf '| 1 | CHG-1-second.md |\n' >>"$FIX/docs/changes/INDEX.md"
expect 1 "two records under one id are a duplicate id (#1979 reversed this case)"
expect_text 'duplicate id: docs/changes has 2 records under id 1'
# The one-row-per-record rule must still be the one that fires here: the two
# records have two rows, so this is not a duplicate ROW. Assert the row rule did
# not speak, so tightening the id rule cannot be mistaken for loosening the
# filename rule.
if grep -Fq 'duplicate row:' "$D/out"; then
    echo "FAIL: the row rule fired on two rows naming two different records"
    failures=$((failures + 1))
fi

# 24. a dead path under a dotfile directory is a dead path. `REPO_PATH` read only
# docs/ src/ scripts/ tests/ tools/ assets/ specs/, so `AGENTS.md:112` could cite a
# `.opencode/…` file that does not exist and nothing noticed — not excused,
# simply unread. A stale tool-instruction path is exactly what lives in a
# repository-level dotfile directory, so the set is not limited to `src/`.
mkcorpus
printf '# Live\n\n**Current** — cites a routing file that was retired.\n\nSee `.opencode/agent/instructions.md` for the rules.\n' >"$FIX/docs/live.md"
expect 1 "dead path under a dotfile directory"
expect_text 'dead path: docs/live.md names `.opencode/agent/instructions.md`'

# 25. ...and the widened set is not a blunt instrument: a dotfile path that
# exists is still fine. Without this the fix could be satisfying itself by
# flagging every dotfile citation in the corpus.
mkcorpus
printf '# Live\n\n**Current** — cites a real config.\n\nSee `.github/ISSUE_TEMPLATE/bug.md` for the report shape.\n' >"$FIX/docs/live.md"
mkdir -p "$FIX/.github/ISSUE_TEMPLATE"
printf '# Bug\n' >"$FIX/.github/ISSUE_TEMPLATE/bug.md"
expect 0 "a live dotfile path still resolves"
# 26. a table row whose cell count disagrees with its header (#1882). This is the
# shape an edit leaves behind: the leading `|` is doubled, so the row carries one
# cell more than the header it belongs to. Every check above stayed green through
# exactly this — the index row is still findable by substring and the link target
# still resolves — so without rule 7 it is invisible.
mkcorpus
cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — a table with one mangled row.

| Document | What it is |
|---|---|
| [`a.md`](a.md) | the first |
|| [`b.md`](b.md) | the second |
EOF
printf '# A\n\n**Current** — a.\n' >"$FIX/docs/a.md"
printf '# B\n\n**Current** — b.\n' >"$FIX/docs/b.md"
expect 1 "mangled table row"
expect_text 'mangled table: docs/live.md:8 has 3 cell(s) where its table'"'"'s header has 2'

# 27. ...and the same row inside a fenced block is sample output, not a table.
# The corpus quotes pipe tables inside fences in several places; reading those as
# markup is how a structural check becomes noise nobody trusts. (The fixture
# carries no link inside the fence: rule 4 resolves links without skipping fences
# either, so a link there would fail this case for the wrong reason.)
mkcorpus
cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — quotes a table as sample output.

```
| Document | What it is |
|---|---|
|| b.md | the second |
```
EOF
expect 0 "mangled row inside a fence is ignored"

# 28. an escaped pipe and a pipe inside a code span are not cell edges, so a row
# carrying a bit-pattern like `A<<24 \| B<<16` is one cell, not four.
mkcorpus
cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — a cell holding pipes.

| Thing | How |
|---|---|
| byte order | `A<<24 \| B<<16 \| G<<8` |
| operator | a \| b |
EOF
expect 0 "escaped and code-span pipes are not cell edges"

# 29. a run of pipes with no separator row is a list, not a table, and is left
# alone: this asserts agreement inside a table, not that a table exists.
mkcorpus
cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — pipes in prose.

| not a table
| also not
EOF
expect 0 "a pipe run with no separator is not a table"

# 30. a broken Obsidian wikilink. The markdown link rule reads `[…](…)` and
# cannot see `[[…]]`, which is how the seven links repointed when `research/`
# was retired could have broken silently (#1897). They were verified by hand.
mkcorpus
printf '# Live\n\n**Current** — points at a document that is not there.\n\n- [[docs/gone]] — the missing one\n' >"$FIX/docs/live.md"
expect 1 "broken wikilink"
expect_text 'broken wikilink: docs/live.md:5 names [[docs/gone]]'

# 31. ...and the three ways Obsidian resolves that the obvious reading gets
# wrong. All three are live corpus behaviour, not hypotheticals: vault-root
# resolution, an optional .md suffix, and a bare basename matched anywhere.
# A check that guessed document-relative, or demanded the suffix, would report
# the corpus broken rather than find the one real defect.
mkcorpus
printf '# Live\n\n**Current** — the three readings.\n\n- [[docs/target]]\n- [[docs/target.md]]\n- [[target]]\n- [[docs/target|A label]]\n- [[docs/target#A heading]]\n' >"$FIX/docs/live.md"
printf '# Target\n\n**Current** — t.\n' >"$FIX/docs/target.md"
# target.md has to be indexed too, or this case would be judged on an
# unindexed document (rule 1) and the wikilink verdict would never be read.
printf '| [`target.md`](target.md) | the link target |\n' >>"$FIX/docs/README.md"
expect 0 "vault-root, optional suffix, bare basename, alias and heading all resolve"

# 32. a wikilink inside backticks is code, not a link — Obsidian renders it
# literally, and docs/project/quality.md states that as house style. Reading
# those is how a structural check becomes noise nobody trusts.
mkcorpus
printf '# Live\n\n**Current** — the house rule, quoted.\n\n- `[[wikilinks]]` to the neighbouring documents\n' >"$FIX/docs/live.md"
expect 0 "a backticked wikilink is not a link"

# 33. a dated record is exempt, for the reason the link and table rules exempt
# it: it named a document that existed when it was written, and correcting
# history is not what a dated corpus is for.
mkcorpus
printf '# Live\n\n**Current** — a.\n' >"$FIX/docs/live.md"
# id 2, not the fixture's id 1: the record below is a second file, and under #1979 a
# second file under an id already claimed is exactly the duplicate this rule
# reports. The case is about a dated record's links, not about the id.
printf '| 2 | CHG-2-record.md |\n' >>"$FIX/docs/changes/INDEX.md"
printf '# CHG-2-record\n\nSee [[docs/renamed-away]] for the detail.\n' >"$FIX/docs/changes/CHG-2-record.md"
expect 0 "a dated record may name a document that has since been renamed"

# 34. two records under one id, the shape that shipped as #1965: the id IS the
# issue number, and check-chg-record.sh rule 2 only judges the records a branch
# adds, so a duplicate that already landed is invisible to it. This reads the
# corpus FILES, not the rows, so the pair is caught with no INDEX row at all.
mkcorpus
printf '# CHG-7-first\n' >"$FIX/docs/changes/CHG-7-first.md"
printf '# CHG-7-second\n' >"$FIX/docs/changes/CHG-7-second.md"
expect 1 "duplicate id, with no index row for either record"
expect_text 'duplicate id: docs/changes has 2 records under id 7'
expect_text 'CHG-7-first.md, CHG-7-second.md'

# 35. ...and the same pair IN one row's cell, which is how 005-008 are written.
# The one-row-per-record rule reads that cell as a single key, so only an
# id-keyed rule sees the pair.
mkcorpus
printf '# CHG-7-first\n' >"$FIX/docs/changes/CHG-7-first.md"
printf '# CHG-7-second\n' >"$FIX/docs/changes/CHG-7-second.md"
printf '| 7 | CHG-7-first.md / CHG-7-second.md |\n' >>"$FIX/docs/changes/INDEX.md"
expect 1 "duplicate id written as two records in one row cell"
expect_text 'duplicate id: docs/changes has 2 records under id 7'

# 36. a grandfathered id whose claimant set CHANGED is a finding, not a pass. A
# bare-id allowlist would wave this through; keying the table on the exact set is
# what makes the grandfathering about the history rather than about the
# collision. 7 is not in the table, so this drives the "grows a third claimant"
# branch of the same rule.
mkcorpus
printf '# CHG-7-first\n' >"$FIX/docs/changes/CHG-7-first.md"
printf '# CHG-7-second\n' >"$FIX/docs/changes/CHG-7-second.md"
printf '# CHG-7-third\n' >"$FIX/docs/changes/CHG-7-third.md"
expect 1 "three records under one id"
expect_text 'duplicate id: docs/changes has 3 records under id 7'
expect_text 'it is not in GRANDFATHERED_IDS'

# 37. THE PASS CASE that makes 36 meaningful. A fixture that reproduces a
# grandfathered id from the shipped table must PASS: the rule has to be able to
# let the corpus's real history through, or it is red on main forever and gets
# disabled. Read the expected set out of the checker itself so the two cannot
# drift — a hardcoded copy here would pass while the table said something else.
mkcorpus
for pair in "005:CHG-005-run-setup-layout.md CHG-005-sprite-poc.md" \
            "006:CHG-006-asset-pipeline-standardisation.md CHG-006-shop-item-disappear.md" \
            "007:CHG-007-sprite-loop.md CHG-007-joker-blank-squares.md" \
            "008:CHG-008-asset-storage-org.md CHG-008-pause-overlay.md"; do
    id="${pair%%:*}"
    for name in ${pair#*:}; do
        printf '# %s\n' "$name" >"$FIX/docs/changes/$name"
    done
    printf '| %s | %s |\n' "$id" "$(echo "${pair#*:}" | tr ' ' '/' | sed 's#/# / #g')" \
        >>"$FIX/docs/changes/INDEX.md"
done
# Every id the table grandfathers must be present in the fixture, or the pass is
# vacuous — a fixture with no duplicate proves nothing about the grandfather path.
grandfathered=$(python3 -c "
import importlib.util, sys
spec = importlib.util.spec_from_file_location('cdi', '$FIX/scripts/check-doc-index.py')
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
print(' '.join(sorted(m.GRANDFATHERED_IDS)))
")
for id in $grandfathered; do
    if ! ls "$FIX/docs/changes/" | grep -q "^CHG-$id-"; then
        echo "FAIL: fixture is missing a record for grandfathered id $id"
        failures=$((failures + 1))
    fi
done
checks=$((checks + 1))
expect 0 "the shipped grandfathered ids, reproduced exactly, pass"

# 38. a grandfathered id that SHRINKS passes too — the corpus no longer holds
# the collision, and a stale table entry must not demand the table be edited
# before the re-file can land. 008 with one of its two records removed.
mkcorpus
for pair in "005:CHG-005-run-setup-layout.md CHG-005-sprite-poc.md" \
            "006:CHG-006-asset-pipeline-standardisation.md CHG-006-shop-item-disappear.md" \
            "007:CHG-007-sprite-loop.md CHG-007-joker-blank-squares.md" \
            "008:CHG-008-asset-storage-org.md CHG-008-pause-overlay.md"; do
    id="${pair%%:*}"
    for name in ${pair#*:}; do
        [ "$name" = "CHG-008-pause-overlay.md" ] && continue
        printf '# %s\n' "$name" >"$FIX/docs/changes/$name"
    done
    printf '| %s | %s |\n' "$id" "$(echo "${pair#*:}" | tr ' ' '/' | sed 's#/# / #g')" \
        >>"$FIX/docs/changes/INDEX.md"
done
expect 0 "a grandfathered id with one record re-filed away passes"

# 39. ONE record filed in two directories is not a double-claimed id. 001/003 are
# in exactly this state on main (docs/changes/ and docs/changes/archived/ hold the
# same file), and reading it as a duplicate would be a false positive that
# argues for disabling the rule.
mkcorpus
printf '# CHG-1-fixture\n' >"$FIX/docs/changes/CHG-1-fixture.md"
mkdir -p "$FIX/docs/changes/archived"
cp "$FIX/docs/changes/CHG-1-fixture.md" "$FIX/docs/changes/archived/CHG-1-fixture.md"
printf '# Archived\n\n**Reference** — the filing duplicate.\n' \
    >"$FIX/docs/changes/archived/README.md"
printf '| 1 | [archived](archived/README.md) |\n' >>"$FIX/docs/changes/INDEX.md"
expect 0 "one record filed in two directories is one claimant"

# 40. (#2114) a version the document STATES must equal the #define it names. The
# real corpus shipped exactly this: docs/feature-parity.md said SAVE_VERSION 13
# while src/game_types.h said 14, and every existing rule passed — the path
# resolved, the line was in range, the doc was indexed. The number is quoted BARE
# in a table cell, so the check must read it without backticks.
mkcorpus
mkdir -p "$FIX/src"
printf '#define SAVE_VERSION 14\n' >"$FIX/src/game_types.h"
printf '# Live\n\n**Current**\n\n| Save/load | SAVE_VERSION 13, min 8 (src/game_types.h) |\n' \
    >"$FIX/docs/live.md"
expect 1 "a document quoting a version the code moved past is caught"

# 41. the same cell at the defined version passes, so case 40 is the defect and
# not the spelling being rejected.
printf '# Live\n\n**Current**\n\n| Save/load | SAVE_VERSION 14, min 8 (src/game_types.h) |\n' \
    >"$FIX/docs/live.md"
expect 0 "a document quoting the defined version passes"

# 42. and prose that merely mentions a constant without asserting its value is
# left alone — the rule is narrow so it cannot argue with sentences it cannot
# parse.
printf '# Live\n\n**Current**\n\nThe save format has been versioned since the port began; see src/game_types.h.\n' \
    >"$FIX/docs/live.md"
expect 0 "prose mentioning SAVE_VERSION without a number is not a finding"

# 43. (#2479) a change writes its index row to a file of its own,
# docs/changes/rows/<record>.row, instead of appending to the shared table — two
# lanes then add two files and git merges them without a conflict. The row must still
# COUNT as an index row: coverage is what stops a record being filed and forgotten, so
# a fragment-only record is indexed and the corpus is clean.
mkcorpus
mkdir -p "$FIX/docs/changes/rows"
printf '# CHG-2-fragment\n' >"$FIX/docs/changes/CHG-2-fragment.md"
printf '| 2 | CHG-2-fragment.md |\n' >"$FIX/docs/changes/rows/CHG-2-fragment.row"
expect 0 "a record indexed only by its row fragment"

# 44. ...and the two sources are ONE logical table: the same record named by the table
# and by a fragment is the duplicate-row finding, not a legal second copy. That state is
# what a lane produces if it writes the fragment and still appends the old row, and it
# is exactly the silent "both versions kept" shape the union driver had to be guarded
# against. The message names both sources so the fix is obvious.
printf '| 2 | CHG-2-fragment.md |\n' >>"$FIX/docs/changes/INDEX.md"
expect 1 "a row and a fragment for the same record are a duplicate row"
expect_text 'duplicate row: docs/changes/rows/CHG-2-fragment.row names CHG-2-fragment.md twice'

# 45. a fragment is ONE row. Two rows in one file would be half-read by every rule
# above (the duplicate scan would see the second, the coverage scan only that it is
# named), so the shape is refused rather than tolerated.
mkcorpus
mkdir -p "$FIX/docs/changes/rows"
printf '# CHG-2-fragment\n' >"$FIX/docs/changes/CHG-2-fragment.md"
printf '| 2 | CHG-2-fragment.md |\n| 3 | CHG-3-other.md |\n' >"$FIX/docs/changes/rows/CHG-2-fragment.row"
expect 1 "a fragment holding two rows is refused"
expect_text 'malformed fragment: docs/changes/rows/CHG-2-fragment.row holds 2 row(s)'

# 46. ...and it carries the table's column count. A five-cell fragment pasted from an
# older header, or a two-cell one pasted from a fixture, must not enter the table as a
# row that every later reader has to reconcile.
mkcorpus
mkdir -p "$FIX/docs/changes/rows"
printf '# CHG-2-fragment\n' >"$FIX/docs/changes/CHG-2-fragment.md"
printf '| 2 | CHG-2-fragment.md | extra | cells | here |\n' >"$FIX/docs/changes/rows/CHG-2-fragment.row"
expect 1 "a fragment with the wrong column count is refused"
expect_text 'has 5 column(s); the table header has 2'

# 47. a game-derived path that no public tree carries is explained by the GUARD's own
# rule table (#2606). The checker used to keep a hand-written mirror of #2609's groups;
# the guard is the authority, so a new rule teaches this gate about the path it removes
# in the same commit. The line still has to say why it is absent.
mkcorpus
printf '# Live\n\n**Current** — the atlas tiles are generated into `assets/originals/atlases/`.\n' \
    >"$FIX/docs/live.md"
expect 0 "a guard-refused path, with the cue, is accepted without an ABSENT entry"

# 48. ...and the exemption is still a sentence, not a name on a list the reader cannot
# see: the same path with no cue is an unmarked dead path.
mkcorpus
printf '# Live\n\n**Current** — the atlas tiles live in `assets/originals/atlases/`.\n' \
    >"$FIX/docs/live.md"
expect 1 "a guard-refused path without the cue is unmarked"
expect_text 'unmarked dead path: docs/live.md names `assets/originals/atlases/`'
expect_text 'the guard refuses it'

# 49. ...and the derivation is not a blanket: a path the guard does not refuse is still
# a dead path, so an absent file cannot ride in on the derived group's exemption.
mkcorpus
printf '# Live\n\n**Current** — the sentinel is generated into `assets/originals/editions/`.\n' \
    >"$FIX/docs/live.md"
expect 1 "a path the guard does not refuse stays a dead path"
expect_text 'dead path: docs/live.md names `assets/originals/editions/`'

# 50. a tree whose guard cannot be read has not been judged: could-not-audit, never a
# pass. An absent rule table would otherwise explain every dead path by explaining none.
mkcorpus
rm "$FIX/scripts/check-no-game-assets.sh"
expect 2 "a missing guard rule table fails closed"

# 51. ...and the mirror cannot come back one path at a time: an ABSENT entry the guard
# already refuses is a second copy of the guard's answer, reported even though both
# places happen to agree today — agreement is not the property, one place deciding is.
mkcorpus
python3 - "$FIX/scripts/check-doc-index.py" <<'PY'
import sys
p = sys.argv[1]
text = open(p).read()
text = text.replace("ABSENT = {",
                    'ABSENT = {\n    "assets/originals/atlases/": "the hand-kept mirror this removed",',
                    1)
open(p, "w").write(text)
PY
expect 1 "an ABSENT entry the guard already refuses is reported"
expect_text 'redundant ABSENT entry: `assets/originals/atlases/`'

# 52. (#2559) a §N tied to an explicit document target must resolve to a numbered
# heading in that target; a missing heading fails rather than reading as prose.
mkcorpus
cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — see [live.md](live.md) §2 for the detail.

## 1. One
EOF
expect 1 "a missing section reference fails"
expect_text 'missing section: docs/live.md:3 cites §2'

# 53. ...and a section number that appears twice in the target is ambiguous, even
# when the reference is bare and names its own document.
mkcorpus
cat >"$FIX/docs/live.md" <<'EOF'
# Live

**Current** — see §1 for the detail.

## 1. One

### 1. Two
EOF
expect 1 "a duplicated section number is ambiguous"
expect_text 'ambiguous section: docs/live.md:3 cites §1'

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-doc-index: $checks case(s) — each rule bites, the clean corpus passes"
    exit 0
fi
echo "  ❌ check-doc-index: $failures of $checks case(s) failed"
exit 1
