---
type: change
status: archived
area: project
tags: [chg, predicate,capability]
created: |
---

# CHG-1508-predicate-capability

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

The dead-fill class — a node declaring a fill on a type `ui_draw()` cannot fill — has shipped three
times: `rs_backdrop` (#1434), the deck/stake wells and the cashout backdrop (#1453), and settings' two
backdrops (#1490).

The guards added so far are **tests over def tables**: `test_declared_fills_are_paintable` iterates
`run_setup_def`, `test_backdrop_is_painted` asserts the settings nodes. They cannot see a table no suite
includes (`cashout_def` — its fix is pinned by nothing), nodes built imperatively (settings' backdrops
were `ui_create(UI_LABEL)` calls, not defs), or a screen added tomorrow.

Meanwhile the two consumers were still answering from the **declaration** alone
(`src/ui/ui_common.c`):

| predicate | condition before this change | consequence of an unpaintable declaration |
|---|---|---|
| `ui_tree_has_backdrop()` | `layer == BACKDROP && !no_fill && color != 0` | returns true while nothing paints → `ui_create_subpage_draw()` skips its own dim → the screen has **no dim at all** (the #1490 mechanism) |
| `ui_tree_find_panel()` | `layer == MODAL && !no_fill && color != 0` | the procedural panel is sized/positioned from a node that may paint nothing |

So the class was still reachable at runtime; the tests covered two of its current instances, not the
mechanism.

## Approach

- **One definition, exported**: `bool ui_type_can_paint_fill(int type)` in `src/ui/ui.c`, declared in
  `src/ui.h` beside `ui_type_name()`. It names every type with a fill site — `UI_ROOT`/`UI_HBOX`/`UI_VBOX`/
  `UI_ZSTACK`/`UI_GRID` via the container branch, `UI_BUTTON` via its body, `UI_IMAGE` via the texless
  placeholder, `UI_SLIDER` via its track.
- **Both predicates consult it**, so "this tree already draws its own backdrop/panel" becomes a statement
  about capability rather than intent. A declaration that cannot paint can no longer suppress the shared
  dim, whatever route built the node.
- **The two suites call it** instead of each carrying a copy of the type set
  (`test_run_setup_components.c`'s `type_can_paint_fill`, `test_settings_components.c`'s
  `settings_type_can_paint_fill` — the second existed only because it was written later, and the two were
  free to drift).

## Tasks

- [x] `ui_type_can_paint_fill()` in `src/ui/ui.c` + declaration in `src/ui.h`
- [x] `ui_tree_has_backdrop()` and `ui_tree_find_panel()` require the capability
- [x] Both test suites call the exported predicate; their local copies deleted
- [x] Teeth: a tree whose backdrop node is `UI_LABEL` must not satisfy the predicate

## Verification

- [x] **Teeth, red first**: `test_backdrop_predicate_requires_capability` was written before the change
      and aborted rc 134 against the unmodified source —
      `Assertion failed: (!ui_tree_has_backdrop(root)), file test_settings_components.c, line 229`.
      It builds a tree with a `UI_LABEL` node carrying `OVERLAY_BACKDROP_COLOR` and
      `OVERLAY_LAYER_BACKDROP`, asserts the predicate says **no**, then flips the same node to `UI_HBOX`
      and asserts it says **yes** — so the negative assertion cannot pass vacuously.
- [x] After the change: `test_settings_components` rc 0 (`test_backdrop_predicate_requires_capability …
      OK`, `test_backdrop_is_painted … OK`) and `test_run_setup_components` rc 0
      (`test_declared_fills_are_paintable … 6 declared fill(s) OK`).
- [x] **No screen changes behaviour** — swept every declaration at those layers on `main` (`398769bf`):
      the only def literals declaring a BACKDROP-layer fill are cashout's `backdrop` and `rs_backdrop`,
      both `UI_HBOX`; no def literal declares a MODAL-layer fill; and all five sites that set
      `layer = OVERLAY_LAYER_MODAL` build `ui_vbox`/`ui_zstack`. Every imperative backdrop site
      (`ui_builders.c` ×4, `ui_common.c` ×1) builds `ui_hbox`. So the added conjunct is satisfied by
      every node the predicates meet today — the frames cannot move.
- [ ] `make test` / `make pre-merge-check` — see the branch's gate log.
- [x] `bash scripts/check-chg-record.sh` passes.

## Context sync

- [x] No — change is internal (a predicate's implementation and one declaration); no ownership, path or
      architecture doc changes.

## Notes

- Deliberately **no golden run** here: the change is provably a no-op by the sweep above, and the golden
  harness calls `scripts/close-ppsspp.sh`, which kills every PPSSPP on the machine — two sibling lanes
  were mid-capture while this was written (`pspalatro-1495-capture`, `issue/1479-sequence-goldens`).
  Spending their runs to re-confirm frames that the sweep says cannot move is the wrong trade; the
  re-verification of `main`'s goldens (no CI job covers them) belongs in its own window.
- The acceptance for a *future* dead declaration is now twofold: the tables stay covered by the existing
  invariants, and any route that bypasses them — imperative builders, a new screen — is caught by the
  predicate itself instead of rendering an undimmed screen.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
