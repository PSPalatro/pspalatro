# #2555: the panel acceptance wrapper reports frozen goldens explicitly (never
# green), treats unreadable golden state as could-not-audit, and fails on panel checks.
check-panel-acceptance:
	@bash ./check_panel_acceptance.sh
