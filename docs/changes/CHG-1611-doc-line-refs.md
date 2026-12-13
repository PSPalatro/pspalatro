---
type: change
status: archived
area: project
tags: [chg, doc,line,refs]
created: |
---
> **Citations are as-of this record's date.** Several `file:line` references below name code
> that has since moved or been removed — that is what the record is about. They are not stale
> references and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-1611-doc-line-refs

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1563 gated every whole backticked repo path in a live document, and said in the checker's
header that a code span carrying a line suffix was out of scope: `src/game.c:120` is a code
*location*, and a stale line number points at the wrong code rather than at no file. What that
left unasserted was not one class but two — a suffixed span is a path reference *and* a claim
about a line, and check 6's pattern required the closing backtick immediately after the path, so
neither half was read.

Measured on the branch base (`github/main` at `5fd59aa1`, 2026-09-19) with the issue's own regex,
live documents only (`docs/` outside the three dated-record corpora, plus the root `*.md`):

| Measurement | Count |
|---|---|
| Backticked `path:line` spans | **167** |
| Live documents carrying them | 24 |
| Distinct files cited | 55 |
| Defective citations | **3** — one naming a file this repository has never contained, two past the end of the file they name |

The three, all repaired here:

| Document | Cited | Why it failed |
|---|---|---|
| `docs/ORIENTATION-v1.6.md:162` | `src/sidebar.c:381-387` | `src/sidebar.c` exists in no commit; the sidebar is `src/ui/sidebar.c`, and the xMult display the audit meant is `ui_update_sidebar_data()`'s case 15 |
| `docs/design/specs/decks.md:444` | `src/ui/ui.c:1790-1793` | the file has 1485 lines, and `src/ui/ui.c` holds no `g_deck_configs[]` reference at all — the collection detail pane is `ui_coll_build_detail()` in `src/ui/ui_builders.c` |
| `docs/design/specs/vouchers.md:397` | `src/input/input_shop.c:272-535` | the file has 280 lines; 535 was past EOF when the spec was written, so the claim was never true — the buy is `game_input_update_shop_voucher()`, the effect `game_shop_buy_voucher()` |

While verifying the second of those, a fourth was found and fixed in the same sentence: the run
setup half of the same claim cited `src/draw_ui.c:340-341`, which resolves but was pointing at the
tail of the *spectral* branch, eight lines above the deck branch it described. That is the class
the new rule below cannot see, and it is why the sentence now names symbols rather than lines.

## Approach

1. **Repair each finding by symbol, not by line.** A symbol survives a reformat; a line number does
   not. Every repair names the function that does the job (`ui_update_sidebar_data()`,
   `ui_coll_build_detail()`, `ui_update_run_setup_data()`, `game_input_update_shop_voucher()` +
   `game_shop_buy_voucher()`) instead of a fresh line number, so the reference is not stale again
   the next time those files are edited above it.
2. **Check 6's pattern gained the optional `:NNN` / `:NNN-MMM` suffix**, so a code location is read
   as one token with two halves. The file half goes through the rules that already existed — it
   resolves, or it is in `ABSENT` *and* the line says why — and the line half is compared against
   the file's length: a citation past the end of the file it names is
   `stale line: … cites \`src/ui/ui.c:1790-1793\`, past the end of src/ui/ui.c (the file has 1485
   line(s))`.
3. **Why a bound and not a locator — the rule the issue asked to argue, and why not the other
   shape.** The objection to gating line numbers is real but narrower than it looks: it is an
   objection to *locating* code, because every edit above a citation drifts it, so a gate for that
   would fire on commits that changed nothing about the document and teach contributors to bypass
   the lane. *Bounding* the citation does not have that property. The assertion here is `line ≤
   file length`, which is monotone: it moves only when the cited file stops having the line at all,
   and that is the state a reader cannot recover from — the file the document points at no longer
   contains what it promised. That is exactly the shape the issue found (one past-EOF range that
   was never true, one file that never existed, one range the file has since outgrown). It is
   therefore a hard gate, with no tolerance: a tolerance would make the bound say something it does
   not mean, and a tolerance is not needed to keep it quiet — after these repairs the closest
   surviving citation to the end of its file is 11 lines
   (`docs/animation-requirements.md:521-524` in a 535-line file), so the rule fires only when a
   cited file loses its tail.
   The other shape — gate the file half only, and take line numbers out of prose — was rejected as
   *solely* that: it would have caught one of the three findings, and the second finding is a spec
   whose evidence column is a line range. Dropping line numbers is the right default where a symbol
   will do, and the checker's header now says so, but it is guidance rather than a rule, because a
   legitimate location ("`src/save.c:110-111`") is useful and the corpus is full of them.
   The limits are stated where the rules live (`scripts/check-doc-index.py`, header, LINE NUMBERS):
   a line that still exists but has moved is invisible to this, as is a bare `:123` continuation
   that gives no path of its own, and a location written without backticks.
4. **`tests/unit/check_doc_index_selftest.sh` grew four cases (16 total)**, all against the
   throwaway fixture: a suffixed span whose file is dead (the `src/sidebar.c` shape — the file half
   of a suffixed span was unchecked before this change), a citation whose start line is past EOF,
   a range whose end is past EOF with its start inside (the `input_shop.c:272-535` shape), and a
   citation inside the file passing, so the new rule is a bound rather than a ban.
5. **The gate text follows the rule**: `docs/README.md`, `docs/project/WORKFLOWS.md` and
   `scripts/pre-merge-check.sh` step 0h all say what check 6 now covers.

## Tasks

- [x] The three stale citations repaired by symbol, plus the mis-pointed `draw_ui.c` range in the same sentence
- [x] `scripts/check-doc-index.py` check 6 reads the line suffix; header gained the LINE NUMBERS section
- [x] `tests/unit/check_doc_index_selftest.sh` cases 13–16
- [x] `docs/README.md`, `docs/project/WORKFLOWS.md`, `scripts/pre-merge-check.sh` step 0h updated

## Verification

- [x] `python3 scripts/check-doc-index.py` — clean on the branch (90 documents reachable)
- [x] `bash tests/unit/check_doc_index_selftest.sh` — 16 cases, each rule driven to failure
- [x] The issue's own repro script re-run on the changed tree — no output (167 → 164 citations, 0 defective)
- [x] Both new failure modes driven by hand against this tree: `src/ui/ui.c:9999` fails with
      `stale line: …`, `src/nowhere.c:1` fails with `dead path: …` (the file half of a suffixed
      span, which check 6 could not see before), a valid `src/main.c:661` is accepted; the document
      was written back byte for byte, not reverted with `git checkout`
- [x] `bash scripts/check-context.sh`, `make check-docs`, `bash scripts/check-chg-record.sh`

## Context sync

- [x] Yes — updated:
  - [x] `scripts/check-doc-index.py` (its header is where the rules are documented)
  - [x] `docs/README.md` — the "Adding or moving a document" step 3 names the new coverage
  - [x] `docs/project/WORKFLOWS.md` — the `make check-docs` comment names it
  - [x] `scripts/pre-merge-check.sh` — step 0h's pass/fail lines name it
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Why the line half was worth gating at all.** The tempting reading of the issue is that a line
number is too unstable to assert, so the honest move is to drop line numbers and check only the
file. But a *file*-only rule would have left two of the three findings in place, and the class it
misses is the one a reader feels: a citation that promises a line the file does not have. The
bound catches both halves of what a reader can verify without leaving the document, and leaves the
half nobody can verify (whether the line still holds the same code) to prose that names a symbol.

**Where the suffixed-span blindness actually bit.** `src/sidebar.c:381-387` had been through
#1563's sweep untouched, because the sweep's own regex required the closing backtick right after
the path: the span matched no rule at all, so the filename that no commit ever contained survived a
change whose whole subject was filenames that resolve to nothing. A class stated as out of scope in
a header is invisible until something measures it — which is what the issue did.

**What this still cannot see.** A line that exists but has moved (see above); a bare `:123`
continuation that gives no path of its own — `docs/ORIENTATION-v1.6.md` uses that form heavily
(`src/save.c` (commit dance :124-146) …); and a location written without backticks.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
