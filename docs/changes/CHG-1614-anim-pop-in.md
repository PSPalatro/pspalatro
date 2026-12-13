---
type: change
status: archived
area: project
tags: [chg, anim,pop,in]
created: |
---

# CHG-1614-anim-pop-in

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1481 landed §5.8's `float` + `bump` (`CHG-1481-text-float-bump.md`) and #1562 `rotate` (`CHG-1562-rotate.md`), and both records end by deferring the pack/redeem labels to "the `pop_in`/`pop_out` slice". This is that slice. `pop_in`/`pop_out` are the last unported text rows: `pulse` landed as a counter effect in #1543.

The reference (`engine/text.lua`):

```lua
-- :193-194  pop_in, per letter k
letter.pop_in = math.min(1, math.max((G.TIMERS.REAL - self.config.pop_in - self.created_time)
                                     * #self.string * self.pop_in_rate - k + 1,
                                     self.config.min_cycle_time == 0 and 1 or 0))
letter.pop_in = letter.pop_in*letter.pop_in
-- :187-189  pop_out — no k term
letter.pop_in = math.min(1, math.max((self.config.min_cycle_time or 1)
                                     - (G.TIMERS.REAL - self.pop_out_time)*self.config.pop_out/(self.config.min_cycle_time or 1), 0))
letter.pop_in = letter.pop_in*letter.pop_in
```

Two things #1614 asks the implementer to find rather than guess, both now pinned from the shipped archive:

- **Where `pop_in` is consumed: the draw, as a *scale*, about the glyph's own centre.** `local real_pop_in = self.config.min_cycle_time == 0 and 1 or letter.pop_in` (:270 shadow, :296 body), then `sx = sy = real_pop_in*letter.scale*self.scale*self.font.FONTSCALE/G.TILESIZE` with `ox, oy = 0.5*letter.dims.x/self.scale, 0.5*letter.dims.y/self.scale` (:304-307). Not alpha, not a position: each glyph shrinks in place, and the y offset (`float`/`bump`) is applied outside the scale (:302).
- **`reduced_motion` does not gate the reveal.** :187-194 carries no `(G.SETTINGS.reduced_motion and 0 or 1)` factor at all, unlike `float`/`bump` (:234-235) and `pulse`'s per-letter scale (:217). Only the `rotate` *wobble* is otherwise ungated. The reference's own `Card:redeem` creates its labels unconditionally (:1815), so whether a reduced-motion build shows a reveal is the caller's choice.

`pop_in` is also the one §5.8 effect that cannot be a function of `REAL` alone: it is measured from `self.created_time` (:21), written when the DynaText is constructed (:21) or `pop_in()` is called (:102, :165). No existing flag can express that.

## Approach

**API** (`src/text_effect.h`) — two bits, `TEXT_EFFECT_POP_IN` / `TEXT_EFFECT_POP_OUT`, plus the declaration the formula needs on `struct TextEffects`: `pop_in_start_sec` (the reference's `created_time`), `pop_in_delay_sec` (`config.pop_in` — a *duration* added to the start), `pop_in_rate` (default 3, :10), `pop_out_start_sec` (`pop_out_time`) and `pop_out_rate`. The caller owns the clock, which is the contract the header already states for `REAL`; the renderer still keeps no state. `text_effect_evaluate` writes the clamped, squared value into `TextLetterTransform.scale`, which was identity-only until this slice. `pop_out` wins when both bits are set — the reference tests `config.pop_out` first (:187). Neither reveal is gated by `reduced_motion`, per the finding above.

**Glyph loops** (`src/graphics_text.inc`) — a non-identity `scale` is applied about the glyph's own centre (`qx += (dw - qw) * 0.5f`), which is what `ox/oy = half the dims` means in :304-307; a top-left scale would have drifted each letter down-right instead. `scale` is exactly 1.0 whenever no pop bit is set, so the branch is not taken and the static quads are unchanged to the bit. The advance still comes from the unrotated `adv` and the centre shift from the static width, so the reveal cannot feed back into layout.

**Call site: the voucher redeem labels** (`src/screen/shop.c`) — the `card.lua:1829-1830` pair the earlier records deferred: the voucher name and "REDEEMED" over the card. The reference creates both DynaTexts 0.4 s into the redeem (`delay = 0.4`, :1820) and reveals them with `pop_in = 0.6` and `1.4` at `pop_in_rate = 1.5`. The trigger the port needs is that start time, so `g_voucher_redeem_label_at` is armed with the label in `automated_event_buy_voucher` (`src/events_actions_shop_buy.c`, `draw_api.h`) and read by the draw.

#992's phase-1 carrier pulse is **removed** at that site. A single damped sine cannot stagger, and it settled the label ~0.2 s in — before the reference's first letter moves at +1.0 s — so keeping both would have hidden the reveal behind a finished one. The carrier keeps its phase-2 job (the pop_out shrink), which is #992's landed shape and out of this slice.

Not in this slice: the pack prompts (`UI_definitions.lua:1644`, `:1647`, `:1690`, `:1693` — the same flag, their own trigger), the `rotate`/`bump`/`float` the reference also sets on the redeem labels (:1829-1830), and `pulse`.

## Measured

`pop_in` has no amplitude to calibrate — it is a 0..1 multiplier on the glyph's drawn size, so `TEXT_EFFECT_PIXELS_PER_TILE` does not enter it at all. Its only scale is **time**: at `pop_in_rate = 1.5` a string of any length is fully revealed `1/rate = 0.667 s` after its delay, letter k completing at `k/(rate*L)`.

On the wired site that is a known schedule from the redeem: labels created at +0.4 s, the name fully revealed by +1.67 s, "REDEEMED" by +2.07 s, both well inside the +3.0 s pop_out.

## Tasks

- [x] `TEXT_EFFECT_POP_IN`/`_POP_OUT` and the start-time/rate declaration
- [x] Pure evaluation of both formulas — squared ease-in, reference branch order
- [x] Centre-anchored scale in both glyph loops; flags-0/`NULL` bit-identical; advance untouched
- [x] Wire the redeem label pair with the reference's delays/rate and arm its clock
- [x] Host checks (l)-(p) with an independent transcription, teeth-checked
- [x] Change record
- [ ] Pack prompts (§5.9) — same flag, own trigger
- [ ] Sequence evidence for the stagger (see Verification)

## Verification

**Claim lease.** `bash scripts/issue-lease.sh claim 1614 …` printed `FAIL: could not push claim ref for issue #1614`, but the push it made *succeeded*: from this checkout `git push github <sha>:refs/heads/claims/issue-1614` reports `RPC failed; HTTP 400` / "the remote end hung up" and lands the ref anyway (reproduced repeatedly, including for a plain `commit-tree` sha). `bash scripts/issue-lease.sh status 1614` reports the session holding it, so the lease is held and the `FAIL` is a false failure report, not a lost claim. Filed separately as an environment defect; not fixed here.

**Host suite** — `make -C tests/unit clean && make test` on this branch merged up to `61eefd54`: `MAKE_TEST_EXIT=0`, **92 suites**, `All suites passed`, **1137 PASS lines**, and the log's only `FAIL` string is a suite's own `Total: 76 PASS, 0 FAIL` summary. The text-effects suite prints (a)-(p); the new ones:

```
PASS (l): pop_in reveal per letter matches text.lua:193 (k=1 done, k=3 at 0, settled==static)
PASS (m): reveal shrinks 3/4 glyphs about their own centre; centres unmoved
PASS (n): pop_out is uniform (0.5625 on all 4 letters), 1 at t0, 0 after 1/rate
PASS (o): reduced_motion does not gate the reveal (identical quads, 4 letters)
PASS (p): POP_IN|POP_OUT == POP_OUT alone (pop_out is tested first)
pop_in window at rate 1.5: any string is fully revealed 0.67 s after its delay (the redeem labels: name +0.6 s, REDEEMED +1.4 s, card.lua:1829-1830)
```

(l)-(p) compare against an **independent transcription** of :188/:193 (`ref_reveal_in`/`ref_reveal_out` in the test), never against a call into `text_effect_evaluate`, so they cannot pass by agreeing with themselves. Check (l) also pins the two ends the change rests on: with no pop bit the quads are bit-identical (check (a), still green), and a *settled* `pop_in` is bit-identical to the static quads too — the reveal is opt-out once its window closes.

`test_automated_events`'s redeem check now asserts the armed clock (`g_voucher_redeem_label_at == 0.4f`) and that the carrier holds identity through the reveal, instead of asserting the removed pulse.

**Teeth** — two, each on the shipping code and each reverted after the run:

| break | result |
|-------|--------|
| drop the `- k + 1.0` stagger term from the pop_in branch (`src/text_effect.h`) | check (l) aborts — `Assertion failed: (fabs((double)anim[i].w - (double)stat[i].w * want) < 1e-4), function main, file test_text_effects.c, line 517`, `RUN_EXIT=134` |
| remove the centre anchoring (`qx += (dw - qw) * 0.0f`, `src/graphics_text.inc`) | check (m) aborts — `Assertion failed: (fabs(((double)anim[i].x + (double)anim[i].w / 2.0) - ((double)stat[i].x + (double)stat[i].w / 2.0)) < 1e-4), function main, file test_text_effects.c, line 563`, `RUN_EXIT=134` |

**Fast lane** — `bash scripts/pre-commit-checks.sh` on the tree before the merge: `check-chg-record`, `check-conflict-markers`, `semgrep-check`, `check-tex-manifest` PASS; `clang-format (staged)` was fixed by running `git clang-format --staged` (its proposed hunks are now in the commit) and then PASSed. On the tree *before* the merge the lane was red on `check-context` alone — `docs/ORIENTATION-v1.6.md` naming the retired `src/generated/` — which is **stale base, not this branch**: the same check run at `github/main` exits 0 (`✅ No current doc points at src/generated/`), because main carries `CHG-1581-orientation-retired-path.md`, which this branch was cut before. After the merge of `61eefd54` the lane is green except `clang-format (staged)` against `src/ui/ui_settings.c`, which is **main's file, untouched here**: `git diff github/main -- src/ui/ui_settings.c` is empty and the file fails `clang-format` on main too. It appears only because a merge stages the whole incoming tree, so the staged diff the check slices is larger than this branch's change.

**Golden frames — not run, and nothing is claimed.** `Balatro V0.11/game.love` is gitignored and is not present in this worktree (`Balatro V0.11/` holds only its README), so `make golden-test` cannot run here at all, and CI cannot run it either. No frame comparison was made. Even with the runtime staged, a golden captured at the harness' frame 120 would not witness this change: the labels exist only while a redeem is armed, so the reveal has an event trigger and no fixed-frame state. What would show it is a **sequence capture** spanning the reveal window (order 8-12 frames across +1.0…+2.1 s REAL around a redeem) — that is #1479's capture machinery, the same gap `CHG-1481` and `CHG-1562` record for their effects in motion.

**EBOOT** — `make -j8` on the merged tree (branch head before the record's own edits) → `EBOOT PSPalatro v2770_681b77a7` built and deployed, `EBOOT_BUILD_EXIT=0`, no warnings: the port compiles as one unity TU, so `graphics_text.inc`, `shop.c` and `events_actions_shop_buy.c` all went through the PSP flags in that build. The deploy guard printed its usual runtime warning — `Balatro V0.11/game.love not found — no Balatro.exe was deployed … this runtime is good for EBOOT/asset work only` — which is the same reason the golden arm above could not run.

## Merged base

The branch was cut at `726e3390`; the base moved on, so it carries a merge of `github/main` (`61eefd54`, 49 commits) taken before the PR. One file conflicted, both sides appending to the same table:

- `docs/changes/INDEX.md` — resolved by union, per the house rule for an append-only index: **161 rows from the base, all present**, plus this record's row exactly once (162 rows, `comm -13` against `git show github/main:docs/changes/INDEX.md` lists only the 1614 row).
- Everything else auto-merged, including `src/screen/shop.c`, `src/events_actions_shop_buy.c` and `tests/unit/*`.

Every gate above was re-run on the merged tree, and the teeth line numbers above are the merged ones.

## Context sync

- [x] No — `docs/animation-requirements.md` §5.8 remains the single source for these formulas and this record cites it rather than restating it. No file ownership, key path or layer change.
  - One imprecision noted and deliberately **not** repaired here (doc edits are the docs lane's, and #1614 is scoped to the port): §5.8's preamble calls the six effects "all gated by `reduced_motion`", which is false for `rotate`'s fan (:215) and for `pop_in`/`pop_out` (:187-194). A one-line correction would be a separate doc change.

## Notes

- **`pop_in_delay_sec` is the reference's `config.pop_in`** — a duration, not a second clock; `DynaText:pop_in(t)` sets it to `t or 0` (:161-164) and it is *added* to `created_time` (:193). The field name follows the reference's, which is confusing on purpose: renaming it would hide the mapping.
- **`pop_out` has no `k`**: the mirror is uniform across letters (:188) and only `pop_in` staggers. Two different shapes from one field is the reference's design, not a simplification here.
- **`min_cycle_time` is not ported.** It defaults to 1 at both sites, which is what makes `pop_out` a plain `1/rate` ramp, and `min_cycle_time == 0` means "never reveal" (`:270`/`:296` draw with `real_pop_in = 1`, :193 clamps to 1). No port label sets it; if one ever does, the *draw* has to honour it — the effect cannot.
- **Phase 2 is still #992's node-level shrink.** The reference's `pop_out` is per-letter (uniform in k), so it shrinks each glyph about its own centre while the port shrinks the whole label about its anchor. `TEXT_EFFECT_POP_OUT` and its tests are in place, so swapping the carrier for it is a small follow-up rather than a new slice — it was left alone because it would delete the carrier's last reader and re-time a landed behaviour.
- **The node path cannot express `pop_in` yet, and deliberately so.** `ui.c` stamps `g_real_time_sec` fresh on every draw of an opted-in label; a `pop_in` node would need a *persisted* start time on the node (the renderer owns no state), so the declaration has to come from the caller today. No node opts in and none was added — the wired site is a direct draw — but a node site is the natural next shape: one `double` on `struct UINode`, stamped where the label appears.
- **`reduced_motion` at the wired site is unchanged.** `voucher_redeem_tick` still clears the phase, so the port shows no redeem label under reduced motion while the reference creates it unconditionally (:1815). That is #992's landed choice and this record states the asymmetry instead of silently inheriting it.
- **References read from the licensed archive** (`~/.config/ppsspp/PSP/game.love`, gitignored, unpacked to a scratch dir): `engine/text.lua` (:10, :21, :102, :156-172, :187-194, :270, :296, :304-307), `card.lua` (:1815-1880), `functions/UI_definitions.lua` (:1644, :1647, :1690, :1693) for the still-unwired pack prompts.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
