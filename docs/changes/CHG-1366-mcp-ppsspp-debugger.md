---
type: change
status: archived
area: project
tags: [chg, mcp,ppsspp,debugger]
created: |
---

# CHG-1366-mcp-ppsspp-debugger

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

Agents doing PSP-latro development need reliable access to PPSSPP's debugger — reading
game memory, inspecting MIPS registers, querying game state, pressing buttons. `mcp-ppsspp`
provides this over the WebSocket debugger protocol, but only if it can reach PPSSPP, and
the debugger port is dynamic per launch (observed 50740, 52860, 52992, 64841, 55215,
55299). The server pins `PPSSPP_PORT` at construction time with no default, so it cannot
recover when PPSSPP restarts on a new port.

This work was built and committed on the `project-isolation/psp-self-contained` line
(`3469a463`, `7a895b04`), which never reached `main`. main documents the spike
(`docs/mcp-ppsspp-spike.md`) and carries `scripts/ppsspp-debug.cjs`, but is missing the
wrapper and the patched tarball entirely — so the enablement is still unlanded on the
integration line, despite its predecessors #1241 (MCP integration) and #1263 (MCP script
bug batch) being closed.

## Approach

Port the two artifacts main genuinely lacks, and nothing else. The branch is 527 commits
behind, so its raw diff would revert main's newer work on every file it also touched —
the merge-safety rule is that anything of main's removed that is not a targeted fix
reverts to main's.

### `scripts/ppsspp-mcp-wrapper.sh` — new launch wrapper

- Discovers the port via `scripts/ppsspp-port.sh` (shared with `scripts/ppsspp-debug.cjs`).
- Reachability-checks with `nc -z` (falling back to `/dev/tcp`) before exec, so it fails
  fast when PPSSPP isn't up rather than booting a server whose every tool call times out
  after 10s each.
- Execs the project-local pinned install directly — `mcp-ppsspp-install/node_modules/
  mcp-ppsspp/dist/index.js` via Node's ESM loader. No `npx` at launch.
- Committed executable (mode 100755).

### `mcp-ppsspp-0.2.0.tgz` — rebuilt with patched `ppsspp.js`

- `resolvePort()` re-reads the port through `ppsspp-port.sh` (`execSync`);
  `tryFreshPort()` is called from `ensureConnected()` on connection failure: it
  re-resolves the port, opens a fresh WebSocket and retries the pending call once.
- Env-driven `PPSSPP_PORT_SCRIPT` with a relative `import.meta.url` fallback, so the
  committed tarball is portable across worktrees — no hardcoded machine path.
- Single retry per failed call, no loop: macOS SDL PPSSPP is flaky under WebSocket
  churn, and a retry loop against a dead target would burn CPU.

### `scripts/README.md` — entry for the new wrapper

### Deliberately NOT ported: `scripts/ppsspp-port.sh`

The isolation line also reordered port precedence to lsof-first. main's
`scripts/ppsspp-port.sh` is already newer and strictly better, and taking the branch
version would revert four fixes main gained from #1263 — so main's file stands unchanged:

- `port_open()` liveness probe: an ini hit is trusted only when something actually
  listens there, so a stale `RemoteISOPort` already falls through to the live scan
  instead of shadowing it — the same bug the reordering targeted, fixed more robustly.
- `PPSSPP_PORT` numeric validation (FATAL on non-numeric) — the branch version drops it.
- Comment-safe ini parse via `sed -E`, so trailing-comment digits are not mangled — the
  branch's `sed 's/[^0-9]//g'` reintroduces exactly that mangling.
- Loopback-aware lsof match on `":[0-9]+ (LISTEN)"` — the branch matches `\*:[0-9]+`,
  which cannot see `RemoteDebuggerLocal`'s `127.0.0.1:port` binding, so its own live
  scan is the weaker of the two.

The new wrapper works unchanged against main's port script.

## What agents get

24 tools: `ppsspp_ping`; `ppsspp_get_info`; `ppsspp_read8`/`read16`/`read32`/`read_range`/
`read_string`; `ppsspp_write8`/`write16`/`write32`/`write_range`; `ppsspp_get_registers`;
`ppsspp_set_register`; `ppsspp_press_button`/`press_buttons`; `ppsspp_send_analog`;
`ppsspp_pause`/`resume`/`step`/`reset`; `ppsspp_screenshot`; `ppsspp_breakpoint_add`/
`breakpoint_remove`/`breakpoint_list`.

## Tasks

- [x] `scripts/ppsspp-mcp-wrapper.sh` added (100755), fails fast when PPSSPP is down
- [x] `mcp-ppsspp-0.2.0.tgz` committed with patched, path-portable `ppsspp.js`
- [x] `scripts/README.md` entry added
- [x] `scripts/ppsspp-port.sh` left at main's newer version (four #1263 fixes preserved)
- [x] `docs/changes/CHG-1366-mcp-ppsspp-debugger.md` + `INDEX.md` row
- [x] `bash scripts/check-chg-record.sh` passes

## Verification

Both landed artifacts are byte-identical to the verified branch state (tarball sha256
`a87e92d005cc44c1491174…` == `hermes/<dispatch>:mcp-ppsspp-0.2.0.tgz`; wrapper blob
`aa4e1027` identical), so the following proofs carry to this change:

- Direct proof: a `PpssppClient` constructed with a wrong port (12345), `cpu.status` →
  connection failure → `tryFreshPort` re-resolved to the live port (55299) → reconnected
  → call succeeded — `tryFreshPort() re-resolved from wrong port 12345 to live port
  55299 and reconnected`.
- End-to-end: the patched server launched via the wrapper and driven over MCP stdio
  (`initialize` → `tools/list` → `tools/call`) → 24 tools discovered, real game data
  returned (`PSPalatro v0.14`, state: running).
- `scripts/ppsspp-debug.cjs batch "info | regs"` returns real game state and a full MIPS
  register dump against live PPSSPP (one connection, many calls, port re-resolved per
  invocation).
- Tarball verified identical to the installed patched copy by real extraction (5 marker
  occurrences in both).

## Known limitations

- macOS SDL PPSSPP is flaky under MCP WebSocket connections and can exit mid-session when
  the debugger connects or reconnects; the batch client (`scripts/ppsspp-debug.cjs`) is
  the more reliable path for live memory/register/input work.
- A full PPSSPP death still requires the MCP server (or Hermes) to be restarted against
  live PPSSPP — `tryFreshPort` handles the within-server reconnect when PPSSPP moves to a
  new port, not when the process exits entirely.
- An MCP client that ran discovery while PPSSPP was down holds a stale (empty) tool list;
  `hermes mcp test ppsspp` against live PPSSPP, or a Hermes restart, surfaces the 24
  tools. That is session lifecycle, not wiring.
- `mcp-ppsspp-install/` is not tracked; the committed tarball is what makes that pinned
  install reproducible. The Hermes wiring (`mcp_servers.ppsspp` in `~/.hermes/config.yaml`)
  is machine-local and outside this change set.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
