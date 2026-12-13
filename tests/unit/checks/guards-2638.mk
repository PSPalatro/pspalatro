# #2638: two guards for states nothing reported. Each target drives its guard's selftest
# against throwaway repositories; the guards themselves REPORT in session-start rather than
# gating here, because both findings are true of this tree today and a planned red teaches
# people to ignore red. Promote each to a blocking step once its finding set is empty:
#   check-tracked-ignored  — 5 paths (2 are #2609's press kit, 3 need a decision)
#   check-primary-checkout — 0 today; it fires the moment the integration checkout moves
check-primary-checkout-selftest:
	@bash ./check_primary_checkout.sh

check-tracked-ignored-selftest:
	@bash ./check_tracked_ignored.sh
