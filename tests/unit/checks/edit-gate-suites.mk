# #2734: one failed suite must not leak rc into later suites.
check-edit-gate-suites:
	@bash ./check_edit_gate_suites.sh
