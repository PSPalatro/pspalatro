# #2586: the golden comparison, driven against synthetic frames. Extracted from
# the harness's inline heredoc precisely so this can exist — the arithmetic that
# decides "where did it differ" should not need an emulator to prove.
check-golden-compare:
	@bash ./check_golden_compare.sh
