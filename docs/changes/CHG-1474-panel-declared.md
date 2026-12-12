---
type: change
status: archived
area: project
tags: [chg, panel,declared]
created: |
---

# CHG-1474-panel-declared

| Field | Value |
|-------|-------|
| Created | 2026-09-14 |
| Last updated | 2026-09-14 |
| Owner | build agent |

## Context

**P4 (#1421) increment 2a.** Acceptance item 2 asks that the subpage helper stop naming screens.
`ui_create_subpage_draw()` decided whether to draw the procedural panel by reading the global
substage:

```c
int ss = g_game_state.stage_state.sub_stage;
if (ss != GAME_SUBSTAGE_MENU_SETTINGS && ss != GAME_SUBSTAGE_MENU_RUN_SETUP) {
```

The obvious replacement — "draw it when the tree has no panel node" — was checked first and is **not
equivalent**: settings' own tree carries a node satisfying `ui_tree_find_panel()`
(`ui_settings.c:656`, `:713` set `panel->layer = OVERLAY_LAYER_MODAL`), while the sizing path that
consults it sits *inside* the block the exclusion skips. The substitution would draw a second panel
on settings. The exclusion states something the tree could not express: *this screen draws its own
panel chrome.*

## Approach

Declare it, following P1's `focus_order` and P2's nav links — the fact lives with the tree:

```c
bool supplies_panel;   // on UINode: this screen supplies its own panel chrome
```

Set where each screen builds its root (settings' `g_panel_root`, beside the `no_fill` it already
sets), read by the helper as `if (!(root && root->supplies_panel))`. **Behaviour-identical by
construction**: the flag is set on precisely the roots the two substage names covered, and a NULL root
takes the same branch it always did.

## Tasks

- [x] `UINode.supplies_panel` declared; the helper reads the tree, not the substage
- [x] The screen names leave `ui_common.c`
- [ ] Increment 2b: `ui_common.c:276-282`'s `g_menu_root` focus path (behind the goldens)
- [ ] Decide whether run setup's root needs the flag (it does not hand its tree to the helper today)

## Verification

| what | result |
|---|---|
| screen names in `ui_common.c` | 0 (was 2) |
| substitution checked before making it | not equivalent — settings' tree carries a MODAL node |
| `make` (PSP unity build) | exit 0 |
| `make test` | exit 0, all suites passed |
| `make golden-test` | **not run** — a sibling session's emulator was live and only one may run at a time. It could not have spoken to this change anyway: settings is not in the golden set, and run setup's own tree never reaches the helper (`ui_create_subpage_draw(g_run_setup_root)` — 0 call sites, checked), so both names the exclusion covered are outside the gate's view. The behaviour-identity argument above is what stands in for it, and it is constructional: the flag is set on precisely the roots the names covered. |
| `git clang-format --diff` (22.1.8) | clean |

## Context sync

- [x] No — internal plumbing.

## Notes

- **The check is why this is a field and not a predicate.** A derived predicate would have looked
  tidier and drawn a second panel on settings; the audit's complaint was knowledge living where it
  cannot be seen, and deleting the names without moving the fact would have relocated it instead.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
