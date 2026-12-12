# GH #2627: `make -C tests/unit all` must work in a fresh worktree, with the art
# present, without anyone running the root bake first. The graph, not the art, was
# wrong: nine suites link src/ui/sidebar.c, which #includes the generated
# tex_geometry.h, and only tex_manifest.h had an edge (#2087).
#
# The control derives those suites from the Makefile and asks make whether each one
# is out of date when the header changes (-W, so nothing is generated or compiled),
# so it stays honest for a suite added later. It also asserts the header is the
# generator's output and that a warm tree does not re-bake.
check-clean-tree-build:
	@python3 ./check_clean_tree_build.py
