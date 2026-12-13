# CLAUDE.md

**Read `AGENTS.md` first — it is the single source of agent instructions for this
repository.** Everything an agent needs is there: the documentation map, the
`docs/`-is-canonical rule, the claim/lease workflow, the delegation split between
`build` and `plan`, the issue-closure rules, and the gates to run before merging.

This file exists only for tools that look for `CLAUDE.md` specifically. It
deliberately duplicates nothing: a second copy of the instructions is a second
thing to keep true, and this repository has already paid for one — an unindexed
`research/` corpus that contradicted `docs/` on a cost figure by 2000x (#1897).

Two things worth knowing before you start, both of which cost time:

- **Every change needs a change record.** `bash scripts/workflow/chg-new.sh <issue> <slug> "<title>"`,
  then fill in Context and Approach. `scripts/check-chg-record.sh` fails without it.
- **`docs/` is the corpus.** A document not reachable from `docs/README.md` is
  invisible to the gates. New document, same commit.

If you find yourself editing an instruction that is not in `AGENTS.md`, it belongs
in `AGENTS.md`. This file is not the place to put it.
