#!/usr/bin/env bash
# check-python-env.sh — require the Python host tools assume (3.11+ with Pillow).
#
# WHY THIS EXISTS
# Host build/asset tools import `tomllib` (stdlib in 3.11+) and Pillow. On a
# machine where `python3` resolves to an older system interpreter the gates failed
# later as confusing build errors (`python 3.11+ is required for tomllib`,
# `PIL (Pillow) required`), after the agent had already lost a round to them.
# This preflight turns that into one actionable error before the gate starts.
#
# Usage:
#   bash scripts/check-python-env.sh            # verify, print OK line
#   bash scripts/check-python-env.sh --quiet    # verify, print only on failure
#
# Override the interpreter for a negative test with PYTHON_BIN=/path/to/python3.
# Exit codes: 0 ok, 2 environment not usable.
set -uo pipefail

QUIET=0
for arg in "$@"; do
    case "$arg" in
        --quiet) QUIET=1 ;;
        -h | --help) sed -n '2,16p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "check-python-env: unknown argument '$arg'" >&2; exit 2 ;;
    esac
done

PY="${PYTHON_BIN:-python3}"
if ! command -v "$PY" >/dev/null 2>&1; then
    echo "ERROR: no Python interpreter found (looked for $PY)." >&2
    echo "  Install Python 3.11+ with Pillow, or put Python 3.12 first on PATH." >&2
    exit 2
fi

python_version="$("$PY" --version 2>&1 || echo unknown)"
if ! "$PY" -c 'import sys; raise SystemExit(0 if sys.version_info >= (3, 11) else 1)' >/dev/null 2>&1; then
    echo "ERROR: host tools need Python 3.11+ (found $PY: $python_version)." >&2
    echo "  The edit gate, asset pipeline and status generator use tomllib and Pillow." >&2
    echo "  Put Python 3.12 first on PATH for this shell, for example:" >&2
    echo "    export PATH=\"/Library/Frameworks/Python.framework/Versions/3.12/bin:\$PATH\"" >&2
    echo "  Then re-run this command. See docs/project/WORKFLOWS.md#build." >&2
    exit 2
fi

if ! "$PY" -c 'import PIL' >/dev/null 2>&1; then
    echo "ERROR: $PY ($python_version) cannot import Pillow." >&2
    echo "  The asset pipeline and edit gate need Pillow; install it for this interpreter:" >&2
    echo "    $PY -m pip install Pillow" >&2
    echo "  Then re-run this command. See docs/project/WORKFLOWS.md#build." >&2
    exit 2
fi

if [ "$QUIET" -eq 0 ]; then
    echo "check-python-env: OK ($PY: $python_version, Pillow present)"
fi
exit 0
