#!/usr/bin/env python3
"""Fail when two committed goldens are byte-identical.

A gate whose goldens are all the same frame is not a gate. If the capture
silently renders the menu for every screen (a warp that did not take, a stale
EBOOT, a mis-passed RENDER_TEST_SCREEN), every comparison still passes — the
goldens were captured broken, so they agree with the broken capture. Pairwise
distinctness is the cheapest evidence that the screens really are different
pictures.

It does NOT prove a frame is *right* (that is what review of the .png previews
and the deliberate --update-golden commit is for) — only that the gate is not
comparing a screen against itself.

Usage: check_distinct.py <screen> [<screen> ...]
Exit: 0 all distinct, 1 two screens share a frame, 2 a golden is missing.
"""

import hashlib
import os
import sys


def main(screens):
    if not screens:
        print("usage: check_distinct.py <screen> [<screen> ...]", file=sys.stderr)
        return 2

    here = os.path.dirname(os.path.abspath(__file__))
    by_sha = {}
    missing = []
    rows = []
    for screen in screens:
        path = os.path.join(here, "%s_frame_120.raw" % screen)
        if not os.path.exists(path):
            missing.append(path)
            continue
        with open(path, "rb") as fh:
            sha = hashlib.sha256(fh.read()).hexdigest()
        by_sha.setdefault(sha, []).append(screen)
        rows.append("  %-8s %s  %d bytes" % (screen, sha[:16], os.path.getsize(path)))

    if rows:
        print("golden files:")
        print("\n".join(rows))

    if missing:
        print("GOLDEN DISTINCT FAIL: no golden for %s" % ", ".join(missing), file=sys.stderr)
        print("  -> capture it with `make golden-update`.", file=sys.stderr)
        return 2

    dupes = {sha: names for sha, names in by_sha.items() if len(names) > 1}
    if dupes:
        print("GOLDEN DISTINCT FAIL: screens share a frame — the capture is not "
              "reaching them:", file=sys.stderr)
        for sha, names in dupes.items():
            print("  %s are all %s" % (", ".join(names), sha), file=sys.stderr)
        print("  -> check RENDER_TEST_SCREEN reached the build (a silent "
              "no-op rebuild is the usual cause).", file=sys.stderr)
        return 1

    print("golden distinctness OK: %d screens, %d distinct frames"
          % (len(screens), len(by_sha)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
