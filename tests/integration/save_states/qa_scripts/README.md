# PSP-290 save-state library — per-stage capture scripts (qa_script.txt format).
#
# All scripts drive with REAL button input from boot. Do NOT use WARP in
# windowed captures (see README.md, blocker B1). Each script reserves a long
# IDLE tail: the capture driver presses the emulator Save State hotkey ('P')
# inside that tail, and the steps AFTER the tail are the restore-verification
# payload — when the state is restored headlessly (`ppsspp --headless
# --state=<file>`), the in-guest qa_script loader resumes at the saved script
# position and replays the remaining steps, whose [QA_STAGE] markers prove the
# restored stage.
#
# NAV RECIPE - STALE, DO NOT USE (#1477, re-measured 2026-09-15 on main).
# The recipe was:  LEFT x2 -> CROSS : MENU -> RUN_SETUP
#                  DOWN x3 -> CROSS : RUN_SETUP -> start run -> BLINDS
# On current main `LEFT x2 -> CROSS` does not reach RUN_SETUP: it ENDS THE
# GUEST (clean hal_kernel_exit_game(), 3/3 runs - one of the two hops now
# lands on EXIT). LEFT x1/x3/x4 -> CROSS produce no [QA_STAGE] marker either.
# Menu activation is unscriptable until the focus order is re-derived (#1333);
# warp to the stage you need instead. The verified input-driven seam today is
# BLINDS: WARP BLINDS -> CROSS -> [QA_STAGE] stage=2 (INGAME)
# (tests/integration/cases/blinds_select_to_ingame.case).
#
# Status 2026-08-22:
#   capture_menu.qa.txt        WORKING  — state captured locally, not committed (#2633)
#   capture_blinds.qa.txt      BLOCKED  — B1 (post-start_run freeze), see README
#   capture_ingame.qa.txt      BLOCKED  — B1
#   capture_gameover.qa.txt    BLOCKED  — B1
#   capture_shop.qa.txt        BLOCKED  — B1 (+ win-probability retry loop)
