# CHG-1766-headless-debugger-feasibility

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1766 asked whether a scripted-input playthrough harness is possible
headless — the issue's stated open question was "whether headless PPSSPP
exposes the debugger port at all (unproven — windowed does)".

## Verdict

YES, proven. Docs-only lane: feasibility answered, no harness built here.

## Evidence (headless, `--headless --graphics=software`, hermetic HOME)

- Boot log carries the real endpoint:
  `I[HTTP]: Net/HTTPServer.cpp:263 HTTP IPv6 server started on port 55299:
  debugger-webserver (ip: ::)` then `Core/WebServer.cpp:784 Entering web
  server loop. Listening on port 55299`.
- WebSocket `ws://[::1]:55299/debugger` (subprotocol
  `debugger.ppsspp.org`): **opens**.
- `input.buttons.press {button: cross, duration: 5}` → **returns OK**.
- `cpu.status` → `{stepping: false, paused: false, ticks: 12948628646}`
  — the CPU is live, so the debugger is driving a running emulator.

## Two fixes any future harness needs

1. **Port discovery must parse the boot log.** The debugger binds
   IPv6-wildcard only. `scripts/ppsspp-port.sh` (ini `RemoteISOPort` +
   `lsof … | grep ppsspp`) cannot see it — `lsof`, `lsof -a -p <pid> -i`
   and `netstat` all report nothing on that port while the socket works.
2. **The socket URL needs the IPv6 host.** `scripts/ppsspp-debug.cjs`
   builds `ws://${host}:${port}/debugger` with an IPv4 host and gets
   connection refused; `[::1]` connects.

## Notes

- The RENDER_TEST build is the wrong subject for this: it self-exits on
  its frame counter (observed dying mid-test, ~104 min CPU in 30 s wall
  with framebuffer dumps firing). Use a release EBOOT that idles.
- Protocol shape (for whoever writes the harness): request
  `{event, ticket, ...params}`, reply `{event, ticket, ...}` or
  `{event: "error", message}`; tickets are strings (`t1`, `t2`).
- Not done: the harness itself, dump cadence, per-flow budget. Those are
  the sizing decision this lane deliberately left open.
