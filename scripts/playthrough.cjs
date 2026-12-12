#!/usr/bin/env node
// playthrough.cjs — #1766 headless input-flow harness (thin slice).
//
// WHAT IT DOES: boots a PLAYTHROUGH_TEST EBOOT headless, then drives a
// scripted button sequence, asserting the game's own state file after
// each step. The game writes `play_state.txt` every frame; the harness
// reads it. That channel is deliberate — reading emulated memory through
// PPSSPP's debugger segfaults the emulator on this host, while the
// file-write path is the same one the golden gate already proves
// byte-exact (see CHG-1766).
//
// EXIT: 0 all steps passed · 1 an assertion failed · 2 setup error
// (emulator, port, or state file never appeared).
"use strict";

const { spawn, spawnSync, execFileSync } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");
const os = require("node:os");

const REPO = path.resolve(__dirname, "..");
const EBOOT = process.env.PT_EBOOT || path.join(REPO, "EBOOT.PBP");
const PPSSPP = process.env.PT_PPSSPP || "ppsspp";
// A known-good deployed game dir (flat assets + Balatro.exe). The game
// cannot boot without it — init fails at archive_open and never reaches a
// frame, so the state file never appears. Same runtime the golden gate uses.
const RUNTIME = process.env.PT_RUNTIME || path.join(REPO, "build/deploy");
const FLOW = process.argv[2] || "menu-to-blinds";
const TIMEOUT_MS = parseInt(process.env.PT_TIMEOUT || "90000", 10);

const BUTTONS = new Set(["cross", "circle", "triangle", "square", "up", "down",
  "left", "right", "start", "select", "ltrigger", "rtrigger", "home"]);

// ── Flows ────────────────────────────────────────────────────────────────
// Each step: press tokens, then assert on state keys. `frame_bump`
// requires the frame counter to have advanced (proves the game is live).
// Stages: 0 menu, 1 blinds, 2 ingame, 3 shop, 4 game over, 5 you win.
const FLOWS = {
  // Menu → run setup → back → Play → blinds. The reachability slice:
  // every transition a player makes before their first hand.
  // Written against OBSERVED boot state, not assumed: a cold boot sits on
  // the splash (sub=13) and CROSS drops to the menu (sub=0). The first
  // version of this flow assumed boot-at-menu and CROSS→run-setup, and the
  // harness caught it — which is the point of the thing.
  "menu-to-blinds": [
    { name: "boot at splash", expect: { stage: 0, sub: 13, frame_bump: 1 } },
    { name: "splash → menu", press: "cross", expect: { stage: 0, sub: 0, frame_bump: 1 } },
    { name: "focus moves", press: "down", expect: { frame_bump: 1 } },
    { name: "focus to Play", press: "up", expect: { stage: 0, sub: 0, hl: 0, frame_bump: 1 } },
    { name: "enter run setup", press: "cross", expect: { stage: 0, sub: 2, frame_bump: 1 } },
    // Run setup's items are 0=deck, 1=stake, 4=seed, 2=start, 3=back, and it
    // navigates on key REPEAT — so this step holds (30 frames) where the
    // menu steps tap (8). One hold lands on Start (2); three wrapped past
    // it. Both were pinned by watching the harness report honestly.
    { name: "focus Start", press: "down:30", expect: { stage: 0, sub: 2, hl: 2, frame_bump: 1 } },
    // CROSS on Start begins the run: the run-start cover plays, then the
    // stage lands on BLINDS (stage=1). This is the slice's endpoint — the
    // flow's name is the promise it keeps.
    { name: "Start → blinds", press: "cross", timeout: 30000, expect: { stage: 1 } },
  ],
};

// ── Emulator ─────────────────────────────────────────────────────────────
function stateFile(home) {
  // The game writes to ms0:/PSP/GAME/PSPalatroBGTest/; PPSSPP mounts ms0
  // at one of two roots depending on build (v1.19 vs v1.20+), and the
  // golden harness installs into both. Find whichever appears.
  const candidates = [
    path.join(home, ".config/ppsspp/PSP/GAME/PSPalatroBGTest/play_state.txt"),
    path.join(home, ".config/ppsspp/PSP/PSP/GAME/PSPalatroBGTest/play_state.txt"),
    // #1829: a build whose EBOOT does not override the title mounts as
    // PSPalatro, and writes its state there. Search both ids in both roots.
    path.join(home, ".config/ppsspp/PSP/GAME/PSPalatro/play_state.txt"),
    path.join(home, ".config/ppsspp/PSP/PSP/GAME/PSPalatro/play_state.txt"),
  ];
  for (const c of candidates) if (fs.existsSync(c)) return c;
  return null;
}

function readState(home) {
  const f = stateFile(home);
  if (!f) return null;
  try {
    const out = {};
    for (const tok of fs.readFileSync(f, "utf8").trim().split(/\s+/)) {
      const i = tok.indexOf("=");
      if (i > 0) out[tok.slice(0, i)] = tok.slice(i + 1);
    }
    return Object.keys(out).length ? out : null;
  } catch { return null; }
}

function parsePort(logPath) {
  // The debugger binds IPv6-wildcard on a dynamic port printed only in the
  // boot log — invisible to lsof/netstat, so the ini and live-scan routes
  // in ppsspp-port.sh cannot see it. Parse the log instead.
  try {
    const m = fs.readFileSync(logPath, "utf8")
      .match(/on port (\d+): debugger-webserver/);
    return m ? m[1] : null;
  } catch { return null; }
}

class Debugger {
  constructor(port) {
    this.port = port;
    this.ticket = 1;
    this.pending = new Map();
  }
  connect() {
    return new Promise((resolve, reject) => {
      // [::1] matters: the bind is IPv6-wildcard only.
      const ws = new WebSocket(`ws://[::1]:${this.port}/debugger`,
                               ["debugger.ppsspp.org"]);
      this.ws = ws;
      const fail = (m) => reject(new Error(`debugger connect failed: ${m}`));
      ws.onopen = () => resolve();
      ws.onerror = () => fail("connection refused");
      setTimeout(() => { if (ws.readyState !== WebSocket.OPEN) fail("timeout"); }, 8000);
    });
  }
  call(event, params = {}) {
    return new Promise((resolve, reject) => {
      const t = `t${this.ticket++}`;
      const timer = setTimeout(() => {
        this.pending.delete(t);
        reject(new Error(`"${event}" timed out`));
      }, 10000);
      this.pending.set(t, { res: v => { clearTimeout(timer); resolve(v); },
                            rej: e => { clearTimeout(timer); reject(e); } });
      this.ws.send(JSON.stringify({ event, ticket: t, ...params }));
    });
  }
  wire() {
    this.ws.onmessage = (ev) => {
      let m;
      try { m = JSON.parse(String(ev.data)); } catch { return; }
      if (!m.ticket || !this.pending.has(m.ticket)) return;
      const p = this.pending.get(m.ticket);
      this.pending.delete(m.ticket);
      if (m.event === "error") p.rej(new Error(m.message || "error"));
      else p.res(m);
    };
  }
  async press(seq) {
    for (const tok of seq.split(",").map(t => t.trim()).filter(Boolean)) {
      const m = /^([a-z]+)(?::(\d+))?$/.exec(tok);
      if (!m || !BUTTONS.has(m[1])) throw new Error(`bad token: ${tok}`);
      // Default hold is a short TAP. Screens differ in what they listen
      // for: the main menu navigates on a plain press, while run setup
      // navigates on input_was_button_repeated — a 30-frame hold there
      // overshoots (one DOWN walked hl 0→3 and CROSS landed on Options).
      // A repeat-needing step therefore asks for it explicitly as
      // `button:frames` rather than the default moving for everyone.
      await this.call("input.buttons.press",
                      { button: m[1], duration: parseInt(m[2] || "8", 10) });
    }
  }
  // #1820: input.buttons.press takes its duration in emulated frames and
  // waits them out in real time, so it cannot land "exactly N key repeats".
  // A short press is below REPEAT_DELAY (24 ticks) and does nothing; a long
  // one fires several repeats at once. input.buttons.send merges per button
  // and holds across calls, so send{down:true} → wall-clock sleep →
  // send{down:false} gives a real hold of host-chosen length. Measured in
  // #1820: 300ms is inert, 1200ms advances focus by 4.
  async hold(button, ms) {
    if (!BUTTONS.has(button)) throw new Error(`bad button: ${button}`);
    await this.call("input.buttons.send", { buttons: { [button]: true } });
    await sleep(ms);
    await this.call("input.buttons.send", { buttons: { [button]: false } });
  }
  close() { try { this.ws.close(); } catch {} }
}

const sleep = ms => new Promise(r => setTimeout(r, ms));

async function main() {
  const flow = FLOWS[FLOW];
  if (!flow) {
    process.stderr.write(`unknown flow "${FLOW}" (have: ${Object.keys(FLOWS).join(", ")})\n`);
    process.exit(2);
  }
  if (!fs.existsSync(EBOOT)) {
    process.stderr.write(`no EBOOT at ${EBOOT} — build with: make EBOOT.PBP PLAYTHROUGH_TEST=1\n`);
    process.exit(2);
  }

  // Hermetic HOME: ppsspp needs its config to enable the debugger, and a
  // stale port in an existing ini shadows the real one.
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "pt-"));
  const iniDir = path.join(home, ".config/ppsspp/PSP/SYSTEM");
  fs.mkdirSync(iniDir, { recursive: true });
  const srcIni = path.join(os.homedir(), ".config/ppsspp/PSP/SYSTEM/ppsspp.ini");
  const ini = fs.existsSync(srcIni)
    ? fs.readFileSync(srcIni, "utf8")
    : "[Network]\nRemoteDebuggerLocal = True\n";
  fs.writeFileSync(path.join(iniDir, "ppsspp.ini"),
                   ini.replace(/RemoteISOPort = \d+/g, "RemoteISOPort = 51337"));

  // A free port of our own, so a stray emulator cannot shadow us.
  const logPath = path.join(home, "boot.log");

  // Install the runtime into BOTH candidate memstick roots, exactly as the
  // golden smoke does: PPSSPP mounts ms0 at one of them depending on build
  // (v1.19 vs v1.20+), and the game writes to
  // ms0:/PSP/GAME/PSPalatroBGTest/. The EBOOT is the one under test.
  if (!fs.existsSync(RUNTIME) || !fs.existsSync(path.join(RUNTIME, "Balatro.exe"))) {
    process.stderr.write(`FATAL: no usable runtime at ${RUNTIME} ` +
      `(needs Balatro.exe). Set PT_RUNTIME to a deployed game dir.\n`);
    process.exit(2);
  }
  // #1829: the game id is not always PSPalatroBGTest. PPSSPP derives the
  // ms0 game dir from the EBOOT's TITLE, and a build that does not override
  // it mounts as PSPalatro. Hardcoding one id made the harness install into
  // a directory the game never reads, so it booted with no assets and the
  // emulator exited before any state was written. Install into BOTH ids and
  // let the game find its own.
  const GAME_IDS = ["PSPalatroBGTest", "PSPalatro"];
  for (const root of [".config/ppsspp/PSP", ".config/ppsspp/PSP/PSP"]) {
    for (const id of GAME_IDS) {
      const dst = path.join(home, root, "GAME", id);
      fs.mkdirSync(dst, { recursive: true });
      // Copy CONTENTS, not the directory: BSD cp treats `src/.` as the
      // source directory itself, so `cp -rf $RUNTIME/. dst` lands the files
      // one level down (…/PSPalatroBGTest/pt-runtime/…) and the game boots
      // without its assets. The golden smoke gets away with it because it
      // runs under GNU coreutils; here an explicit readdir copy is the
      // portable form.
      for (const entry of fs.readdirSync(RUNTIME)) {
        execFileSync("cp", ["-rf", path.join(RUNTIME, entry), dst]);
      }
      fs.copyFileSync(EBOOT, path.join(dst, "EBOOT.PBP"));
    }
  }

  // Boot the INSTALLED EBOOT (…/GAME/PSPalatroBGTest/EBOOT.PBP), not the
  // repo copy: PPSSPP derives its GAME dir from the path it is handed, so
  // passing the repo EBOOT makes it mount a different, empty ms0 root and
  // the game boots without its assets. The golden smoke boots the
  // installed path for the same reason.
  // Boot the INSTALLED EBOOT, not the repo copy: PPSSPP derives its GAME
  // dir from the path it is handed, so passing the repo EBOOT makes it
  // mount a different, empty ms0 root and the game boots without its
  // assets. Boot the BGTest path for the same reason.
  const installed = path.join(home, ".config/ppsspp/PSP/GAME/PSPalatroBGTest/EBOOT.PBP");
  const emu = spawn(PPSSPP,
    ["--headless", "--graphics=software", installed],
    { env: { ...process.env, HOME: home }, stdio: ["ignore", "pipe", "pipe"] });
  const log = fs.createWriteStream(logPath);
  emu.stdout.pipe(log);
  emu.stderr.pipe(log);

  let exited = false;
  emu.on("exit", () => { exited = true; });

  const cleanup = () => {
    try { emu.kill("SIGKILL"); } catch {}
    if (process.env.PT_KEEP) { process.stderr.write(`  kept: ${home}\n`); } else { try { fs.rmSync(home, { recursive: true, force: true }); } catch {} }
  };

  // Wait for the state file — that, not the debugger, is the readiness
  // signal: it means the game booted AND the first frame was drawn.
  const t0 = Date.now();
  let st = null;
  while (Date.now() - t0 < TIMEOUT_MS) {
    if (exited) break;
    st = readState(home);
    if (st) break;
    await sleep(250);
  }
  if (!st) {
    process.stderr.write("FATAL: play_state.txt never appeared " +
      `(emulator ${exited ? "exited" : "alive"} after ${Math.round((Date.now()-t0)/1000)}s)\n`);
    process.stderr.write(`  boot log: ${logPath}\n`);
    cleanup();
    process.exit(2);
  }

  const port = parsePort(logPath);
  if (!port) {
    process.stderr.write("FATAL: no debugger port in boot log\n");
    cleanup();
    process.exit(2);
  }
  const dbg = new Debugger(port);
  try {
    await dbg.connect();
    dbg.wire();
  } catch (e) {
    process.stderr.write(`FATAL: ${e.message}\n`);
    cleanup();
    process.exit(2);
  }

  let failed = 0;
  let stepNo = 0;
  for (const step of flow) {
    stepNo++;
    if (step.press) {
      try { await dbg.press(step.press); }
      catch (e) { console.log(`FAIL ${stepNo} "${step.name}": ${e.message}`); failed++; continue; }
    }
    // #1820: `hold` is a wall-clock hold via input.buttons.send, for screens
    // that navigate on key repeat and cannot be walked by a fixed frame count.
    if (step.hold) {
      try { await dbg.hold(step.hold, step.ms || 1200); }
      catch (e) { console.log(`FAIL ${stepNo} "${step.name}": ${e.message}`); failed++; continue; }
    }
    // Assert EVERY key in expect, generically. An earlier version checked
    // only stage/sub/frame_bump, so a step asserting hl:3 reported ok while
    // hl was 0 — an unasserted key is a silent no-op that manufactures
    // greens. frame_bump is the one non-state key and is handled
    // separately; everything else must match a number in the file.
    const want = step.expect || {};
    const before = Number(readState(home)?.frame ?? 0);
    const stateKeys = Object.keys(want).filter(k => k !== "frame_bump");
    const settled = (s) => stateKeys.every(k => {
      const w = want[k];
      if (w === "≠0") return Number(s[k]) !== 0;
      return Number(s[k]) === Number(w);
    });
    const deadline = Date.now() + (step.timeout || 15000);
    let now = null;
    while (Date.now() < deadline) {
      await sleep(150);
      now = readState(home);
      if (!now) continue;
      if (stateKeys.length === 0) break;          // liveness-only step
      if (!settled(now)) continue;                // keep waiting for the state
      if (Number(now.frame) > before) break;       // settled AND progressing
    }
    const s = now || readState(home);
    const bad = [];
    if (!s) bad.push("no state file");
    else {
      for (const k of stateKeys) {
        const w = want[k];
        if (w === "≠0" ? Number(s[k]) === 0 : Number(s[k]) !== Number(w))
          bad.push(`${k}=${s[k]} want ${w}`);
      }
      if (want.frame_bump && Number(s.frame) <= before)
        bad.push(`frame stuck at ${s.frame}`);
    }
    if (bad.length) {
      console.log(`FAIL ${stepNo} "${step.name}": ${bad.join("; ")}` +
                  (s ? `\n      state: ${JSON.stringify(s)}` : ""));
      failed++;
    } else {
      console.log(`ok   ${stepNo} "${step.name}"` + (s ? ` ${JSON.stringify(s)}` : ""));
    }
  }

  dbg.close();
  const summary = `${flow.length - failed}/${flow.length} steps passed`;
  console.log(`\n${summary}`);
  cleanup();
  process.exit(failed ? 1 : 0);
}

main().catch(e => { process.stderr.write(`harness error: ${e.stack}\n`); process.exit(2); });
