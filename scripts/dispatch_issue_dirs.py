#!/usr/bin/env python3
"""Which conflict directories does an ISSUE touch, as opposed to which ones an
agent has merely checked out?

#2158. The conflict rule keys on `agent["cwd"]` (dispatch.py, the `mine = set(
touches(agent["cwd"], conflict_dirs))` line), so it asks a question nobody
asked: not "will these two agents edit the same thing" but "does this agent's
worktree contain src/". All ten agent worktrees contain src/ and tests/unit/, so
the answer is always yes and the rule is a global mutex: one non-idle agent
excludes the other nine, for as long as it runs.

Demonstrated, not predicted. With all ten idle, dispatch proposed three pairs
(e3->2161, g->2158, d3->2157). e3 took #2161; twenty seconds later the other two
read "holds ['src', 'tests/unit'] already claimed by ['e3']" and #2157 -- which
touches only scripts/ -- was blocked by an agent working in src/.

So the clash has to be computed per ISSUE, from what the issue says it touches.
Fails CLOSED: an issue that names no resolvable source clashes with EVERY
conflict directory, i.e. the pre-#2158 behaviour. That direction matters and it
is the one #2108 and #2124 got wrong in the same week -- a gate that invents
"no conflict" from an unreadable list is a silent hole, and the whole point of
this function is that it may not be one.

Extraction is deliberately conservative:
  * only backticked spans, because that is the form a reader cannot misread as
    prose (the rule check-doc-index.py already applies to docs);
  * only paths that resolve to a real file in the tree;
  * a bare basename resolves ONLY when it is unique in the tree, because an
    ambiguous basename resolving to the wrong file would silently under- or
    over-report the conflict.
"""
import os
import re

# Conflict-directory prefixes, and the file suffixes an issue is likely to name.
# A conflict dir is matched on its FIRST path segment.
_BACKTICK = re.compile(r"`([^`]+)`")
_SOURCEY = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_./-]*\.[A-Za-z0-9]+")


def _candidates(body: str) -> list[str]:
    """Backticked spans in `body` that look like a path to a source file.

    Strips a trailing `:123` line reference and any surrounding punctuation, so
    `dispatch.py:894` yields `dispatch.py` and not `dispatch.py:894`.
    """
    out: list[str] = []
    for span in _BACKTICK.findall(body or ""):
        span = span.strip()
        # A line/col reference is common and is not part of the path.
        span = re.sub(r":\d+(?::\d+)?$", "", span)
        span = span.strip().rstrip(".,;:")
        for m in _SOURCEY.finditer(span):
            out.append(m.group(0))
    return out


def issue_dirs(root: str, body: str, conflict_dirs: list[str]) -> set[str] | None:
    """The conflict directories `body` says this issue touches.

    Returns a subset of `conflict_dirs`, or None when the issue's sources cannot
    be determined -- which the caller must read as "clashes with everything".

    None is returned for: an empty body, no backticked path, nothing that
    resolves to a real file, or an ambiguous basename. Every one of those is a
    case where claiming "no conflict" would be a guess.
    """
    dirs = {d.split("/", 1)[0] for d in conflict_dirs}
    if not dirs:
        return set()

    # Index the tree by basename once per call. Cheap relative to a `gh` call,
    # and this function runs at most once per issue in the free list.
    by_base: dict[str, list[str]] = {}
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d != ".git"]
        for name in filenames:
            by_base.setdefault(name, []).append(
                os.path.relpath(os.path.join(dirpath, name), root)
            )

    resolved: set[str] = set()
    saw_candidate = False
    for cand in _candidates(body):
        has_dir_prefix = "/" in cand
        if has_dir_prefix and cand.split("/", 1)[0] not in dirs:
            continue          # names a path outside every conflict dir
        # A bare basename has no first segment to check, so it is a candidate on
        # the strength of the basename lookup below. Skipping it here instead --
        # which is what this guard did at first -- made the unique-basename
        # resolution dead code, and `dispatch_issue_dirs_control.py` caught it.
        saw_candidate = True
        if os.path.isfile(os.path.join(root, cand)):
            resolved.add(cand)
            continue
        hits = by_base.get(os.path.basename(cand), [])
        # 0 hits: named a file that does not exist -> counts as no evidence.
        # >1 hits: ambiguous -> the loop's `saw_candidate` guard below still
        # leaves `resolved` short, and the whole call returns None.
        if len(hits) == 1:
            resolved.add(hits[0])

    if not saw_candidate or not resolved:
        return None
    # Map each resolved file onto the CONFLICT DIRECTORY that contains it, and
    # return those directory names verbatim -- not their first path segment.
    # `busy_dirs` is keyed by the entries of `conflict_dirs` ("tests/unit"), so
    # returning "tests" would intersect nothing and silently disable the rule:
    # the same class of quiet all-clear this function exists to prevent.
    out: set[str] = set()
    for path in resolved:
        for d in sorted(conflict_dirs, key=len, reverse=True):
            if path == d or path.startswith(d.rstrip("/") + "/"):
                out.add(d)
                break
    return out