---
type: change
status: archived
area: project
tags: [chg, prefix,less,code,locations]
created: |
---
> **Citations are as-of this record's date.** Several `file:line` references below name code
> that has since moved or been removed — that is what the record is about. They are not stale
> references and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-1613-prefix-less-code-locations

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1611 gave check 6 a line half, but only for a location that carries a directory prefix
(`src/game.c:120`). A location written as a bare basename plus a line — `input_shop.c:371` — matched no
rule at all: check 6's pattern is prefix-anchored, and the dead-path rule needs a token it recognises as
a path, so both halves of the citation were unread. The issue filed against that gap measured 361 of
them and five past EOF; this branch is that follow-up.

Measured on the branch base (`github/main` at `7faaf672`, 2026-09-19) with the issue's own regex, live
documents only (`docs/` outside the three dated-record corpora, plus the root `*.md`):

| Measurement | Count |
|---|---|
| Backticked `<basename>.<ext>:<line>` locations | **361** |
| …whose basename resolves to a file in the tree | 242 (55 distinct names) |
| …whose basename is nowhere in the tree | 117 — 114 of them `.lua` names from the LÖVE sources (`card.lua` ×64, `game.lua` ×15, `common_events.lua` ×13, …), 3 `.c` names a dated audit abbreviated |
| …past EOF of the file the basename resolves to | **4** — the defect |
| …whose basename names two files at once | 2, both `main.c` (`src/main.c`, `sprite_poc/main.c`) |

The four, all in `docs/design/specs/vouchers.md`, all `input_shop.c` (that file has 280 lines):

| Document | Cited | Why it failed |
|---|---|---|
| `docs/design/specs/vouchers.md:218` | `input_shop.c:412-416` | 416 is past EOF of the only `input_shop.c` in the tree; the Petroglyph hand penalty it describes is `case VOUCHER_TYPE_HIEROGLYPH_PLUS:` in `src/events_actions_shop_buy.c` |
| `docs/design/specs/vouchers.md:422` | `input_shop.c:412-416` | the same range in the bugs-vs-wiki table |
| `docs/design/specs/vouchers.md:477` | `input_shop.c:371` | 371 is past EOF; the `reroll_cost = 5 - 4` it describes is `case VOUCHER_TYPE_REROLL_SURPLUS_PLUS:` (unreachable) and `case VOUCHER_TYPE_REROLL_SURPLUS:` in the same function |
| `docs/design/specs/vouchers.md:489` | `input_shop.c:412-416` | Gap 7, restating §3g |

The line numbers were not merely stale: no voucher effect is applied in `src/input/input_shop.c` at all.
`game_shop_buy_voucher()` (`src/game_shop.c`) charges the money and dispatches
`AUTOMATED_EVENT_BUY_VOUCHER`; every effect is applied by `automated_event_buy_voucher()` in
`src/events_actions_shop_buy.c`. So the repair is a re-check of the claim against that function, not a
number swap — the same shape as #1611's `src/sidebar.c:381-387`, one level down.

## Approach

1. **Repair each finding by symbol.** §3g now names `automated_event_buy_voucher()` and the two `case`
   labels it means, the bugs-vs-wiki row names the function, and Gap 7 does the same. No replacement
   line number is introduced, so none of the four can go stale again.
2. **Re-check the prose each citation was carrying, which is where the real defect was.**
   - Petroglyph: the code applies `-1 hand` where the wiki (and the spec) say `-1 discard`. Re-verified
     against the wiki (`Petroglyph`: "-1 Ante, -1 discard each round"); the claim stands, and its
     citation now points at the case that licenses it.
   - The adjacent bullet claimed buying both vouchers "reduces hands by 2". It removes **3**: Petroglyph
     is bought with `vt` 29, which the switch reads as `base_type` 13 and routes through
     `case VOUCHER_TYPE_HIEROGLYPH:` with `is_upgrade` set, so the hand penalty lands twice (the
     dedicated `case VOUCHER_TYPE_HIEROGLYPH_PLUS:` is unreachable for the same reason the reroll one
     is). Corrected, and the bugs-vs-wiki row's "Current Code" cell now says `-2 hands`.
   - Gap 5's two paragraphs contradicted each other: the first had the upgrade path missing the $4
     discount and "entering `VOUCHER_TYPE_CRYSTAL_BALL_PLUS` cases incorrectly", the second concluded
     "no functional bug, but dead code". The second is right — the base case sets
     `reroll_cost = is_upgrade ? 5 - 4 : 5 - 2`, so Reroll Surplus leaves rerolls at $3 and Reroll Glut
     at $1, which is what the wiki says. The gap is the dead `*_PLUS` case, and the entry now says only
     that.
   - §7a's source map had the effect half at `game_shop_buy_voucher()`; it now splits charge/dispatch
     from effect, and `src/events_actions_shop_buy.c` joined the header's `**Source:**` list.
3. **Gate the class rather than state it.** `BARE_LOCATION` reads a basename plus a line, and the file
   half is resolved by looking the basename up in the tree (`basename_index()`, skipping `.git`,
   `build/` and the unpacked `Balatro V0.11/` so the verdict does not depend on whether a machine has
   run `scripts/unpack_all_love.sh`). Three cases, three decisions:
   - **the basename resolves** → the line must be inside the file, exactly the bound #1611 asserts for a
     prefixed token;
   - **the basename names no file** → skipped. It is not a repo path: `card.lua:64` is the reference
     game's source, and 114 citations of that shape are correct as written. Neither the issue's option
     (a) nor "gate everything" can be right here without an allow-list of LÖVE names to maintain;
   - **the basename names more than one file** → bounded against **all** of them (the line has to be
     inside at least one) rather than skipped as the issue's option (a) suggested. That is not a looser
     rule, it is the same monotone one: it cannot fire on a file that has the line, it fires only when
     no file of that name does — the state a reader cannot recover from whatever was meant — and it
     needs no uniqueness assumption about the tree. `main.c:900` fails
     (`past the end of every file with that name (sprite_poc/main.c 280 lines, src/main.c 728 lines)`);
     `main.c:8` passes.
4. **The limits are stated where the rules live** (`scripts/check-doc-index.py`, header, LINE NUMBERS):
   the post-change measurement (352 in the live corpus: 238 resolving, 114 LÖVE names), what happens to
   each of the three cases above, and what stays invisible — a bare `:123` continuation that gives no
   path of its own, a location written without backticks, a basename this tree does not have (there is
   nothing to bound it against), and an extension outside `.c .h .lua .py .sh .md`.
5. **Two adjacent repairs the decision made cheap**, both pure disambiguation with no line-number
   change, and both now bounded by check 6 as prefixed tokens: the 2 ambiguous `main.c` citations
   (`docs/ORIENTATION-v1.6.md:109` save-on-exit, `docs/roadmaps/v1.6.md:132` `audio_set_enabled(false)`
   — `sprite_poc/main.c` contains neither symbol, so `src/main.c` is what both meant), and the 3 `.c`
   names `docs/design/animation-coverage-2026-09-15.md` abbreviated (`spectral.c`, `shop_buy.c`,
   `tarot.c` — never real paths in any commit; the files are `src/events_actions_{spectral,shop_buy,
   tarot}.c` at the audit's own baseline `1423c2e1`). With those five, the live corpus has no bare
   location left whose file half is ambiguous or unresolvable-by-typography, so the skip cases are a
   net rather than an exemption.
6. **`tests/unit/check_doc_index_selftest.sh` grew five cases (21 total)**: prefix-less past EOF
   (fails, naming the file and its length), prefix-less inside the file (passes), a basename the
   fixture does not have (passes — nothing to bound), an ambiguous basename with the line inside one
   candidate (passes) and one past every candidate (fails).
7. **The gate text follows the rule**: `docs/README.md`'s "Adding or moving a document" step 3 and the
   `make check-docs` comment in `docs/project/WORKFLOWS.md` both say what check 6 now covers.

## Tasks

- [x] The four stale prefix-less citations repaired by symbol, with the prose they carried re-checked
      (Petroglyph `-1 discard` claim kept; the "frees 2 hands" arithmetic corrected; Gap 5 reduced to
      the dead case; §7a's source map split into charge/dispatch/effect)
- [x] `scripts/check-doc-index.py`: `BARE_LOCATION`, `basename_index()`, the bound in check 6, header
      `LINE NUMBERS` rewritten with the measurement and the three cases
- [x] `tests/unit/check_doc_index_selftest.sh` cases 17–21
- [x] `docs/README.md`, `docs/project/WORKFLOWS.md`, `scripts/pre-merge-check.sh` step 0h updated
- [x] The 2 ambiguous `main.c` and 3 abbreviated `.c` citations disambiguated

## Verification

- [x] `python3 scripts/check-doc-index.py` — clean on the branch (90 documents reachable); it is
      **red** when pointed at the base tree (`--root` at `7faaf672`), naming the two distinct citations
      in `docs/design/specs/vouchers.md` (`input_shop.c:412-416`, `input_shop.c:371`)
- [x] `bash tests/unit/check_doc_index_selftest.sh` — 21 cases, each rule driven to failure
- [x] The issue's own repro script re-run on the changed tree — no output (361 → 352 citations, 0 past
      EOF, 0 ambiguous)
- [x] The new rule driven by hand against this tree, on the real document, with the bytes written back
      byte for byte rather than reverted with `git checkout` (which would have discarded uncommitted
      work): `game_data.c:9999` → `stale line: … past the end of src/game_data.c (the file has 587
      line(s))`; `main.c:900` → `… past the end of every file with that name`; `game_types.h:100` →
      silent. It also caught the stale example this change's own `docs/README.md` edit had introduced
      (`input_shop.c:371` in prose), which is now `input_shop.c:232` — a real line.
- [x] `bash scripts/check-context.sh`, `make check-docs`, `bash scripts/check-chg-record.sh`
- [x] `make test` (host unit suites); `bash scripts/pre-commit-checks.sh` fast lane
- [ ] Full `make pre-merge-check` PSP build — not run: docs, one checker, one self-test and two doc
      comments; no C or asset file changed

## Context sync

- [x] Yes — updated:
  - [x] `scripts/check-doc-index.py` (its header is where the rules are documented)
  - [x] `docs/README.md` — the "Adding or moving a document" step 3 names the new coverage
  - [x] `docs/project/WORKFLOWS.md` — the `make check-docs` comment names it
  - [x] `scripts/pre-merge-check.sh` — step 0h's pass/fail lines name it
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Where the count moved, and why the issue's own table said five.** The four findings above are what
the issue's repro script prints on the base tree today (its bullet list enumerates four, its summary
table says five); the same script on the merged tree prints nothing. The 117 → 114 no-basename count is
the three `.c` names disambiguated in step 5, and 361 → 352 is those three plus the four repairs plus
the two `main.c` prefixes, each of which leaves the bare class.

**What this rule still cannot see**, stated in the checker header rather than implied: a bare `:123`
continuation that gives no path of its own (`docs/ORIENTATION-v1.6.md` leans on that form heavily —
`src/save.c` (commit dance :124-146) …); a location written without backticks; a basename this tree does
not have (the 114 LÖVE names — there is nothing to bound, and gating them would need an allow-list of
the reference game's files); an extension outside the six read; and, as with the prefixed form, a line
that still exists but has moved, or that no longer holds the code it was cited for. It is a bound, not a
locator.

**Why the skip cases are not exemptions.** A basename that names no file is skipped because it makes no
claim this tree can adjudicate — the reference game's `card.lua` is not a repo path, and a checker that
called 114 correct citations defects would be turned off within a week. A basename that names two files
is not skipped but bounded, because there is an assertion available that does not need to know which was
meant. Neither case is left in the corpus: the two that existed were repaired in this change.

**CHG-1611 is left as written.** It is a merged record in a dated-record corpus, and #1611's own Notes
were accurate when they were written (the prefix-less form was not in scope). The limits that matter for
the shipped gate live in `scripts/check-doc-index.py`'s header, which this change updates, and here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
