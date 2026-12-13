# GH #2635: an absent manifest src names the step that produces it.
#
# The control runs the real checker against fixture trees, moving one derived
# file aside and restoring it, so it needs no licensed copy and writes nothing
# under assets/originals/.
check-asset-pipeline-hint:
	@python3 ./check_asset_pipeline_manifest_hint.py

# GH #2606: the deploy set is the list deploy-assets.sh DECLARES, not the files that
# happen to be on disk. On a clean public tree the derived textures are absent until
# `make assets-from-game` runs, and resolving the list against disk reported
# BlindChips.png and chips.png as "shipped by no deploy set" — false, and a gate that
# fails on the tree it ships. The control drives the checker against fixture trees:
# a derived literal is covered and named in a note, a literal nothing produces is a
# finding, and a name no set lists still fails, so the check was taught rather than
# silenced.
check-asset-pipeline-loads:
	@python3 ./check_asset_pipeline_derived_deploy_set.py

# GH #2606: `make verify-assets` has a third state. On a tree with no game-derived
# art, two of its five parts cannot be judged — and the ways to get that wrong are
# symmetric: green would be a check passing because the skipped thing was skipped,
# red would be a defect reported on a tree that is correct as published. The
# control drives the real driver against stub parts, so it pins the mapping (0 pass /
# 1 findings / 2 error / 3 could-not-audit), that findings beat a deferral, that a
# part returning 2 *with the art present* is an error rather than a deferral, and
# that each part's command in the driver matches its Makefile target.
check-verify-assets:
	@bash ./check_verify_assets_selftest.sh
