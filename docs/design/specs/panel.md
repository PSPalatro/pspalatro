---
type: doc
status: proposed
area: design
tags: [panel, build-contract]
---

# Panel system — build contract

**Proposed** — the contract a build agent executes. It does **not** restate the design. Geometry lives in
[sidebar.md](sidebar.md) §6–§7, contents in [ingame.md](ingame.md) §8 and [shop.md](shop.md) §6/§8/§9,
cash-out contents in [cashout.md](cashout.md) §8, and colours in the palette table in [sidebar.md](sidebar.md) §6.3.
What none of those hold is the order things are drawn in, which inputs are locked when, or what "done" is
checked against. That is this document.

If a value here disagrees with a design document, the design document wins and this file is wrong.

## 1. Regions, in draw order

Back to front. A region later in the list draws over every region before it.

| # | region | rect | draws when |
|---|---|---|---|
| 1 | sidebar | `4,0 100×272` | always |
| 60 | owned row | `108,4 368×70` | always (invisible row; its zones carry the shadow) |

The trays' surface is the play area's shadow too (#2746), and it is **one config**: `panel_shadow`
in `panel.h` — colour `COLOR_SHADOW_SOFT` (0.20 black), corner radius 8, pad 4 (the hand band's
reach past the fan) and offset 0 (the trays' shadow IS the tray, with no fill under it). It is
filled by `graphics_draw_rounded_solid_quad_true()`: the older rounded primitive drew square
corners, so its radius only moved seams (#2746). The hand
band and the trays read the same struct, so the frame has one surface and not two.
| 61 | deck | `420,82 56×190` | always (a card back at its foot) |
| 32 | panel frame | `112,82 300×190` | shop, cash-out; **invisible** in blind select and in game |
| 47 | panel contents | inside 32 | blind select, in game |
| 55–57 | blind panels | three, 1:1:1, 4 px gaps | blind select |
| 53 | play area | `112,82 300×190` | in game (header, scored row, hand, rail — four bands, `ingame.md` §8) |
| 58 | shop overlay | `112,82 300×190` | shop, over 32 |
| 59 | cash-out overlay | `112,82 300×190` | cash-out, over 32 |
| — | deck info | full screen, **covers the sidebar** | on CROSS over the deck |

**Two overlays break the pattern deliberately**: deck info covers the whole screen including the sidebar.
It is the only screen that does so, and that is a decision, not an oversight.

## 2. State — what each region shows per phase

| phase | 32 | 47 contents | 53 (play area) | sidebar band 3 |
|---|---|---|---|---|
| blind select | invisible | 55–57 blind panels | — | empty, reserved |
| in game, choosing | invisible | — | hand at 171, **rail** at 178.713,223.504 166.574×37.928 | blind header |
| in game, scoring | invisible | — | **scored row** at 150, hand at 217, rail hidden | blind header |
| shop | visible, red border | — (58 covers it) | six cards + shelves | shop sign |
| cash-out | visible, red border | — (59 covers it) | breakdown + Continue | blind header |

**53's bands coexist, and the rail never shares one with a hand.** #2744 folded the dock (54) into 53:
the scored row and the hand are on screen together while a hand scores, so "one occupant per zone" is now
"one occupant per band". The rail is hidden for the whole scoring pass because its row overlaps the
scoring hand's band.

**A region is not specified until its contents are.** The recurring defect of the first
build was a spec that named a region and stopped: 53 and 54 (then two zones) were defined as rects with the
word "hand" beside them, so the build could satisfy every sentence and draw nothing. When a
band has no occupant, say so — "empty in this phase" is a state; "the hand" is not a
specification.

## 3. Locks

Two locks, different lifetimes. A build that treats them as one will never unlock.

| lock | starts | ends | during |
|---|---|---|---|
| **scoring lock** | a hand is played | the scoring pass ends | all input inert; cursor keeps its position, drawn unfocused |
| **entry lock** | an overlay transition starts | **20 frames** elapse | input inert; **a press is queued**, not dropped |

Overlay entries are **never skippable**, so the queue is the only thing that stops a press vanishing.

## 4. Focus graph

Three zones. The sidebar is never one — Run Info and Options are SELECT and START, direct keys.

| zone | members | entered by |
|---|---|---|
| `TABLE` | the hand cards | first card on entry |
| `RAIL` | Play Hand, Rank, Suit, Discard (left → right, #2744) | **DOWN** from the hand; UP returns to the hand |
| `DECK` | one card back | **RIGHT** from the rightmost table card |

- **No wrap**: LEFT/RIGHT stops at the ends of a row in both the rail and the shop.
- **Unavailable is not a stop**: a greyed blind panel and a disabled rail button are skipped, not focused.
- The shop's focus is spatial over its two rows ([shop.md](shop.md) §9).

## 5. Transitions

| transition | length | curve | skippable |
|---|---|---|---|
| the hand's travel — 171 ↔ 217 | **18 frames** | ease-out | no |
| shop overlay entry — slide up inside 32 | **20 frames** | ease-out | no |
| cash-out overlay entry — same mechanism | **20 frames** | ease-out | no |

`MOTION_SETTLE_CAP` (180 frames) stays a liveness guard, not a budget. These are the only two durations the
design fixes; anything longer needs a reason written down.

## 6. Acceptance — what proves it

A build is done when these pass, in this order:

1. **Overflow** — every drawn element's rect lies inside the region that owns it. The defect #2528 exists for.
2. **The registry** — every numbered element has one stable entry in the approved drawings/specs, and
   every drawn element matches its rect. A number appears once; a row with `—` is a known gap, not a
   pass. (There is no generated rect table in the tree: the draft generator #2532 / PR #2544 was closed.)
3. **Bands** — 53's four bands keep their rects in every phase, and the rail is absent for the whole
   scoring pass.
4. **Locks** — input is inert during scoring and during a 20-frame entry; a press during entry is still
   actioned once the lock releases.
5. **Goldens** — screens that move are named in the change record, and the goldens are re-recorded where a
   runtime exists. "No runtime" is reported, never passed silently.

A build that satisfies 1–4 and cannot record goldens is **incomplete**, not green.
`make panel-acceptance` runs the panel checks in one command and reports the golden tier:
a stale golden baseline is reported as `FROZEN / KNOWN-STALE — NOT GREEN`, never as a pass; the live refreshed baseline (#2585) reports `CLEAN`.

## See Also

- [[docs/design/specs/sidebar|Sidebar]] · [[docs/design/specs/ingame|In-game]] · [[docs/design/specs/shop|Shop]] ·
  [[docs/design/specs/cashout|Cash-out]]
- [[docs/design/wireframes/README|Wireframes]]
