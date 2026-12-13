---
type: change
status: archived
area: project
tags: [chg, text,fit,button,autosize]
created: |
---

# CHG-1660-text-fit-button-autosize

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`make test` is red on `github/main` in one suite, `tests/unit/test_text_fit.c`:

    FAIL: button min_w grew to its text plus the button inset — got 109.20, want 125.20
    FAIL: a button whose text fits keeps min_w=80
    FAIL: and keeps the 80px rect the parent flow gave it — got 300.00, want 80.00

Both halves of #1636 are on `main`: `756b9733` added the measurement rule and the suite,
`f08f333b` then retired `ui_button()`'s hardcoded `min_w=80`/`min_h=24` so a button could be sized
from its string ("auto-size buttons … (+16px h-pad, +8px v-pad)"). The suite was left pinning the
floor that the second commit deleted, and it prints `PASS` for a case whose assertions failed, so
its output contradicts itself.

Which side was wrong is answered by the code, not by preference: the auto-size arm of
`ui_measure_text_node()` (`src/ui/ui.c`) applied **no** inset — `node->min_w = tw;` — so the
comment `f08f333b` left in `ui_button()` ("+16px h-pad") and the implementation disagreed *and*
the rect never came from the text at all. Restoring the 80px floor would revert the change #1636
landed on purpose and re-record three screen goldens; making the documented contract real touches
no shipping rectangle (see Approach).

## Approach

One expression in `ui_measure_text_node()` carried three defects, and a fourth sat in the caller
that feeds it:

1. **The auto-size arm dropped the button inset.** `min_w == 0` is what `ui_button()` declares, and
   that arm set `min_w = tw` while the floor arm set `tw + 16` for buttons. Both arms now add the
   same inset (`inset = type == UI_BUTTON ? 16 : 0`).
2. **A container sized a button before anything knew its string.** The pre-visit measure loop in
   `ui_layout()` ran only for text children with `min_w > 0`, so a `ui_button()` was allocated its
   rect first: stretched to the parent's width in a vbox, and given **0px** in an hbox (measured:
   `got 0.00, want 46.60`). The loop now measures any `UI_BUTTON` child, which is what makes the
   auto-size rule reach the first — and only — layout pass; a *label* that declares nothing is
   still left alone (it fills its parent and centres, which the suite pins).
3. **The `#1332` slotted exclusion was applied to one arm only.** The floor arm skipped
   `off_x`/`off_y` nodes (a baked-art slot is the screen's size contract); the zero arm did not, so
   a slotted node that declared no width was resized against it. Both arms now skip.
4. **A case announced itself as passing while failing** (#1660's aggravating half). Each case's
   `PASS:` line now comes from the harness (`case_begin()` snapshots the failure count,
   `case_pass()` prints only if the case added none), so a red case cannot print `PASS`.

The suite is rewritten to the new intent rather than to the old numbers:
`test_button_keeps_its_floor` → `test_button_without_a_declared_width_auto_sizes` (the floor is
gone, so the case pins what replaced it), plus `test_button_in_hbox_gets_its_own_width` (the 0px
rect) and `test_declared_button_width_is_kept_and_grown_from` — a caller's explicit `min_w` is
still the size contract, which is the half of the old floor that survives and the reason the rule
does not re-lay out every screen.

**Blast radius: no shipping layout changes.** All 42 `ui_button()` call sites except the three in
`ui_menu.c` declare their own `min_w`/`expand_w` and `min_h`/`expand_h` (scripted inventory of the
call sites), and the menu root is never passed through `ui_layout()` (absolute coordinates), so no
laid-out button is one of the auto-sized, 0-width or slotted cases. The three goldens the issue
names (`menu`, `run_setup`, `settings`) are checked in Verification.

Issue ask 3 ("should a new test file be runnable from the fast lane?") is answered **no, not by
this change**: `scripts/pre-commit-checks.sh` states its own membership rule — a check belongs
there only if it costs seconds *and* one commit can break it, and "anything that needs a build does
not belong here … the build IS the expensive part". Moving one suite into a lane that cannot build
would not have caught this either (the suite landed red because nothing built it); the honest
mitigations are the ones taken here — the harness can no longer report a red case as green, and the
suite's gate stays `make test` / `make pre-merge-check`.

## Tasks

- [x] Settle which side of #1660 is wrong (implementation, not the assertion) and record it
- [x] Add the button inset to the auto-size arm of `ui_measure_text_node()`
- [x] Measure a `UI_BUTTON` child before the container allocates its rect
- [x] Apply the `#1332` slotted exclusion to both arms
- [x] Gate each case's `PASS:` line on its own assertions
- [x] Rewrite the suite's button cases to the new contract, with probes that fail if it regresses

## Verification

- [x] `make test` on this branch — all 82 suites pass, including `test_text_fit` (31 assertions)
- [x] `make check-dev-build` (CI's per-file `make profile` build)
- [x] `git clang-format --diff` clean on the changed lines
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `bash scripts/check-chg-record.sh`
- [x] Teeth: three mutants, each caught by a named assertion — the inset dropped (5 assertions,
      including the 0px hbox rect), the container's pre-measure removed (4), the slotted exclusion
      removed (5) — and the restored tree is green; the `PASS:` gating is driven the same way (a
      failing case prints `FAIL` and no `PASS`)
- [x] Goldens: `run_setup` byte-identical to its golden (0 px over tolerance, max channel diff 0);
      `settings` PASSes with 13 px of 130560 over tolerance (ratio 0.0001) and `menu` with 21, both
      entirely inside the 66x10 corner where the menu root draws its two provenance labels
      (`VERSION_SHORT` at x=425,y=4 and the compile-time `__DATE__ __TIME__` stamp at x=350,y=13,
      `ui_menu.c`). The control arm on pristine `github/main` shows the same residue in the same
      region with the same worst pixel (372,11) at 10 px, and a capture-vs-capture diff between the
      two trees confines all 5 of their differing pixels to that corner — so nothing outside the
      build stamp moves; the 10-vs-13 delta is the stamp's anti-aliased glyph edges (a source change
      invalidates ccache for the unity TU, so the EBOOT is rebuilt with a fresh `__TIME__`)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed

## Notes

- The suite's `want_text` probes are read from the shipping `.fnt` tables (`graphics_get_text_advance`
  strong-defined in the test TU), so "a narrow button" and "a wide button" are the advances the
  device draws rather than invented numbers.
- `ui_measure_text_node()`'s height arm is untouched: a rect shorter than its line is the norm here
  (6x11 draws 8px glyphs into an 11px line) and the audit reports it rather than resizing it.
- Follow-up worth knowing, not done here: `ui_run_setup.c`'s descriptor table and `blinds.c`'s
  `card_slot()` both declare graded slots, so they are outside the rule; the two screens whose
  buttons are laid out by flow (`settings`, `run_setup`) were the ones to check, and their frames
  are unchanged.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
