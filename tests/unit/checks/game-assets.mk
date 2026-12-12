# #2609: the path deny list for game-derived assets.
#
# Both directions are asserted against a throwaway repo: a derived path is refused and
# named (including after `git add -f` and a `git mv`), and assets/originals/editions.png
# — ours, written by tools/generate_ui_assets.py — is not. So is the deferral: the 68
# golden frames are NOT refused while #2617 owns that decision. Plus the two states that
# must not read as a pass: an unreadable index and a rule table that stopped matching.
check-no-game-assets-selftest:
	@bash ./check_no_game_assets_selftest.sh
