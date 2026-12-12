---
type: change
status: archived
area: project
tags: [chg, golden,source,drift]
created: |
---

# CHG-1600-golden-source-drift

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1600 |

## Context

#1600 asked one question and declined to answer it in the change that raised it: a golden whose anchor predates commits that touch the code drawing **its own screen** is *presumed stale* — should that fail the build?

What #1534 had already settled, and what it had not: the sweep includes every screen, the harness exits on the pixel ratio, CI runs the comparison but the CI step **SKIPs** without the licensed `.love` archive, so the only pixel verdict happens in a checkout with a runtime and nothing tracked whether anyone had run it. The substitute is the **anchor** — it must exist here and be reachable from the integration line, its age is printed on every run, every recorded screen must be in the sweep, and the record's tolerance/seed must be the harness's. All of that is git-only, so it runs in CI.

An age is an inference, and it is not the one that matters. What matters is whether the code that draws the screen moved since the frame was taken. `settings` proved the difference: it was 49% wrong (2,616 px over tolerance, max channel diff 212) and the culprit was `5c26290d`, #1571's `Play`/`Discard` label, which landed **without a re-record**. Its anchor was 121 commits behind and that number was in the log — but so were 120 commits that did not matter, and the commit that did was not named anywhere.

## Approach

**The decision: report, do not gate.** The commits since each anchor that touch that screen's declared sources are named, with the re-record command, on every run, and the run stays green.

Why not a hard failure: the only thing that clears it is a re-record, and a re-record needs a runtime CI does not have. A hard gate would therefore be red for any PR touching a screen's code, with no CI-side action that could ever turn it green — the project's own alternatives are to waive it every time (a waiver file with reasons, the `UBSAN_WAIVERS` pattern) or to stop pushing UI work. Turning that into a required part of every UI PR is a process decision, and it is not made here. Option 1 remains the honest end state if the project pays that cost; this record is the point at which it was declined, with the reason.

**The per-screen source map.** `golden.json` gains `"sources": [...]` per screen: the files whose change moves that screen's frame. It is curated, not derived — the port's draw path is not statically the screen's file — and the rule for admission is *specificity*: a file belongs to a screen when its change moves that screen and not the whole set. `src/graphics.c`, `src/ui/ui.c`, `src/ui/ui_common.c`, `src/draw_core.c`, `src/draw_stage_bg.c` and `src/bg_tune.c` are deliberately absent: they draw every screen's frame at once, so attributing one to a screen says nothing and would print the same list once per screen. That is a stated blind spot, not an oversight — it is named in the checker, in `golden.json` (`sources_note`), and in `tests/integration/golden/README.md`. All nine recorded screens declare a list, including the `cashout` screen #1604 added while this was in flight (it is `GAME_SUBSTAGE_INGAME_WON`, so it carries the ingame list plus `src/ui/ui_cashout.c`).

**Two failures, and no third.** A record that declares no sources, or a source that names nothing in this tree, **fails**. Both would otherwise be silent: a screen with no list prints nothing, and a list naming a file that was renamed away prints "0 commits since its anchor touch it" — a missing report reads exactly like a clean one. The drift verdict itself never fails.


**What the checker does, in order.** It validates every screen's `sources` (present, a non-empty list, each entry a repo-relative path that exists here); then, per screen, it reads `git log --no-merges <anchor>..<integration> -- <sources>` and prints the count with up to five `sha subject` lines and the re-record command. `--no-merges` because a merge rarely changes content and the commit it brought in is listed on its own. Empty output is printed as a fact ("0 commits since its anchor touch its declared sources"), because that is the sentence a reader acts on.

**The re-record command is the one the Makefile forwards.** Both the ledger's oldest-anchor note and every drift line print `make golden-update GOLDEN_UPDATE_ARGS='--screens "<screen>:<index>"'`, built from the recipe's own variable and from `GOLDEN_ALL_SCREENS`' index for that screen — the form #1602 landed after the first version of that instruction re-recorded every screen.

## Tasks

- [x] `sources` per screen in `tests/integration/golden/golden.json`, with `sources_note` stating what the map is and what it leaves out
- [x] Validate the map (missing, empty, non-list, outside the tree, names nothing here) — fail
- [x] Name the commits since each anchor that touch the screen's sources — report, never fail
- [x] Print the re-record command from the recipe's own forwarding variable, the same derivation the ledger uses
- [x] Selftest arms for both directions, and for the directory case
- [x] `AGENTS.md` golden bullet and `tests/integration/golden/README.md` document the map and the report
- [x] `CHG-1600` (this record) states the decision and the reason it was not taken as a gate

## Verification

- `python3 tests/unit/check_golden_fixtures.py` → **rc 0** on this tree (`github/main` @ `fb979f37`), every declared source present, and **9 of 9 screens reported presumed stale**: `ingame` and `shop` 16 commits since their anchors, `blinds` 15, `menu` 8, `run_setup` 3, `cashout` 2, `title`/`credits`/`settings` 1 each. The reporter is not idle and not uniformly noisy either: the one-commit floor on five screens is `9660aa02`, #1334's screen-lifecycle refactor, which touched every screen's own file — a change of that shape *is* a reason to re-record all of them, and the report says which commit made it so.
- **The live instance, driven in both directions.** Two synthetic records, the *same* anchor and the *same* frame, differing only in their declared list; the window is `9660aa02^..github/main`, which contains #1571's `5c26290d` (#1534's by-hand attribution) and #1334's refactor. Declaring `src/ui/ui_settings.c`: `1 commit(s) since its anchor touch its declared sources — PRESUMED STALE`, **rc 0**. Declaring `src/draw_deck_info.c` — in the ingame list, untouched by that window — the same record prints `0 commits since its anchor touch its declared sources`. The report tracks the declared list, not the anchor's age; that is the difference between #1600 and #1534.
- `bash tests/unit/check_golden_fixtures_selftest.sh` → **38 checks, 38 passed** (28 before this change). New arms: the control record reports no stale screen; a moved source is reported, exits 0, names the commit and prints the command the Makefile actually forwards; a screen with no `sources` fails; a source naming nothing in this tree fails; a declared directory is accepted. `mk_scratch` (#1606's throwaway checkouts, cloned `--no-checkout`) now stages the record's declared source, so the #1606 arms still judge resolution rather than the sources check.
- `make -C tests/unit check-golden-fixtures check-golden-fixtures-selftest check-golden-json-style` → green through the Makefile wiring; the record is clang-format 22.1.8 clean and `clang-format(writer output)` is byte-identical to the committed fixture (6,782 B).
- `bash scripts/check-chg-record.sh` → `change record ok`; `make check-docs` → `docs corpus ok`.
- **Not verified, and not verifiable here:** no frame was compared against any build — `make golden-test` in a worktree with a deployed runtime remains the only pixel verdict. And the presumption is a heuristic at file granularity: `menu`'s eight commits include three build-number commits (`80e1d41d`, `447426a5`, `dd0e0097`) whose pixels the tolerance absorbs. That is the cost of a curated file map, and the reason this is a report — a gate would have to waive it.

## Context sync

- [x] `tests/integration/golden/README.md` — `sources` added to the file/field tables, with the curation rule and the blind spot
- [x] `tests/integration/golden/golden.json` — `sources_note` says the same thing where the map itself lives
- [x] The checker's docstring carries the decision and its reason, so the next reader does not have to re-derive it
- [ ] `AGENTS.md` — **not applied**: that file is guard-protected and the write needs a human. The sentence to add to the golden bullet is in Notes below, verbatim.

## Notes

- **The blind spot, stated plainly:** a change to `src/graphics.c`, `src/ui/ui.c`, `src/ui/ui_common.c`, `src/draw_core.c`, `src/draw_stage_bg.c` or `src/bg_tune.c` moves every screen's frame and is attributed to none of them. Adding one of those to every screen's list was measured and rejected: `src/ui/ui.c` alone has 11 commits since the oldest anchor, so the report would print the same block once per screen and stop being read. The lead that closes it is a *shared* list printed once; it needs a second field and a second window (which anchor?) and is not in this change.
- **The retired-form paragraph in #1600 is now wrong, and this record supersedes it.** It says all nine anchors carry the "retired `v0.14.2-<distance>-g<sha>`" form. #1607 established the opposite: `git describe --tags --always` is exactly what the capture harness writes, and `v<count>_<sha>` (what `make version` prints) is the form the recorder never produces. So nothing is stale about the anchor strings, and the ledger's "only their shas are judged" wording stands. Re-recording a screen rewrites its string as a side effect, which is what moved `settings` to `v0.14.2-926-g4f2652c3` — still the describe form.
- **If the project later wants the hard failure (option 1):** it needs the source map (this change), a waiver file with reasons for edits that do not move pixels — the class `menu`'s build-number commits and any text-length change belong to — and a decision that a UI PR cannot go green without a local runtime run. The checker is one `rc |= fail(...)` away from it; that line is deliberately absent, and this record is where it was declined.
- The commit names the report prints are `--no-merges`, so a change that arrived through a merge is named by the commit that made it, not by the merge.
- **`AGENTS.md` bullet, for a human to apply** (the file is guard-protected, so this change could not write it). Append to the golden bullet that ends with the `#1602` re-record command:

  > Each screen also declares a curated `sources` list in `tests/integration/golden/golden.json` — the files whose change moves *that* screen's frame — and the same checker names, on every run, the commits since the screen's anchor that touch them: a screen so flagged is **presumed stale** and is to be re-recorded. That verdict is deliberately **reported, never failed**: clearing it needs a runtime CI does not have, so a gate there would be red for every UI PR with no way for CI to clear it (#1600, `docs/changes/CHG-1600-golden-source-drift.md`). A record with no `sources`, or one naming a path this tree does not have, *does* fail — an unattributable screen would report nothing and read as clean. Shared draw infrastructure (`src/graphics.c`, `src/ui/ui.c`, `src/ui/ui_common.c`, `src/draw_core.c`) is deliberately not in any list: it moves every screen at once.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
