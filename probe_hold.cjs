// #1820 probe: can a pad button be HELD host-side across separate
// input.buttons.send calls? input.buttons.press holds for a fixed number
// of emulated frames and cannot express "hold until frame N" — below the
// repeat threshold nothing fires, above it several repeats fire at once.
//
// If send() merges state and persists between calls, the harness can send
// {down:true}, sleep in wall-clock, then send {down:false}, and the game
// sees a real hold of exactly as many ticks as the sleep allowed.
//
// Boots its own emulator (the host idles the process out between calls,
// so a shared instance does not survive the run).
//
// Run: node probe_hold.cjs <eboot> <runtime-dir>
"use strict";

const { spawn, execFileSync } = require("node:child_process");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");

const EBOOT = process.argv[2];
const RUNTIME = process.argv[3];
const PPSSPP = process.env.PT_PPSSPP || "ppsspp";

const sleep = ms => new Promise(r => setTimeout(r, ms));

// Boot a hermetic PPSSPP, install the runtime into both memstick roots,
// and return { home, gameDir, port, emu } — or null if the game never
// started writing state.
function boot() {
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "hold-"));
  const iniDir = path.join(home, ".config/ppsspp/PSP/SYSTEM");
  fs.mkdirSync(iniDir, { recursive: true });
  const srcIni = path.join(os.homedir(), ".config/ppsspp/PSP/SYSTEM/ppsspp.ini");
  const ini = fs.existsSync(srcIni)
    ? fs.readFileSync(srcIni, "utf8")
    : "[Network]\nRemoteDebuggerLocal = True\n";
  fs.writeFileSync(path.join(iniDir, "ppsspp.ini"),
                   ini.replace(/RemoteISOPort = \d+/g, "RemoteISOPort = 51337"));
  const gameDir = path.join(home, ".config/ppsspp/PSP/GAME/PSPalatroBGTest");
  for (const root of [".config/ppsspp/PSP", ".config/ppsspp/PSP/PSP"]) {
    const dst = path.join(home, root, "GAME/PSPalatroBGTest");
    fs.mkdirSync(dst, { recursive: true });
    for (const e of fs.readdirSync(RUNTIME)) execFileSync("cp", ["-rf", path.join(RUNTIME, e), dst]);
    fs.copyFileSync(EBOOT, path.join(dst, "EBOOT.PBP"));
  }
  const logPath = path.join(home, "boot.log");
  const log = fs.createWriteStream(logPath);
  const emu = spawn(PPSSPP, ["--headless", "--graphics=software", path.join(gameDir, "EBOOT.PBP")],
                    { env: { ...process.env, HOME: home }, stdio: ["ignore", "pipe", "pipe"] });
  emu.stdout.pipe(log); emu.stderr.pipe(log);
  return { home, gameDir, logPath, emu };
}

class DBG {
  constructor(p) { this.port = p; this.ticket = 1; this.pending = new Map(); }
  connect() {
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(`ws://[::1]:${this.port}/debugger`, ["debugger.ppsspp.org"]);
      this.ws = ws;
      ws.onopen = () => resolve();
      ws.onerror = () => reject(new Error("connect refused"));
      setTimeout(() => { if (ws.readyState !== WebSocket.OPEN) reject(new Error("connect timeout")); }, 8000);
    });
  }
  call(event, params = {}) {
    return new Promise((resolve, reject) => {
      const t = `t${this.ticket++}`;
      const timer = setTimeout(() => { this.pending.delete(t); reject(new Error(`"${event}" timeout`)); }, 10000);
      this.pending.set(t, { res: v => { clearTimeout(timer); resolve(v); },
                            rej: e => { clearTimeout(timer); reject(e); } });
      this.ws.send(JSON.stringify({ event, ticket: t, ...params }));
    });
  }
  wire() {
    this.ws.onmessage = ev => {
      let m; try { m = JSON.parse(String(ev.data)); } catch { return; }
      if (!m.ticket || !this.pending.has(m.ticket)) return;
      const p = this.pending.get(m.ticket); this.pending.delete(m.ticket);
      if (m.event === "error") p.rej(new Error(m.message || "error")); else p.res(m);
    };
  }
  close() { try { this.ws.close(); } catch {} }
}

function readState(GAME) {
  // The game rewrites play_state.txt every frame with O_TRUNC, so a read
  // can land mid-rewrite and see an empty file. Retry a couple of times
  // before reporting "no state" — a transient null here means "caught the
  // truncate", not "the game stopped writing".
  for (let attempt = 0; attempt < 3; attempt++) {
    try {
      const raw = fs.readFileSync(path.join(GAME, "play_state.txt"), "utf8").trim();
      if (!raw) continue;
      const out = {};
      for (const tok of raw.split(/\s+/)) {
        const i = tok.indexOf("=");
        if (i > 0) out[tok.slice(0, i)] = tok.slice(i + 1);
      }
      if (Object.keys(out).length) return out;
    } catch {}
    // sync sleep: this path is sync, so spin briefly
    const until = Date.now() + 60;
    while (Date.now() < until) {}
  }
  return null;
}

async function main() {
  const { home, gameDir, logPath, emu } = boot();
  const cleanup = () => { try { emu.kill("SIGKILL"); } catch {} };

  // Wait for the state file: that means booted AND drawing a frame.
  let s = null;
  const tBoot = Date.now();
  while (Date.now() - tBoot < 120000) {
    s = readState(gameDir);
    if (s) break;
    await sleep(300);
  }
  if (!s) {
    console.log("FATAL: play_state.txt never appeared (log " + logPath + ")");
    cleanup(); process.exit(2);
  }
  // The debugger port is only in the boot log — the bind is IPv6-wildcard
  // and invisible to lsof/netstat.
  let port = null;
  try {
    const m = fs.readFileSync(logPath, "utf8").match(/on port (\d+): debugger-webserver/);
    if (m) port = m[1];
  } catch {}
  if (!port) { console.log("FATAL: no debugger port in boot log"); cleanup(); process.exit(2); }
  console.log(`booted: home=${home}\nport=${port}`);

  const d = new DBG(port);
  await d.connect();
  d.wire();

  const step = async (label) => {
    const s = readState(gameDir);
    console.log(`  ${label}: ${JSON.stringify(s)}`);
    return s;
  };

  console.log("initial:", JSON.stringify(readState(gameDir)));

  // The boot lands on the SPLASH, which runs ~210 ticks before it takes a
  // press — CROSS at frame 13 is ignored. Wait for the splash to hand over
  // to the menu (sub 13 → 0), THEN press CROSS to enter run setup. (An
  // earlier version pressed immediately and then waited for sub==2, which
  // never arrived: the game was still sitting on the splash.)
  console.log("initial:", JSON.stringify(readState(gameDir)));
  let onMenu = false;
  const tMenu = Date.now();
  while (Date.now() - tMenu < 180000) {
    const st = readState(gameDir);
    if (st && st.sub === "0") { onMenu = true; break; }
    if (st && st.sub === "2") { onMenu = true; break; } // already in setup
    await sleep(400);
  }
  console.log("menu reached:", onMenu, JSON.stringify(readState(gameDir)));
  if (readState(gameDir).sub === "0")
    await d.call("input.buttons.press", { button: "cross", duration: 8 });

  const t0 = Date.now();
  // Poll generously and read AFTER the wait, not a snapshot taken before
  // it: an earlier version passed the pre-wait state into step(), so a
  // transition that landed during the wait still printed null. The game was
  // in run setup the whole time (sub=2 on disk) — only the printed snapshot
  // was stale.
  let atSetup = null;
  while (Date.now() - t0 < 120000) {
    atSetup = readState(gameDir);
    if (atSetup && atSetup.sub === "2") break;
    await sleep(300);
  }
  atSetup = atSetup || readState(gameDir);
  console.log("  at run setup:", JSON.stringify(atSetup));
  if (!atSetup || atSetup.sub !== "2") {
    console.log("FAIL: never reached run setup");
    d.close(); cleanup(); process.exit(1);
  }

  // The probe: hold DOWN across a host-side sleep, then release. Two
  // sleeps to show the repeat count tracks the hold length — a short one
  // should stop after the edge, a long one should run on into the
  // repeats. `hl` is the only focus signal this build emits (the
  // per-node fnav/ford fields are #1818 instrumentation, not here).
  const before = readState(gameDir);
  console.log(`\nshort hold (300ms) from hl=${before.hl}:`);
  await d.call("input.buttons.send", { buttons: { down: true } });
  await sleep(300);
  await d.call("input.buttons.send", { buttons: { down: false } });
  await sleep(400);
  const afterShort = await step("after short hold", readState);

  console.log(`\nlong hold (1200ms) from hl=${afterShort.hl}:`);
  await d.call("input.buttons.send", { buttons: { down: true } });
  await sleep(1200);
  const duringLong = await step("mid long hold", readState);
  await d.call("input.buttons.send", { buttons: { down: false } });
  await sleep(400);
  const afterLong = await step("after long hold", readState);

  const dShort = Number(afterShort.hl) - Number(before.hl);
  const dLong = Number(afterLong.hl) - Number(afterShort.hl);
  console.log(`\nhl ${before.hl} -> ${afterShort.hl} (short +${dShort}) -> ${afterLong.hl} (long +${dLong})`);
  // Proportional means: the longer hold moved focus at least as far, and
  // only a long enough hold moves it at all. A short hold landing +0 is
  // CORRECT (REPEAT_DELAY is 24 ticks); an earlier version of this probe
  // asserted dShort > 0 and so reported "NOT PROPORTIONAL" against a
  // perfectly proportional result.
  const works = dLong > 0 && dLong >= dShort;
  console.log(works ? "HOLD WORKS AND SCALES WITH DURATION: sub-threshold hold is inert, longer hold advances focus"
                    : "HOLD DOES NOT SCALE — see numbers above");
  d.close();
  cleanup();
  process.exit(works ? 0 : 1);
}

main().catch(e => { console.error("probe error:", e.message); process.exit(2); });
