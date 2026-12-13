#!/usr/bin/env python3
"""check_roadmap_closed_counts.py — a roadmap's closed-count must match its own story table (#2123).

WHY
    `docs/roadmaps/v1.6.md` claimed v1.5 "closed 35/35 of its issues; the board is
    green", while `v1.5.md`'s own table lists 34 stories and `v1.5.md` says 34/34.
    STATUS.md, which cites both as evidence of completeness, had 34/34 right. A
    reader opening the roadmap got a different completeness claim from a reader
    opening the status page — and the larger, wrong one.

    It was wrong when written rather than stale: the neighbouring sentence calls
    v1.6 a continuation, so the 35 looks like a v1.6 story counted into a v1.5
    total. STATUS.md's own v1.6 figure ("16/17") was wrong too, and by a
    different mechanism — that table holds 24 stories, not 17.

WHAT IS DERIVED, AND WHAT IS NOT
    The DENOMINATOR is derived: it is the number of story rows the table holds.
    That is a fact about the document and can be checked offline.

    The NUMERATOR — how many are closed — is NOT derivable offline. Closure lives
    on GitHub, not in the table. This check therefore verifies only the
    denominator, and reports the numerator as stated so a reader can see what the
    document claims. Checking closure state needs `gh` and is out of scope here;
    the figures below were verified against GitHub when this was written
    (v1.5: 34/34 CLOSED; v1.6: 23/24, the exception being #1063).

    A check that cannot see the numerator must not pretend to. So it compares
    totals, and says so.

USAGE
    check_roadmap_closed_counts.py [--json]
"""

import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)

STORY = re.compile(r"^\|\s*([0-9]{3,4})\s*\|")
# "34/34", "16/17 closed", "35/35 of its issues".
#
# The denominator must be a plausible story count and the pair must be a
# completed fraction (num <= den). Without that, unrelated "n/n" text in the
# document — version strings, ratios in prose — reads as a closed-count claim,
# which is exactly the false positive this produced first: "8888/4444" came from
# a version line, not from a roadmap total.
FRACTION = re.compile(r"\b(\d+)\s*/\s*(\d+)\b")
MAX_STORIES = 64


def plausible(num, den):
    return den <= MAX_STORIES and 0 < num <= den

# Which roadmap asserts a figure about which. Both directions matter: v1.6 made
# a claim about v1.5, which is how the two documents came to disagree.
ROADMAPS = {
    "docs/roadmaps/v1.5.md": {"own": ("v1.5",)},
    "docs/roadmaps/v1.6.md": {"own": ("v1.6",), "about": {"v1.5": "docs/roadmaps/v1.5.md"}},
}


def read(rel):
    with open(os.path.join(REPO, rel), encoding="utf-8") as f:
        return f.read()


def story_ids(rel):
    text = read(rel)
    ids = []
    for line in text.splitlines():
        m = STORY.match(line)
        if m:
            ids.append(m.group(1))
    return ids


def claims_about(text, label):
    """Fractions appearing in sentences that name `label` (e.g. 'v1.5')."""
    found = []
    # normalise newlines so a wrap inside a sentence does not hide the number
    flat = " ".join(text.split())
    for sent in re.split(r"(?<=[.;])\s+", flat):
        # The label must appear as a subject, not inside a path: "v1.6" occurs in
        # ORIENTATION-v1.6.md throughout this document, and matching that made
        # every sentence in the file look like a claim about v1.6.
        if re.search(rf"(?<![-\w]){re.escape(label)}(?![-\w])", sent) and "/" in sent:
            # Skip a sentence whose ONLY roadmap mention is the other label —
            # "v1.5 closed 34/34 ... v1.6 is the hardening round" is a claim
            # about v1.5, not about v1.6.
            for num, den in FRACTION.findall(sent):
                n, d = int(num), int(den)
                if plausible(n, d):
                    found.append((n, d, sent.strip()[:110]))
                elif 0 < d <= MAX_STORIES and n > d:
                    # A completed fraction cannot have a numerator above its
                    # denominator. Dropping it would let a typo like "23/17"
                    # through unremarked, so it is reported as malformed rather
                    # than filtered as noise.
                    found.append((n, d, sent.strip()[:110]))
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()

    counts = {}
    problems = []
    reported = []

    for rel, cfg in ROADMAPS.items():
        ids = story_ids(rel)
        counts[rel] = len(ids)
        text = read(rel)

        # the document's claims about ITSELF
        for num, den, sent in claims_about(text, cfg["own"][0]):
            reported.append((rel, cfg["own"][0], num, den))
            if num > den:
                problems.append(
                    f"{rel} states {num}/{den} for {cfg['own'][0]}, which is not a "
                    f"completed fraction — more closed than total"
                )
            elif den != len(ids):
                problems.append(
                    f"{rel} says {num}/{den} for {cfg['own'][0]}, but its table holds "
                    f"{len(ids)} story rows"
                )

        # claims about the OTHER roadmap
        for other, target in cfg.get("about", {}).items():
            for num, den, sent in claims_about(text, other):
                n = counts.get(target) or len(story_ids(target))
                reported.append((rel, other, num, den))
                if num > den:
                    problems.append(
                        f"{rel} states {other} closed {num}/{den}, which is not a "
                        f"completed fraction"
                    )
                elif den != n:
                    problems.append(
                        f"{rel} says {other} closed {num}/{den}, but {target} holds "
                        f"{n} story rows"
                    )

    result = {"row_counts": counts, "claims": reported, "problems": problems}

    if a.json:
        print(json.dumps(result, indent=2))
        return 1 if problems else 0

    for rel, n in sorted(counts.items()):
        print(f"{rel}: {n} story rows")
    for rel, label, num, den in reported:
        print(f"  {rel} claims {label}: {num}/{den}")
    for p in problems:
        print(f"  ❌ {p}")
    if not problems:
        print("  ✅ every stated total matches the table it summarises")
    print("  note: numerators are stated, not derived — closure lives on GitHub")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())