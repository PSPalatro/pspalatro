# #2479: a NEW check is this file, not a paragraph appended to tests/unit/Makefile.
#
# The Makefile includes checks/*.mk, gen_check_targets.sh reads them (with the
# Makefile) to derive .PHONY and CHECK_TARGETS, and check_gate_wiring.sh proves the
# recipe through `make -n`. Two lanes adding a check add two files, so neither
# touches a line the other edits — the append-only conflict this issue removes.
#
# This target is the first check defined this way, deliberately: the mechanism is
# exercised by `make run` on every run, not only by a fixture.
check-gen-check-targets-selftest:
	@bash ./check_gen_check_targets_selftest.sh
