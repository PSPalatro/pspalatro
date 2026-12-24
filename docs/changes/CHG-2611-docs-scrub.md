---
type: doc
status: done
area: project
tags: [chg, docs, scrub, portability, lint]
---

# CHG-2611-docs-scrub

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

#2611 decided that the whole corpus under `docs/` publishes, and that the change records
publish *scrubbed*: absolute paths become repo-relative or `<local>`, session and dispatch
ids are removed, and agent handles become role words (the Hermes handle becomes `build
agent`). Dates, issue ids, decisions and measurements stay. The record keeps its argument
and loses its coordinates. The same decision asks for the rule to be enforced once, by a
docs lint, "so the public repo stays clean by rule rather than by memory".

This branch is the execution half of that decision: the scrub, the lint, and the one-time
rewrite of the corpus. It decides nothing #2611 did not decide.

## Approach

**One rule table, two readers.** `tools/scrub_docs.py` holds the patterns and rewrites
tracked (and not-yet-tracked) text files under `docs/`. `scripts/check-docs-portable.py`
imports that module and reports its findings instead of writing them. The lint therefore
cannot drift from the scrub: a token the scrub rewrites is exactly a token the lint
refuses. A lint that disagrees with its scrub passes one and fails the other, and the
difference is invisible until someone is blocked.

**Four categories, the ones #2611 names.** `path`, `session`/`dispatch`/`agent`,
`handle`, and `owner` (the `Owner` cell of a change record is a handle in a fixed place,
not prose, so it is normalised there rather than by a global word-replacement that would
catch "the orchestrator" in a sentence).

**What the scrub deliberately does not touch.** It is a rule, not a regex that fires on
every `/`. `/dev/null`, `/usr/bin/env`, `/bin/bash`, `/opt/homebrew/bin/ppsspp` and `/etc/…`
are the same path on every machine, so they are not coordinates. A home-relative path
written with `~` means the *reader's* home and is not absolute. `/nonexistent` and
`/nonexistent/runtime` are fixture paths a record uses because they cannot exist, and are
allow-listed by name with that reason (printed by `--list`). Relative paths, dates, `#2611`,
commit shas and version strings are untouched.

**Wiring follows the shape already here.** `make check-docs` runs the corpus check and the
portability check; `make check-docs-portable` and `make scrub-docs` are the direct entry
points; `scripts/pre-commit-checks.sh` runs it hard (it is a seconds-scale Python scan) and
`scripts/pre-merge-check.sh` runs it as step 0h beside `check-doc-index.py`. The selftest is
`tests/unit/checks/docs-portable.mk`, so a new check is a new fragment and the pooled list
needs no edit (#2479). Not wired into the pre-push lane: that lane is seconds-scale and
two checks already; the commit lane is the moment a record is written.

## Tasks

- [x] `tools/scrub_docs.py` — the rule table, `--check` (report only, exit 1), `--list`,
      `--root` for fixtures; reports per-file category counts and the totals, and is
      idempotent (a second run reports `0 changed, 0 token(s)`).
- [x] `scripts/check-docs-portable.py` — the lint; names `file:line: category: token` and
      the suggested replacement.
- [x] `make scrub-docs`, `make check-docs-portable`; `check-docs` now runs both.
- [x] `scripts/pre-commit-checks.sh` step 7 and `scripts/pre-merge-check.sh` step 0h.
- [x] `tests/unit/check_docs_portable.sh` + `tests/unit/checks/docs-portable.mk` — clean
      fixture not refused, leak refused and named, `--check` writes nothing, scrub
      rewrites all four categories, second run is a no-op.
- [x] One-time scrub applied to the corpus (`make scrub-docs`).
- [x] Change record + row.

## Verification

Measured on this branch at `c5ab8467`. The scrub totals were re-measured against the
base commit (`33d3b566`) after the commit, by re-running `tools/scrub_docs.py --check`
over a checkout of that tree — the first pass counted them in a working tree that was
not the committed one:

| measure | value |
|---|---|
| text files scanned under `docs/` | 793 (791 on the base commit; this record and its row are the other 2) |
| files changed by the scrub | 564 (a second run reports `0 changed, 0 token(s)`) |
| files in the branch diff | 576 — 567 under `docs/` (the 564 above, plus this record, its row, and `WORKFLOWS.md`) |
| tokens rewritten | 1133 |
| `make check-docs-portable` | rc 0, `793 file(s) under docs/, no local path, session id or agent handle` |
| `make check-docs` | rc 0 (`148 document(s) reachable … every backticked repo path resolves`) |
| `make edit-gate` | rc 0 — `verdict: ok`, build ok, 0 suites (nothing outside `docs/` moves a test) |
| `make landing-gate` | rc 0 — `A: ok` 5 of 5 core screens matched (327 s), `B: ok` 1 of 1 boot case, `C: ok` CI `DISABLED` as expected; 411 s |
| `make -C tests/unit run` | rc 0 |
| deliberately bad fixture (`tests/unit/check_docs_portable.sh` case 2) | lint rc 1; names the file and each offending token — a home-directory path, a scratch-log path, a dispatch id and an agent handle — with its replacement |

Tokens by category, as the scrub reports them:

| category | n | what it was |
|---|---:|---|
| handle | 963 | the Hermes build handle 957 → `build agent`; the OpenCode handle 2 → `plan agent`; the owner's handle 2 → `owner`; the art-director handle 1 → `art director`; one more agent handle 1 → `<agent>` |
| path | 86 | home directories 37 (the account-named root → `<local>/…` or repo-relative); scratch 47 (45 under the platform temp root, 2 under its `/private` alias); 2 more glued to a compiler option (`-I`, `-L`), where the flag is kept and only the path rewritten |
| owner | 45 | `work-horse` 20, `orchestrator` 13, `agent-e` 6, `scotthawes` 3, `OpenCode (this session)` 1, `hindustanis` 1, `graphics-programmer` 1 → `<agent>`, `plan agent` or `owner` |
| agent | 22 | dispatch labels such as `<agent>`, `<agent>`, `<agent>`, `<agent>`, and short prose labels (`agent` followed by one to three characters) → `<agent>` |
| dispatch | 15 | the Hermes dispatch prefix plus eight hex characters → `<dispatch>` |
| session | 2 | a Herdr worktree name (`worktree-` + three words + hex) → `<session>` |

The branch diff is 576 files, 567 of them under `docs/`. 542 of the 564 scrubbed files
sit under `docs/changes/`: 505 record bodies (of the 559 the base commit tracks — this
one makes 560), 36 `rows/*.row` files, and `docs/changes/INDEX.md`. The other 22 are 7
audits, 5 project docs, 3 archive pages, 2 design docs, one each under `testing/` and
`qa/`, `STATUS.md`, `feature-parity.md`, `animation-requirements.md` and
`font_test_research.md`. That is why the review samples rather than reads.

### Closed after review: the path glued to its option

The first rule required whitespace, a quote or punctuation in front of the `/`
(`(?<![\w.:/~-])/…`), which a path glued to the option that takes it does not have:
the include and library flags in `docs/font_test_research.md` sat directly against the
account's home directory, and were left there — two absolute local paths in a
public-bound corpus. The review of this PR found it; it was a rule gap, not a
decision — a fenced block was never involved.

The rule now matches an optional getopt flag before the path
(`(?P<flag>-[A-Za-z][A-Za-z0-9+_.-]*)?/…`), keeps it, and rewrites only the path, so the
compile recipe still runs with the reader's own SDK directory. The boundary stays
narrow: the character before the dash must still be a non-word character, and the flag
must start with a letter — `and/or`, `src/Users/manual.md`, `pre-/tmp/x`,
`https://host/Users/x` and the already-scrubbed `-I<local>/…` are all still not
findings (they are case 1 of the selftest, which must pass unchanged). A long-form
option attached with `=` needed no new rule: `=` was already a boundary.

Measured after that change: `2 token(s) (path 2)` in one file, `793 file(s) scanned,
0 changed, 0 token(s)` on the re-check. The fixture is case 6 of
`tests/unit/check_docs_portable.sh`: refusal names both tokens with the flag, and the
scrubbed form is `-I<local>/pspdev/psp/sdk/include`.

## Categories the decision does not cover — reported, not silently resolved

1. **Absolute paths inside a fenced command a reader must run.** `docs/project/GIT_WORKFLOW.md`
   carries a `git worktree add` recipe rooted in the platform temp directory, and records
   carry `unzip -d` into such a directory. These are absolute paths, so the scrub applies —
   they become `<local>/` plus the same tail, and the command still runs once the reader
   substitutes a directory. This is the rule as decided, but it changes a *recipe*, not only
   a citation, so it is called out here.
2. **Home-relative paths written with `~`** (the most common local path in the corpus, in
   the `GOLDEN_RUNTIME=` commands) are **left alone**. `~` is not absolute and resolves to
   the reader's own home, so it leaks nothing. If #2611 meant "no local path at all,
   including `~`", that is a second decision, not this scrub's.
3. **Branch names carrying an agent prefix.** `docs/audit/branch-reclamation-*.md` and
   `docs/audit/UNMERGED-BRANCH-TRIAGE-2026-10.md` list branches whose first path segment is
   a session label (`agent-` + letter/digit, then `/issue-<N>`). The prefix is a session id,
   so the scrub rewrites it to `<agent>/issue-<N>`; the issue number still identifies the
   branch, but the literal ref is no longer reproducible from the table. A branch name is
   arguably a repository fact rather than a coordinate — the opposite call is one line in
   the rule table if that is preferred.
4. **Pids and run ids inside directory names.** A recorded `pid 38556` (CHG-1576) and a
   PPSSPP game directory carrying `-t_9516f40d` (PERF-RESEARCH-2026-09-07) are neither
   session nor dispatch ids; they are left. The second looks like a test-run id and may
   deserve a fifth rule.
5. **`docs/images/` is untouched.** The three PNGs belong to the [Landing] ticket, not this
   one. No text file was skipped: the only non-text tracked files under `docs/` are those
   three PNGs (`docs/images/`), one wireframe PNG (`docs/architecture/`) and a `.gitkeep`.
6. **The file `docs/audit/UI-ASSET-PIPELINE-2026-09-10.md` contains one literal NUL byte** (a
   C excerpt, an escaped zero written as a raw byte). It is text and was scanned, but a
   `git grep` calls it binary, and a scrubber that skipped files containing NUL would have
   silently passed over it. Noted so the next binary heuristic does not.

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` — the docs check row now names the portability check
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Reviewing a 563-file diff.** Read these, in this order, then sample:

1. `tools/scrub_docs.py` and `scripts/check-docs-portable.py` — the whole rule, and the
   only two files where a mistake is systematic rather than local.
2. `tests/unit/check_docs_portable.sh` — the five cases that say what "correct" means.
3. `docs/project/GIT_WORKFLOW.md` and `docs/feature-parity.md` — the two non-record
   documents the decision names by hand (#2611 items 2 and 3), including one fenced command.
4. `CHG-2112-…`, `CHG-2114-…`, `CHG-1392-…` — the four categories in one record each
   (`<agent>` in a path, a dispatch id, a bare `<local>` root).
5. A random sample of ten records. `git diff -U0 | shuf` is not stable, so sample by
   directory instead — `git diff -- docs/changes/CHG-1[0-4]*` covers early, hand-written
   records, which read differently from the scaffold-generated ones.

**What a reviewer should not expect.** No line was reflowed: the rewrite is in place, so a
long line stays long. The only lines that change are the ones carrying a token, plus the
two gate scripts, the Makefile and the new files.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
