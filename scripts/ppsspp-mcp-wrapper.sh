#!/bin/bash
# ppsspp-mcp-wrapper.sh — launch mcp-ppsspp with auto-discovered debugger port.
#
# PPSSPP's debugger WebSocket shares the disc-sharing port, which is dynamic
# per install/launch (usually RemoteISOPort from ppsspp.ini, but observed to
# differ, e.g. 50740 vs 52398). mcp-ppsspp requires PPSSPP_PORT with no
# default, so port discovery lives in scripts/ppsspp-port.sh (shared with
# scripts/ppsspp-debug.cjs) — never hardcode the port.
#
# Then fails fast when PPSSPP isn't reachable, and execs the pinned
# mcp-ppsspp release (0.2.0 spike-verified 2026-09-05; see docs/mcp-ppsspp-spike.md).
#
# Env:
#   PPSSPP_PORT / PPSSPP_HOST — passthrough (HOST defaults to 127.0.0.1)
#   PPSSPP_INI — override config path (default ~/.config/ppsspp/PSP/SYSTEM/ppsspp.ini)
set -u

HOST="${PPSSPP_HOST:-127.0.0.1}"

# Shared port discovery (env override → live lsof scan → ppsspp.ini).
# Live scan is ground truth when PPSSPP is running; ini is stale fallback only.
PORT="$(PPSSPP_PORT="${PPSSPP_PORT:-}" PPSSPP_INI="${PPSSPP_INI:-$HOME/.config/ppsspp/PSP/SYSTEM/ppsspp.ini}" bash "$(dirname "$0")/../scripts/ppsspp-port.sh")" || exit 2

# Fail fast when nothing listens (mcp-ppsspp would otherwise boot and every
# tool call would time out after 10s each).
if command -v nc >/dev/null 2>&1; then
  if ! nc -z -w 2 "$HOST" "$PORT" 2>/dev/null; then
    echo "[ppsspp-mcp-wrapper] FATAL: nothing listening on ${HOST}:${PORT}." >&2
    echo "  Start PPSSPP with 'Allow remote debugger' enabled, then re-run." >&2
    exit 2
  fi
else
  if ! (echo > "/dev/tcp/${HOST}/${PORT}") 2>/dev/null; then
    echo "[ppsspp-mcp-wrapper] FATAL: nothing listening on ${HOST}:${PORT}." >&2
    echo "  Start PPSSPP with 'Allow remote debugger' enabled, then re-run." >&2
    exit 2
  fi
fi

export PPSSPP_HOST="$HOST" PPSSPP_PORT="$PORT"
echo "[ppsspp-mcp-wrapper] PPSSPP debugger at ${HOST}:${PORT}" >&2

# Pin to the project-local install so this MCP does not depend on a global npm install.
# Uses Node's ESM loader directly (mcp-ppsspp is type: module) so the wrapper
# is deterministic and reproducible from the committed tarball + node_modules.
MCPSPPDIR="$(cd "$(dirname "$0")/../mcp-ppsspp-install" && pwd)"
exec node "$MCPSPPDIR/node_modules/mcp-ppsspp/dist/index.js" ${1+"$@"}
