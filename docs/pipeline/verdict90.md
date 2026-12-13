---
type: doc
status: done
area: project
tags: [verdict90]
---

Verdict: PASS (post-merge verification)

**PR:** #1128 — `fix(ui): skip screen shake on menu to stop whole-screen drift (PSP-90)` (MERGED)

**Gates verified on main:**
- make dev ✅
- make test ✅ (all suites)
- make pre-merge-check ✅
- git clang-format --diff ✅ (no style issues)

**Assessment:**
- Fix correctly wraps `screen_shake_tick()` and `sceGuOffset()` in `if (g_game_state.stage_state.stage != GAME_STAGE_MENU)` guard.
- Adds `screen_shake_reset()` in the else branch to prevent residual drift leaking from prior stages.
- Menu stage no longer has ambient sine sway; gameplay stages unaffected.

**Note:** Previous verdict posted before merge; this confirms merged code is correct.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
