# GH #2613: the export tool that produces the tree that would be published.
#
# Built-in validation only: every arm builds a throwaway git repo with a fixture
# guard, so the control needs no licensed copy and writes nothing into the tree.
check-export-public-tree:
	@python3 ./export_public_tree_selftest.py
