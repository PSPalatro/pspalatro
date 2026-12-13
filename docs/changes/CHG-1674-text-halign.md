# CHG-1674-text-halign

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Leaf text drew CENTERED no matter what the builder declared (`ui_draw_leaf`: three call sites all
pass `dx + dw / 2`). Labels declaring START/END therefore rendered mid-box: stat rows
(`label....: value` with `halign START` / `END`), joker/consumable counters (`END`), blinds tag
pills and boss tag-info lines (`START`).

The first cut honored `halign` directly in draw — and was wrong in a way the menu golden caught
instantly (PLAY label flushed left, menu 1571 px over): `UI_ALIGN_START` is 0, the pool zeroes
nodes, and most builders never set halign at all. halign does box placement; zero means "default",
not "left-anchored text". Honoring it moved *every* default label left.

## Approach

A separate `text_halign` field on `UINode` (default CENTER, set in `ui_create`; the pool zeroes so
the explicit set matters). Draw anchors by it, converting to the center-x the text API takes;
anything non-START/END (including garbage in stack nodes) centers — the old behaviour. Migrated
only the proven text instances, each mirroring its existing halign declaration:

- `stats.c`: one-line rows (lbl START, val END), two-line rows (both START)
- `ingame.c` / `shop.c`: joker + consumable counters (END)
- `blinds.c`: tag badge pills + boss tag-info lines (START)

Containers that declare halign (slot hboxes etc.) are untouched — the field only affects text draw.
Vert labels unchanged (the fit audit does not model that axis either).

Repair note (#1675 follow-through): verifying this lane's ingame screen caught a cashout
regression from #1675 — the unconditional above-pile count hid behind cashout's grey panel
(new frame: deck with no count; old anchor: "52/52" below). The placement is now
substage-aware in `game_draw_deck`: pick-hand → above pile (rail present), WON → below pile
(HUD tree skipped, panel covers above). Cashout re-capture with the repair renders
byte-identical to the committed anchor, proving both the repair and that the anchor was
already the below-pile rendering. Known graze: #1683's tag icons sit at pile-28 while the
pick-hand count sits at pile-14 — overlapping ~10 px when 1+ tags are held. Rare states only;
the tag row is another lane's code, so recorded, not refactored.

## Verification

- Full sweep on the lane: menu 9, title 10, run_setup 0, runinfo 0, settings 16, credits 4 —
  unchanged, proving the default restores old behaviour everywhere unmigrated.
- Moved screens reviewed as declaration-correct: blinds tag pills left-flush per their comments;
  shop/ingame counters end-anchored; menu PLAY back to centered.
- Re-recorded blinds/shop/ingame after review; all byte-exact PASS. The ingame re-record
  repairs the broken anchor pair filed as #1719 (main's `golden.json` names `56a4b03` while
  its raw hashes to `aa290330`); cashout needs NO re-record (see repair note).
- `test_text_fit`: 31 assertions pass. Full `make test` red on main for pre-existing reasons only.
- The stats screen has no golden; its four one-line migrations mirror declarations and are
  code-reviewed only — stated, not hidden.

## Follow-ups and adjacent findings

- **Ingame re-record doubles as #1719's repair**: see Verification. The update-path hardening
  half of #1719 (check the pair at write time) is still open.
- **Blinds warp flake**: one blinds capture rendered the Poker Hands screen (7080 px) instead of
  blinds; a clean re-capture on the same binary rendered blinds correctly. Worth its own issue if
  seen again — not pursued here.
