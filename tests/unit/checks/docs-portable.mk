# #2611: docs/ publishes, so the corpus carries no local coordinate. The lint is the
# rule; this drives it and its scrub against a throwaway repo in both directions —
# a leak is refused and named, a relative path, date or issue number is not.
check-docs-portable-selftest:
	@bash ./check_docs_portable.sh
