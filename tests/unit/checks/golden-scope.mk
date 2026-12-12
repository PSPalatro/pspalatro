# #2566: the record path derives its screen set from the diff, the way the compare
# path does. The derivation is pure, so its answers are pinned here with fixtures —
# no git, no emulator.
check-golden-scope:
	@bash ./check_golden_scope.sh
