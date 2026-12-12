---
type: change
status: archived
area: project
tags: [chg, one,focus,path]
created: |
---

# CHG-1476-one-focus-path

| Field | Value |
|-------|-------|
| Created | 2026-09-14 |
| Last updated | 2026-09-14 |
| Owner | build agent |

## Context

**P4 (#1421) increment 2b.** The subpage helper drew focus two ways depending on which root it was
handed:

```c
ui_draw_focus_border();          // the main menu's focus
if (root != g_menu_root)         // names the menu, to avoid drawing it twice
    ui_draw_focus_pass(root);
```

## Approach

**The equivalence was asserted from the source before the change, not assumed:**
`ui_draw_focus_border()` is `if (g_menu_root) ui_draw_focus_pass(g_menu_root);`. Given that, one
call covers both branches exactly — `ui_draw_focus_pass(root)` — and the menu's name leaves the code.
Behaviour-identical by construction: the same call for `root == g_menu_root` (the only branch that
called the wrapper), the same call for every other root, and a NULL root still draws nothing.

The golden set is the gate rather than a formality, because the menu is the first screen anyone sees.

## Tasks

- [x] One focus path; the `g_menu_root` comparison and the named call are gone
- [ ] Nothing further in P4: increment 1 landed (the focus list private), increment 2a landed
      (the declared panel fact)

## Verification

| what | result |
|---|---|
| `ui_draw_focus_border() == ui_draw_focus_pass(g_menu_root)` | asserted from `ui.c:642` before editing |
| `g_menu_root` in the helper | 0 in code (was 1); 1 mention in the comment explaining why the comparison went away |
| `make` (PSP unity build) | exit 0 |
| `make test` | exit 0, all suites passed |
| `make golden-test GOLDEN_SCREENS=menu:0` | PASS — **18 px** over tolerance, ratio 0.000138, mean 0.00 |
| control: the same screen at `1423c2e1`, no change | PASS — 17 px over, ratio 0.00013, mean 0.00 |
| difference attributable to this change | **1 px** — the label-level diff both runs show |
| `git clang-format --diff` | clean (verified, not assumed) |

## Context sync

- [x] No — internal plumbing.

## Notes

- The helper had been naming a screen to decide *how to draw focus* — the same class of knowledge as
  increment 2a's substage list: a fact about a screen living in shared code. Both now read the tree.
- **The first measured failure was mine, not the change's.** That run reported the menu at 130,472 px
  over tolerance (ratio 0.9993) — I had cleared its `build/golden-home` *while it was executing*, the
  poisoned-home pathology this project's test notes warn about. The fair re-run and a control on an
  unpatched tree settled it: 18 px against 17 px. Had the runs been trusted in order of appearance,
  a clean change would have been reworked on the strength of my own interference.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
