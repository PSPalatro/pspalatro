---
type: doc
status: done
area: project
tags: [visual,capture,protocol]
---

# Visual capture & review protocol (macOS)

**Current** — The macOS capture-and-review protocol for visual changes.
Functional QA (see `README.md`) requires a Vision review of a captured frame for any visual
change, but the capture path itself was undocumented — and the obvious tool for it is broken
on this platform. This records what actually works, verified on this host on 2026-09-10
against **PPSSPP v1.20.4** (debugger port resolved by `scripts/ppsspp-port.sh`).

---

## 1. What does not work

### MCP `ppsspp_screenshot` — broken on macOS

`ppsspp_ping` succeeds, then the screenshot tool fails:

```
ppsspp_ping        -> pong (PPSSPP v1.20.4)
ppsspp_screenshot  -> MCP call failed: MCPError: PPSSPP error: Could not download output
```

The rest of the MCP surface is unaffected (memory/register reads, pause/step/step-advance,
button presses all work). Do not build a visual loop on the screenshot tool until upstream
fixes the macOS download path.

### Window-targeted capture (`screencapture -l<windowid>`) — no window id obtainable

Enumerating windows needs Screen Recording permission. Measured probes:

| Probe | Result |
|---|---|
| `CGWindowListCopyWindowInfo` (unsandboxed python) | 6 windows only — `Cua Driver`, `Ghostty` ×2, `Dock` ×2, `Window Server`. No PPSSPP. |
| `System Events` → `window 1 of process "PPSSPPSDL"` | `Invalid index. (-1719)` — SDL's window is not AX-visible |
| `osascript` frontmost app | Works (`PPSSPPSDL`) — so process queries are fine, window queries are not |

`screencapture` itself is Apple-signed and captures fine; it is *enumeration* that is
blocked. Granting Screen Recording to the terminal/python restores `-l` and is the clean fix.

### `ppsspp.ini` window geometry — a stale default, not live position

```
WindowX = 240     WindowY = 177     WindowWidth = 0     WindowHeight = 0
```

Aiming a crop from those coordinates captured the terminal window, not the emulator —
macOS restores the real window position itself and does not write it back here. Do not use
`ppsspp.ini` geometry to target a capture.

---

## 2. What works

```bash
# Full screen — PPSSPP must be frontmost
screencapture -x <local>/tmp/frame.png

# A region, once the window position is known
screencapture -x -R<x>,<y>,<w>,<h> <local>/tmp/crop.png
```

- `-R` takes **points** and writes **2x pixels** on Retina. `-R240,177,480,272`
  produced a 960x544 PNG.
- A full-screen capture on this host is 2880x1800.
- `-x` suppresses the shutter sound, `-o` omits the window shadow when capturing a window.

Practical route while Screen Recording is ungranted: bring PPSSPP to the front, take a
full-screen capture, crop to the game region. For routine window-only frames, either grant
Screen Recording, or run PPSSPP fullscreen so no crop is needed.

---

## 3. Review discipline

**A single full-screen grab plus one vision pass is not evidence.** On the live build, two
passes over the same frame materially disagreed: one reported four menu buttons with
garbled glyph labels above them and a `hello world` placeholder box; a second pass over a
tighter crop showed a title bar, a logo fragment and desktop widgets instead. Because the
crop geometry was itself unverified, *neither* read could be trusted.

Rules that follow:

1. **Crop before asking.** Take the reading on a crop verified to contain only game content
   — no title bar, dock, or wallpaper. A reading taken over a guessed region is worthless.
2. **Corroborate every finding** on a second, tighter crop at native resolution. A finding
   that survives one pass only is unverified — do not file it.
3. **Record the build under test.** A running emulator may be another session's fresh deploy,
   possibly with a debug overlay compiled in; a defect there is not necessarily a shipped
   defect. Attribution requires knowing the commit and the build flags.

---

## 4. Why this matters

Visual defects here recur rather than accumulate. Four visual audits are closed —
#246 (all seven screens), #193 (ingame visual gaps), #837 (polish batch), #849 (visual
tier) — plus the production-readiness review #775, yet the same classes came back:
#1005 (sidebar renders black after a re-bake) and #453 (blind-select flicker/freeze after
"13 fixes"). The golden-frame gate that should catch such regressions cannot currently
fail (#1296). A review without a working capture path *and* a gate that can fail simply
re-finds the same defects.

---

## Related

- Functional QA infrastructure — `docs/qa/README.md`
- #1296 — golden-frame render regression test cannot fail
- #1063 — real-hardware verification bench (hardware-gated class; emulation cannot exercise it)
- #1315 — isolation-line divergence (build provenance matters for attributing findings)
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
