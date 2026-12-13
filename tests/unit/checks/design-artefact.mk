# GH #2692: a visual change follows an "agreed" wireframe, not a proposal.
#
# Fixtures only: a temp README and a stub `gh`, so the pool never touches the
# tracker or the network.
check-design-artefact:
	@bash ./check_design_artefact_selftest.sh
