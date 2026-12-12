---
type: doc
status: in-progress
area: project
tags: [cashout,layout,ui]
---

# CHG-2873-cashout-centre

## The fault

`src/ui/ui_cashout.c` lays the CASH OUT panel as a 230 px VBOX. Its only
expanding child was the spacer above "Press X to continue", so all the leftover
height landed under the reward rows: the block drew against the panel's top edge.

## The fix

A second expanding spacer, above the title. `layout_vbox` splits the leftover
evenly between expanders, so the rows are centred between the two, and the
existing spacer keeps the prompt pinned to the bottom. Removing the expanders and
using the VBOX's own centring would centre the prompt too, which is not the design.

## Test

`test_cashout_components` gains `test_cashout_rows_are_centred_in_the_panel`,
which builds the panel from its ScreenDef and lays it out:

- the title sits clear of the panel's top edge (33 px, was ~10);
- the prompt stays near the bottom (4 px above it).
