#!/usr/bin/env python3
"""check-golden-stale.py — how far each golden's anchor has drifted (#2480).

Runtime-free. Answers one question per screen:

    has any commit since this screen's *anchor* touched the files that draw it?

That is the same question `tests/unit/check_golden_fixtures.py` prints under
"declared sources since each anchor (#1600)". It is factored out here because the
merge gate needs a *machine-readable* answer and a single verdict: the fixture
checker reports and always exits 0 for drift, so a gate that shelled out to it
could not tell "no screen moved" from "fourteen screens moved".

Nothing is re-derived. The anchor parser, the per-screen `sources` map, the
integration-line resolver and the drift query are imported from the fixture
checker, so this cannot become a second definition of "stale" (#2462's rule: one
owner per fact).

The bound is the number of declared-source commits since the anchor that is
still tolerated. It defaults to 0 — any commit that draws a screen after its
golden was recorded makes that screen stale — because that is the definition the
#1600 report already uses for "presumed stale". It is configurable for a lane
that deliberately freezes its goldens for a while (`--bound N` /
`GOLDEN_STALE_BOUND`).

Exit codes: 0 no stale screen · 5 at least one stale · 2 could not audit
(the integration line or a screen's source map could not be judged). "Could not
audit" is never 0: a report that did not run must not read as a clean one.

Usage:
  check-golden-stale.py [--bound N] [--json PATH] [--integration REF] [--all]
"""

import argparse
import importlib.util
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECKER = os.path.join(ROOT, "tests", "unit", "check_golden_fixtures.py")
RECORD = os.path.join(ROOT, "tests", "integration", "golden", "golden.json")
MAKEFILE = os.path.join(ROOT, "Makefile")


def load_fixture_checker():
    """Import the shipped fixture checker as a module — its functions are the map."""
    if not os.path.exists(CHECKER):
        raise SystemExit("COULD NOT AUDIT: %s is missing" % CHECKER)
    spec = importlib.util.spec_from_file_location("check_golden_fixtures", CHECKER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sweep_map(gf):
    """name -> RENDER_TEST_SCREEN, from the Makefile's GOLDEN_ALL_SCREENS."""
    if not os.path.exists(MAKEFILE):
        return {}
    with open(MAKEFILE) as fh:
        match = re.search(r"^GOLDEN_ALL_SCREENS\s*\?=\s*(.+)$", fh.read(), re.M)
    if not match:
        return {}
    out = {}
    for pair in match.group(1).split():
        name, _, slot = pair.partition(":")
        if slot:
            out[name] = slot
    return out


def update_var(gf):
    """The variable the Makefile's golden-update recipe forwards (#1602).

    A `GOLDEN_SCREENS=` assignment is silently ignored by that recipe, so the
    re-record command this report prints has to use the forwarded variable. Read
    it from the recipe rather than hardcoding a second copy.
    """
    if not os.path.exists(MAKEFILE):
        return None
    with open(MAKEFILE) as fh:
        match = re.search(r"bash scripts/golden-update\.sh\s+\$\((\w+)\)", fh.read())
    return match.group(1) if match else None


def main(argv=None):
    parser = argparse.ArgumentParser(add_help=True)
    parser.add_argument("--bound", type=int, default=int(os.environ.get("GOLDEN_STALE_BOUND", "0")),
                        help="declared-source commits since the anchor that are still tolerated "
                             "(default 0: any such commit makes the screen stale)")
    parser.add_argument("--record", default=RECORD)
    parser.add_argument("--json", default=None, metavar="PATH",
                        help="also write the per-screen verdict as JSON")
    parser.add_argument("--integration", default=None,
                        help="the line to judge the anchors against (default: the shared resolver)")
    parser.add_argument("--all", action="store_true",
                        help="print every screen, not just the stale and unjudged ones")
    args = parser.parse_args(argv)

    if args.bound < 0:
        print("COULD NOT AUDIT: --bound must be >= 0 (got %d)" % args.bound)
        return 2

    gf = load_fixture_checker()

    if not os.path.exists(args.record):
        print("COULD NOT AUDIT: no fixture record at %s" % args.record)
        return 2
    try:
        with open(args.record) as fh:
            record = json.load(fh)
    except (OSError, ValueError) as exc:
        print("COULD NOT AUDIT: %s is not readable JSON (%s) — nothing was established "
              "about these anchors" % (args.record, exc))
        return 2
    screens = record.get("screens") or {}
    if not screens:
        print("COULD NOT AUDIT: %s records no screens" % args.record)
        return 2
    build_screens = set(gf.build_number_screens(record))

    integration, integration_name, source, _tried, shadow_note = gf.choose_integration(args.integration)
    if integration is None:
        message = ("the integration line did not resolve: %s. A missing ref is not a "
                   "diverged anchor — nothing was established about these goldens" % source)
        print("COULD NOT AUDIT the golden anchors: %s" % message)
        if shadow_note:
            print("  %s" % shadow_note)
        if args.json:
            write_json(args.json, {
                "state": "could-not-audit", "reason": message,
                "integration": None, "bound": args.bound,
                "stale": [], "unjudged": sorted(screens), "screens": {},
            })
        return 2

    tip, _ = gf.git("rev-parse", integration)
    print("  golden stale-anchor audit: bound %d declared-source commit(s); integration %s @ %s"
          % (args.bound, integration_name, (tip or "?")[:8]))
    if shadow_note:
        print("  WARN %s" % shadow_note)

    sweep = sweep_map(gf)
    update = update_var(gf)
    detail = {}
    stale = []
    unjudged = []
    for name in sorted(screens):
        entry = screens[name] or {}
        declared = entry.get("sources")
        problems = gf.source_problems(name, declared)
        if problems:
            unjudged.append(name)
            detail[name] = {"reason": "; ".join(problems)}
            print("  UNJUDGED %-11s %s" % (name, "; ".join(problems)))
            continue

        anchor = gf.recorded_anchor_sha(entry.get("game_build"))
        if not anchor:
            unjudged.append(name)
            detail[name] = {"reason": "game_build names no commit"}
            print("  UNJUDGED %-11s its game_build names no commit, so nothing can be measured"
                  % name)
            continue
        _, exists_rc = gf.git("cat-file", "-e", "%s^{commit}" % anchor)
        if exists_rc != 0:
            unjudged.append(name)
            detail[name] = {"anchor": anchor, "reason": "anchor commit does not exist here"}
            print("  UNJUDGED %-11s anchor %s does not exist in this repository"
                  % (name, anchor[:8]))
            continue

        # A golden re-recorded on a feature branch names a commit that is not an
        # ancestor of the integration line — the branch may be based on an older
        # tip, and a commit cannot name itself. `anchor..integration` is still the
        # right query for "what has the line got that this frame's build has not":
        # for such an anchor it returns only the integration-only commits, which is
        # exactly the drift that could have moved the screen since the frame. What
        # is NOT judgeable is an anchor with no common history at all — there the
        # same query returns every integration commit and would read as maximally
        # stale. The fixture checker already fails a diverged anchor (#1252/#1339);
        # refuse to invent a staleness number for it here.
        _, mb_rc = gf.git("merge-base", anchor, integration)
        if mb_rc != 0:
            unjudged.append(name)
            detail[name] = {"anchor": anchor,
                            "reason": "anchor shares no history with the integration line"}
            print("  UNJUDGED %-11s anchor %s shares no history with %s — the fixture "
                  "checker reports this as a diverged anchor"
                  % (name, anchor[:8], integration_name))
            continue

        touched = gf.source_drift(anchor, integration, declared)
        if touched is None:
            unjudged.append(name)
            detail[name] = {"anchor": anchor, "reason": "git could not read the history"}
            print("  UNJUDGED %-11s git could not read the history since anchor %s"
                  % (name, anchor[:8]))
            continue

        behind, _ = gf.git("rev-list", "--count", "%s..%s" % (anchor, integration))
        count = len(touched)
        anchor_build = tip_build = None
        build_number_changed = False
        if name in build_screens:
            anchor_build, _ = gf.git("rev-list", "--count", "%s^{commit}" % anchor)
            tip_build, _ = gf.git("rev-list", "--count", "%s^{commit}" % integration)
            anchor_build = int(anchor_build or 0)
            tip_build = int(tip_build or 0)
            build_number_changed = bool(anchor_build and tip_build and anchor_build != tip_build)
        is_stale = count > args.bound or build_number_changed
        record_entry = {
            "anchor": anchor,
            "behind": int(behind or 0),
            "touches": count,
            "build_number_changed": build_number_changed,
            "anchor_build": anchor_build,
            "tip_build": tip_build,
            "commits": [{"sha": sha, "subject": subject} for sha, subject in touched],
        }
        if is_stale:
            stale.append(name)
            record_entry["rerecord"] = gf.rerecord_command(name, sweep, update)
        detail[name] = record_entry

        if is_stale:
            if build_number_changed:
                print("  STALE  %-11s build number changed since anchor %s (%d -> %d)"
                      % (name, anchor[:8], anchor_build, tip_build))
                if count:
                    print("         also %d declared-source commit(s) since the anchor" % count)
            else:
                print("  STALE  %-11s %d declared-source commit(s) since anchor %s (%s behind %s)"
                      % (name, count, anchor[:8], behind, integration_name))
            print("         re-record with `%s` where a runtime exists"
                  % record_entry["rerecord"])
        elif args.all:
            if name in build_screens and anchor_build is not None:
                print("  ok     %-11s %d declared-source commit(s) since anchor %s; build number "
                      "unchanged (%d)" % (name, count, anchor[:8], tip_build))
            else:
                print("  ok     %-11s %d declared-source commit(s) since anchor %s"
                      % (name, count, anchor[:8]))

    state = "could-not-audit" if unjudged else ("stale" if stale else "ok")
    print("")
    if stale:
        print("  %d of %d screen(s) stale beyond the bound (%d): %s"
              % (len(stale), len(screens), args.bound, ", ".join(stale)))
        print("  A stale anchor is a REPORT, not a pixel verdict: the screen may still match. "
              "A pixel mismatch on a stale screen needs a re-record; one on a clean screen "
              "needs investigation (#2480).")
    else:
        print("  No screen is stale beyond the bound (%d) — no declared source has moved since "
              "its anchor (#1600)." % args.bound)
    if unjudged:
        print("  COULD NOT AUDIT %d screen(s): %s — this is not a clean report."
              % (len(unjudged), ", ".join(unjudged)))

    if args.json:
        write_json(args.json, {
            "state": state,
            "integration": integration,
            "integration_name": integration_name,
            "bound": args.bound,
            "stale": stale,
            "unjudged": unjudged,
            "screens": detail,
        })

    if unjudged:
        return 2
    return 5 if stale else 0


def write_json(path, payload):
    with open(path, "w") as fh:
        json.dump(payload, fh, indent=2, sort_keys=True)
        fh.write("\n")


if __name__ == "__main__":
    sys.exit(main())
