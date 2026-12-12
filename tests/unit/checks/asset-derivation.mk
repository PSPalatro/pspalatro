# GH #2616: the game-derived asset step.
#
# Built-in validation only: a synthetic archive at the real texture dimensions,
# so the control runs without a licensed copy and never writes into the tree.
check-asset-derivation:
	@python3 ./check_asset_derivation_selftest.py
