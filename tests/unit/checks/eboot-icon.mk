# GH #2634: `make EBOOT.PBP` must build without the press-kit images.
#
# The icon and background were hard-coded to the game-derived press-kit PNGs, which
# #2609 excludes from the public tree, so the EBOOT's dependency named a file the tree
# does not carry. They now come from our own SVG pipeline, and the artifact is read
# after packing so an icon-less PBP fails the build rather than shipping.
#
# The control builds PBPs from bytes and asks the checker about each — absence, a
# non-PNG section, a truncated container — and asserts that the Makefile still resolves
# its default media to the generated PNGs and packs through the checked wrapper.
check-eboot-icon:
	@python3 ./check_eboot_icon_selftest.py
