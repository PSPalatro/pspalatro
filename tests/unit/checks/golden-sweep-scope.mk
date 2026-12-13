# #2583: a sweep's scope is the scope it prints. The dry-run, the GOLDEN_SCREENS refusal
# and the name/slot validation are pinned here — no emulator, no git, no boot.
check-golden-sweep-scope:
	@bash ./check_golden_sweep_scope.sh
