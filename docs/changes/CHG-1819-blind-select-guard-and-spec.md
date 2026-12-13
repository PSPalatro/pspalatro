# CHG-1819-blind-select-guard-and-spec

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

#1819 reported the blind-select panels as "raised" instead of at normal height.
Investigating it turned up two things, and the reported symptom was neither of
them.

## The reported symptom is the spec being stale, not the layout

`docs/design/specs/blind-select.md` specified the baked base panel as
**100×220** in three places. Three sources now say **105×225**:

- the art — `assets/generated/svg/blind_panel_small.svg` is `width="105" height="225"`
- the code — `src/screen/blinds.c:420-422` builds all three panels at
  `build_blind_card(card_area, i, 105, 225)`
- the commit that made it so — #849, "visual tier — native-res blind panels"
  (`92243afb`)

The art and the code agree with each other and with a deliberate decision; only
the document disagreed. Resizing the code back to 100×220 would scale the baked
background down 5px per axis and knock the child coordinates off the artwork —
the skip link at y=169, the reward line. That 5px overflow, plus the per-panel
bottom rail, is what reads as "raised".

**So this is a documentation fix. The renderer was right.**

## The selection rule needed a second line of defence

The user's rule: only the current blind is selectable, and no previous or next
blind until it has been selected or skipped. #1865 (`7ddbdeaf`) and PSP-208
already implement the visible and navigational halves — the duplicate bottom-rail
SELECT/SKIP is gone, and LEFT/RIGHT no longer cycle between blinds. Verified on
the current screen: Small Blind `DONE`, Big Blind `SELECT` with its Skip link,
The Wall `UPCOMING` and greyed, one select and one skip.

What was missing is the guard in `game_input_update_blind()`. Its CROSS handler
pushed `SELECT_BLIND` for **whatever `highlighted_item` named**, with no
`run.blind` check:

```c
} else {
    // Start Blind
    audio_play_sfx(SFX_BUTTON, 0.6f);
    automated_event_push(AUTOMATED_EVENT_SELECT_BLIND, 0);
}
```

PSP-208 closed the navigation path, so this is not reachable with a stale
highlight today. But `highlighted_item` is a plain field other code writes, and
the rule as stated is "only the current blind may be selected" — not "only the
current blind may be reached, so the check is unnecessary".

The guard re-asserts `highlighted_item = run.blind` rather than swallowing the
press, so a stray highlight corrects itself visibly instead of the screen
appearing to ignore the button.

## Alternatives rejected

- **Resize the panels to 100×220 to match the spec** — breaks the art-to-code
  match the #849 commit established, for a document that is the odd one out.
- **Remove the CROSS guard as unreachable dead code** — the navigation fix is
  the reason it is currently unreachable, and that can change. A rule enforced by
  only one of its two mechanisms is one refactor away from silently reopening.
- **Grey the per-panel Skip on non-current blinds** (the approach taken in an
  earlier draft of this work) — redundant once #1865 removed the duplicate
  controls, and it would add state the reference does not have.

## Verification

- `test_blind_select_only_starts_current_blind` in `test_input_matrix` (which
  links the real `src/input/input_game.c`): CROSS on the current blind starts it;
  CROSS with `highlighted_item` on another blind starts nothing and re-asserts
  the current index.
- **Mutant control**: removing the guard aborts (RC=134) on
  `g_select_blind_count == 0` — the test bites on exactly this condition.
- Full unit suite: EXIT=0, zero assertion failures.
- `make EBOOT.PBP`: clean.
- `blinds` golden: **GOLDEN PASS, 0 px** — the guard is input-only and does not
  change the frame, so no re-record is needed.

## Also closed alongside this

**#1864** (`blinds` golden 297 px stale) — its diagnosis was right: #1844's
sidebar edit (`64cb6f54`, ts `1790475101`) landed after the last blinds
recording. It was absorbed by #1865's re-record (`7ddbdeaf`, ts `1790548099`,
~20 h later), and `blinds` now measures 0 px. Closed as superseded so it does
not read as outstanding.
