---
type: doc
status: deprecated
area: tooling
tags: [mcp, ppsspp, historical]
---

# mcp-ppsspp viability spike (2026-09-05)

**Historical** — The mcp-ppsspp viability spike — what the debugger can and cannot do. Dated record (2026-09-05); it reads as what was found then, not as guidance now.
**Verdict: viable as an opt-in interactive QA/debug MCP; NOT a CI/headless replacement.**
Wired as an MCP server in each host agent's own config (originally `.opencode/opencode.json → mcp.ppsspp`,
retired with the opencode platform in #1384); enable per-session.
Launcher: `scripts/ppsspp-mcp-wrapper.sh` (port discovery + fail-fast).

## Measured results (PPSSPP v1.20.4 SDL macOS, PSPalatro EBOOT, Node v24.16.0)

| Probe | Result | Latency |
|---|---|---|
| `npm install + build` (mcp-ppsspp@0.2.0 source) | clean, first try | ~15s |
| WS connect `ws://127.0.0.1:<port>/debugger` | OK headless + GUI | ~25ms |
| `version` / `game.status` | OK (Title/DiscID PSPALATRO, running) | 1–6ms |
| `memory.read_u8/u32`, `read_range`, `readString` | OK | ~1ms |
| `input.buttons.press` (start/down) | OK, no error | ~400ms |
| `cpu.status` (pc in `0x088xxxxx`, ticks) | OK | ~1ms |
| `cpu.stepping` → `cpu.resume` round-trip | OK (correct `Neither CPU or GPU is stepping` error when skipping pause) | — |
| `cpu.breakpoint.add/list/remove` | OK incl. disasm echo (`addiu v0,v0,0x1`) | — |
| `gpu.buffer.renderColor/renderDepth/screenshot` | **FAIL on all backends × both games** (`PPSSPP error: Could not download output`) | — |
| Full MCP E2E via wrapper (`listTools` → 24 tools → `ping`/`get_info`/`read32`) | OK, clean shutdown | — |
| `memory.write_*` live | NOT exercised (code path identical to reads; treat as unverified) | — |

Screenshot control: Cavestory (EBOO00649) fails identically on software + Vulkan,
so the failure is systemic to the macOS SDL build, not game-specific. Visual QA
stays on the existing F12/`screencapture` flows; re-test screenshots after a
PPSSPP upgrade. (`verify-screenshot.cjs` upstream passes on the author's Windows
setup — platform gap, consider filing upstream with these repro steps.)

## Port discovery (must-know)

The debugger port is **dynamic**. Observed `50740` (= `RemoteISOPort` in
`ppsspp.ini`) most launches, but `52398` once. Resolution order in the wrapper:
`$PPSSPP_PORT` → `RemoteISOPort` in
`~/.config/ppsspp/PSP/SYSTEM/ppsspp.ini` → `lsof` scan for a `ppsspp` LISTEN
socket. Always go through the wrapper; never hardcode the port.

## Stability notes (macOS SDL)

- PPSSPP died 4–5× during the spike (GUI + headless): one `EXC_BAD_ACCESS`
  (audio HAL thread, `SIGSEGV`), one `EXC_BREAKPOINT`/`SIGKILL` (Foundation
  abort). Unrelated to MCP traffic (deaths also occurred idle).
- mcp-ppsspp auto-reconnects on next tool call after a PPSSPP restart (v0.1.2+).
- Guidance: keep MCP-driven sessions **short-lived** (boot → probe → kill),
  matching the existing 30s CI windows. For interactive use, consider disabling
  sound (`[Sound] Enable = False` in `ppsspp.ini`) — unproven, may dodge the
  audio-thread crash.
- Headless WS works fine (connect + reads + breakpoints), but headless VRAM
  reads all-zero (pre-existing golden limitation) and screenshots fail there too.

## Part 2 follow-up (2026-09-05 evening): connection churn kills faster

- ~10 more deaths (SIGSEGV, SIGBUS, Foundation abort) across both games and
  `-i`/JIT: every instance dies within ~1–3 min regardless of traffic, but
  rapid separate WS connections (one per shell invocation) trigger death
  within seconds, while a **single connection with many ticketed calls stays
  up** (7-call breakpoint lifecycle verified twice).
- Consequence, now implemented: `scripts/ppsspp-debug.cjs batch "a | b | c"`
  multiplexes many steps over one connection; the crash-triage runbook
  (`psp-test` §8.7) mandates batching and forbids one-command loops.
- `0xDEADBEEF` in `at/v0-v1/a0-a3/t0-t8` is PPSSPP's uninitialized-register
  marker — trust `pc/sp/ra/s0-s8` only (runbook documents this).
- Shell client verified live: `info`, typed `read`, 32B hex dump,
  `bp add/list/remove` (with disasm echo), `press` sequences, `pause/resume`,
  `regs` — all green inside one batch on Cavestory + PSPalatro.

## Part 4 execution notes (2026-09-05/06): first end-to-end test, blocked

Goal was warp-to-blinds + CROSS → stage 1→2. Got as far as a fully working
read/observe harness; the transition assert itself is blocked:

- **Proven:** `g_game_counter` (own nm symbol) advances live (0→68→256) —
  base addresses from `psp-nm` are correct and the loop runs. Host-`offsetof`
  printer (`gcc -I src -DHOST_TEST`) gives stage/zone/ante/blind offsets;
  bases shift per rebuild (warp `g_game_state` 0x09293FE0 vs normal
  0x09293F20) — always re-`nm` the deployed ELF.
- **Suspect 1 — compile-time warp silently skips:** `game_loop.c:76`
  `if (g_game_counter == 0 && !no_input)` where
  `no_input = automated_event_run()`. If a boot transition event runs on
  frame 0, the single-use warp never fires (stage stayed 0 at 55s+).
  Unverified — do not file yet; confirm by reading `stage` on a boot with
  no opening event, or add a retry/log line.
- **Suspect 2 — input delivery unverified:** every `press`/`hold` was
  WS-accepted but `g_pad.Buttons` (+4 from `g_pad` symbol) read 0 during
  holds and no transition ever followed. Could be debugger-path vs poll
  timing at ~8fps headless-software. Verify with
  `hold cross | read <g_pad+4>` on a running loop before trusting input.
- **Environment:** dev `ppsspp.ini` (`DEBUGGERLevel=9`) slows boot ~10× —
  hermetic `HOME` copy with levels at 1 boots in ~45s. Mac at load 31 /
  ~60MB free produced 25 crash reports in an evening; check `uptime` first.
- Normal (non-warp) build rebuilt + redeployed after the experiments
  (`build/.makeflags` warp-free). New script verbs from this session:
  `hold`, `release`, `sleep` (see `psp-test` §8.7).
- #1061 hunt is queued behind the same live loop — same blockers apply.

## CI stance

Keep `tests/integration/ppsspp_headless_smoke.sh` + `TEST_MODE` polling as the CI
path. MCP supplements CI only (e.g. post-failure register/memory triage against
a locally reproduced GUI run). Do not gate CI on the MCP server until upstream
adds savestate + working macOS screenshot paths.

## Safety gating

`enabled: false` by default. Start new sessions read-only
(`ping/get_info/read*/get_registers/screenshot`); enable `write*/breakpoint/
press*` deliberately per session. A stray `write_u32` to game RAM or a leftover
breakpoint corrupts the run with no undo (no savestate API).
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
