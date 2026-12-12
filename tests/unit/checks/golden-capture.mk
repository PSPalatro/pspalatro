# #2580: the golden harness must be able to say "nothing was judged" distinctly
# from "the picture is wrong". Two rules are asserted here, both without an
# emulator: the machine-wide capture lock, and the verdict table that turns a
# mismatch after a dead capture attempt into could-not-audit.
check-golden-capture:
	@bash ./check_golden_capture.sh
