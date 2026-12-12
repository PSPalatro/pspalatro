# CHG-1871-game-glossary

## A shared vocabulary for talking about the game

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

The corpus is ~125 documents and 30+ screen/system specs, and every term the
project uses is defined inline, in whichever spec needed it. That leaves a
reader to synthesise vocabulary across files to answer ordinary questions:

- what separates a **Stake** (difficulty tier) from a **Blind** (round target)
  from an **Ante** (round-number ladder) — defined across three specs, never
  contrasted in one place;
- **+Mult** (additive) vs **XMult** (multiplicative), and why joker arrangement
  makes the order load-bearing — `game-mechanics.md` §2 and `scoring.md` §5
  each state half of it;
- the eight joker **activation types**, which `jokers.md` §4 and `scoring.md` §3
  table separately.

Without one place to look, the same word carries two meanings in ordinary
writing: "hand" is both a play of cards and a poker-hand combination, and
"shop refresh" covers both the automatic per-round refresh and the paid reroll.

The cost is paid at review time, where a disagreement about a word becomes a
disagreement about the change.

## Approach

**Add `docs/design/glossary.md`** — one reference page, ~70 terms across game
flow, resources/economy, card types, jokers, shop/acquisition, UI vocabulary, and
colours. Two properties keep it from becoming a second source of truth:

- every row names the document that **owns the behaviour**, so the glossary
  defines language and never restates behaviour;
- where a term is a sub-case of another (small/big/boss blind; the activation
  types), it gets its own row rather than being nested inside a cell, so a term
  can be linked and searched on its own.

It closes with a **"terms to avoid"** table naming the specific ambiguities
above and the project's term for each — the part a reviewer actually needs.

**Move `docs/visual-style-guide.md` → `docs/design/visual-style-guide.md`.**
The file is indexed under the design/UI grouping but sat at the `docs/` root,
so every reference to it from inside `docs/design/` was a special case:
`check-doc-index.py` resolves backticked paths from the repository root, and a
`[[visual-style-guide]]` wiki-link from a `docs/design/` document reads as a
dead path. Rather than special-case the link or teach the checker
upward-relative resolution, the file moves to where its index row already
claimed it lived. 13 documents that linked it are updated.

Dated `docs/changes/` records naming the old path are left as written — they
record history, and the corpus gate exempts them deliberately.

## Tasks

- [x] Add `docs/design/glossary.md`
- [x] Move `docs/visual-style-guide.md` → `docs/design/visual-style-guide.md`
      (`git mv`, so history follows the file)
- [x] Update the 13 documents that referenced the old path
- [x] Register the glossary in `docs/README.md`; repoint the visual-style-guide
      index row at its new location
- [x] File the issue this record is keyed to (#1871)

## Verification

- [x] `python3 scripts/check-doc-index.py` exits 0 — 125 documents reachable,
      all marked, every link and backticked repo path resolves
- [x] `make -C tests/unit check-doc-index-selftest` passes (23 cases)
- [x] No `||` table-header rows in the new/edited files (the corpus gate does
      not validate table syntax, so a malformed table would render as garbage
      in Obsidian with nothing red — checked by hand and by grep)
- [x] No live document references the old `docs/visual-style-guide.md` path
- [ ] Build passes (`make clean && make`) — not run: docs-only, no `src/`
      change
- [ ] Tests pass (`make test`) — not run: same reason

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Two things cost time and are worth recording:

- **The corpus gate does not check table syntax.** The fuzzy-match patch tool
  doubled the leading `|` on six table rows across two index files, rewriting
  two pre-existing rows as collateral. `check-doc-index.py` passed throughout —
  it validates links and paths, not Markdown structure. A broken table is
  invisible to every gate in the repo. Worth considering a lint rule.

- **`execute_code` writes did not land in this worktree.** Scripted rewrites
  reported success and read back unchanged, three times, before `sed` was used
  instead. If a scripted edit appears to have no effect, verify with a direct
  read before assuming the content is already correct.

The glossary is deliberately not enforced by a checker. A term-drift rule would
need to parse definition tables out of Markdown and compare them against the
owning specs — more machinery than the problem warrants, and it would fail on
the cases where a spec has been updated but the glossary row has not.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
