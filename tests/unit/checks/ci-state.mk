# #2589: the CI-state verdict, driven against a stub `gh`. The check existed for a
# week and was never run; this makes its wiring and both directions assertable
# without network, token or runner.
check-ci-state:
	@bash ./check_ci_state.sh
