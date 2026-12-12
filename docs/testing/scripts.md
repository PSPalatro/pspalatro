---
type: doc
status: done
area: build
tags: [testing, automation, scripts]
priority: p1
---

# Automated Testing Scripts

**Current** — the scripts that actually drive an automated run of this build, and what each one is for.

## Host unit tests

```sh
make test          # tests/unit: the host-side suites (compiled for the host, no PSP runtime)
make test-visual   # the visual suites
```

These need no emulator and are the lane's commit gate.

## PPSSPP runs

| Script | What it does |
|---|---|
| `scripts/ppsspp-capture.sh` | Build, deploy and run EBOOT.PBP in PPSSPP — the usual way to get a frame or a log out of a change |
| `scripts/ppsspp-debug.cjs` | Shell-side debugger client: talks PPSSPP's debugger protocol directly (no MCP client needed) for input, memory reads and screenshots |
| `scripts/ppsspp-mcp-wrapper.sh` | Launches the mcp-ppsspp server with the debugger port auto-discovered, for agent-driven runs |
| `scripts/close-ppsspp.sh` | Shuts the emulator down cleanly after a run |

## Golden screens

| Script | What it does |
|---|---|
| `scripts/golden-sweep.sh` | Compares every committed golden, one screen per invocation — survives a run that hangs on one screen |
| `make golden-test` | The single-shot golden comparison |
| `scripts/golden-update.sh` | Re-records goldens after a deliberate change, verifying each new anchor before keeping it |

## Not here

This page used to carry inline listings for `test-smoke.sh`, `test-input.sh`, `test-memory.sh` and
`test-all.sh`, plus a test-results file to write into. None of those files was ever written, and the
CI the listings assumed has been retired — they were removed rather than left to read as
instructions a contributor should follow.

## See Also

- [[docs/testing/ppsspp|PPSSPP Testing]]
- [[docs/testing/automation|Automation Guide]]
- [[docs/qa/README|QA — how to functionally test]]
- [[HOME|Back to Home]]
