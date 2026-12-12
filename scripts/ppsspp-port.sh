#!/bin/bash
# ppsspp-port.sh — resolve PPSSPP's debugger WebSocket port.
# Prints the port to stdout; diagnostics go to stderr.
# Exit 0 on success, 2 when no candidate port can be determined.
#
# Precedence: $PPSSPP_PORT > RemoteISOPort in ppsspp.ini > live lsof scan
# for a ppsspp/PPSSPPSDL LISTEN socket. The port is dynamic per launch
# (observed 50740 and 52398), so never hardcode it — call this instead.
# Shared by scripts/ppsspp-mcp-wrapper.sh and scripts/ppsspp-debug.cjs.
set -u

# Probe whether something listens on a candidate port (loopback, either family).
port_open() {
  if command -v nc >/dev/null 2>&1; then
    nc -z -w 1 127.0.0.1 "$1" 2>/dev/null || nc -z -w 1 ::1 "$1" 2>/dev/null
  else
    (echo > "/dev/tcp/127.0.0.1/$1") 2>/dev/null
  fi
}

if [ -n "${PPSSPP_PORT:-}" ]; then
  case "$PPSSPP_PORT" in
    ''|*[!0-9]*)
      echo "[ppsspp-port] FATAL: PPSSPP_PORT is not numeric: $PPSSPP_PORT" >&2
      exit 2
      ;;
  esac
  echo "$PPSSPP_PORT"
  exit 0
fi

INI="${PPSSPP_INI:-$HOME/.config/ppsspp/PSP/SYSTEM/ppsspp.ini}"
if [ -f "$INI" ]; then
  # Capture the value field only (trailing comments may contain digits).
  PORT="$(grep -E '^[[:space:]]*RemoteISOPort[[:space:]]*=' "$INI" 2>/dev/null | tail -1 | sed -E 's/^[^=]*=[[:space:]]*([0-9]+).*/\1/')"
  case "$PORT" in
    ''|*[!0-9]*) PORT="" ;;
    *) [ "$PORT" -ge 1 ] && [ "$PORT" -le 65535 ] || PORT="" ;;
  esac
  # An INI hit is only trusted when something actually listens there —
  # a stale RemoteISOPort (new dynamic port per launch) falls through
  # to the live scan below instead of shadowing it.
  if [ -n "$PORT" ] && port_open "$PORT"; then
    echo "$PORT"
    exit 0
  fi
fi

if command -v lsof >/dev/null 2>&1; then
  # Match the trailing ":port (LISTEN)" regardless of bind address —
  # RemoteDebuggerLocal binds localhost (127.0.0.1:port), not *:port.
  PORT="$(lsof -iTCP -sTCP:LISTEN -P -n 2>/dev/null | grep -i ppsspp | grep -oE ':[0-9]+ \(LISTEN\)' | grep -oE '[0-9]+' | head -1)"
  if [ -n "$PORT" ]; then
    echo "$PORT"
    exit 0
  fi
fi

echo "[ppsspp-port] FATAL: could not determine PPSSPP debugger port." >&2
echo "  1. Launch PPSSPP and load a game (EBOOT/ISO)." >&2
echo "  2. Settings > Tools > Developer Tools > check 'Allow remote debugger'." >&2
echo "  3. Re-run, or set PPSSPP_PORT explicitly to the port shown in that dialog." >&2
exit 2
