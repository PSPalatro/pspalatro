---
type: doc
status: done
area: project
tags: [verdict161]
---

Verdict: FAIL

**PR:** #1137 — `fix(psp): UI bug fixes — tooltip overlap, button order, screen drift` (CLOSED, not merged)

**Gates:** make dev ✅, make test ✅, make pre-merge-check ✅

**Assessment:**
- The screen drift fix (gating `sceGuOffset` behind `g_jiggle > 0.0f || g_curr_vibration > 0.0f`) was NOT merged into main.
- Current code at `src/draw_core.c:881-886` only skips shake on `GAME_STAGE_MENU`, but during gameplay the ambient sine sway (`shake_x_offset` 0.015*sin term) still produces ~1px drift when `shake_amt > 0`.
- No other PR has addressed this fix.
- The in-game screen drift remains unfixed.

**Blocker:** The fix from PR #1137 needs to be reapplied and merged, or a new PR must be created to gate `sceGuOffset` behind actual jiggle/vibration energy.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
