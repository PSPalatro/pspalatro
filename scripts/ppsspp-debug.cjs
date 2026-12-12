#!/usr/bin/env node
// ppsspp-debug.cjs — shell-side PPSSPP debugger client (no MCP client needed).
// Zero dependencies: uses Node 22+ global WebSocket to speak PPSSPP's
// debugger protocol directly (same wire format as mcp-ppsspp).
//
// Usage:
//   scripts/ppsspp-debug.cjs info                       # game + cpu state
//   scripts/ppsspp-debug.cjs regs                       # all MIPS registers (auto pause/resume)
//   scripts/ppsspp-debug.cjs read 0x08800000 [bytes]    # 1/2/4-byte typed read, or hex dump when bytes > 4
//   scripts/ppsspp-debug.cjs triage [0xADDR]            # crash triage: info+regs+256B dump around ADDR (or pc)
//   scripts/ppsspp-debug.cjs bp add|remove|list [0xADDR]
//   scripts/ppsspp-debug.cjs press "down,down,cross,wait:2000,cross"
//   scripts/ppsspp-debug.cjs pause|resume
//   scripts/ppsspp-debug.cjs batch "info | read 0x08800000 32 | bp add 0x08804000 | bp list"
//     Run several steps over ONE WebSocket connection (preferred on flaky
//     builds: connection setup/teardown churn crashes PPSSPP v1.20.4 SDL
//     macOS within seconds, while a single connection with many calls is
//     stable — verified 2026-09-05).
//
// Sequence tokens for press: <button>[:frames] | wait:<ms>. Buttons: cross
// circle triangle square up down left right start select ltrigger rtrigger home.
// Env: PPSSPP_PORT (else auto-resolved via scripts/ppsspp-port.sh — the port
// is dynamic per launch, never hardcode it), PPSSPP_HOST (default 127.0.0.1).
// Exit: 0 ok, 1 tool error, 2 connection/config error.
"use strict";

const { spawnSync } = require("node:child_process");
const path = require("node:path");

const TIMEOUT_MS = 10000;
const BUTTONS = new Set(["cross", "circle", "triangle", "square", "up", "down",
  "left", "right", "start", "select", "ltrigger", "rtrigger", "home"]);

function resolvePort() {
  if (process.env.PPSSPP_PORT) return process.env.PPSSPP_PORT;
  const r = spawnSync("bash",
    [path.join(__dirname, "ppsspp-port.sh")], { encoding: "utf8" });
  if (r.status !== 0) {
    process.stderr.write(r.stderr || "could not resolve PPSSPP port\n");
    process.exit(2);
  }
  return r.stdout.trim();
}

function parseAddr(s) {
  const v = Number(s);
  if (!Number.isInteger(v) || v < 0) throw new Error(`bad address: ${s}`);
  return v >>> 0;
}

const hex = (n, w = 8) => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(w, "0");

class PPSSPP {
  constructor(host, port) {
    this.url = `ws://${host}:${port}/debugger`;
    this.ticket = 1;
    this.pending = new Map();
  }
  connect() {
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(this.url, ["debugger.ppsspp.org"]);
      this.ws = ws;
      const fail = (msg) => reject(new Error(
        `PPSSPP not reachable at ${this.url}: ${msg}. Start PPSSPP with ` +
        `"Allow remote debugger" enabled (Settings > Tools > Developer Tools).`));
      ws.onopen = () => resolve();
      ws.onerror = () => fail("connection refused");
      ws.onclose = () => {
        for (const p of this.pending.values()) p.reject(new Error("socket closed mid-request"));
        this.pending.clear();
      };
      ws.onmessage = (ev) => {
        let msg;
        try { msg = JSON.parse(String(ev.data)); } catch { return; }
        if (!msg.ticket) return; // async broadcast — ignore
        const p = this.pending.get(msg.ticket);
        if (!p) return;
        this.pending.delete(msg.ticket);
        clearTimeout(p.timer);
        if (msg.event === "error") p.reject(new Error(`PPSSPP error: ${msg.message ?? "(no message)"}`));
        else p.resolve(msg);
      };
      setTimeout(() => { if (ws.readyState !== WebSocket.OPEN) { try { ws.close(); } catch {} fail("connect timeout"); } }, 5000);
    });
  }
  call(event, params = {}) {
    return new Promise((resolve, reject) => {
      const ticket = `t${this.ticket++}`;
      const timer = setTimeout(() => {
        this.pending.delete(ticket);
        reject(new Error(`PPSSPP call "${event}" timed out (${TIMEOUT_MS}ms)`));
      }, TIMEOUT_MS);
      this.pending.set(ticket, { resolve, reject, timer });
      this.ws.send(JSON.stringify({ event, ticket, ...params }));
    });
  }
  send(event, params = {}) {
    this.ws.send(JSON.stringify({ event, ...params })); // fire-and-forget (no ticketed reply)
  }
  async waitFor(pred, timeoutMs = 3000) {
    const deadline = Date.now() + timeoutMs;
    for (;;) {
      const s = await this.call("cpu.status");
      if (pred(s)) return s;
      if (Date.now() >= deadline) throw new Error("timed out waiting for CPU state change");
      await new Promise((r) => setTimeout(r, 50));
    }
  }
  async pause() {
    const s = await this.call("cpu.status");
    if (s.stepping) return false;
    this.send("cpu.stepping");
    await this.waitFor((x) => x.stepping === true);
    return true;
  }
  async resume() {
    this.send("cpu.resume");
    // B16: never claim success on timeout — callers (batch) must not proceed
    // believing the CPU runs while it is still stepped.
    try { await this.waitFor((x) => x.stepping === false, 2000); }
    catch {
      console.error("warning: CPU still stepping after resume");
      throw new Error("resume unconfirmed: CPU may still be stepping");
    }
  }
  close() { try { this.ws.close(); } catch {} }
}

function hexdump(bytes, base) {
  for (let off = 0; off < bytes.length; off += 16) {
    const row = bytes.slice(off, off + 16);
    const hx = [...row].map((b) => b.toString(16).padStart(2, "0")).join(" ");
    const asc = [...row].map((b) => (b >= 32 && b < 127) ? String.fromCharCode(b) : ".").join("");
    console.log(`  ${hex(base + off)}  ${hx.padEnd(48)}  ${asc}`);
  }
}

async function cmdInfo(pp) {
  const g = await pp.call("game.status");
  const c = await pp.call("cpu.status");
  console.log(`game: ${g.game ? `${g.game.title} [${g.game.id}]` : "(none loaded)"} paused=${!!g.paused}`);
  console.log(`cpu: stepping=${!!c.stepping} paused=${!!c.paused} pc=${hex(c.pc ?? 0)} ticks=${c.ticks ?? "?"}`);
}

async function cmdRegs(pp) {
  const resumed = await pp.pause();
  try {
    const r = await pp.call("cpu.getAllRegs");
    for (const cat of (r.categories || [])) {
      const names = cat.registerNames || [], vals = cat.uintValues || [];
      console.log(`[${cat.name}] (${names.length})`);
      names.forEach((n, i) => {
        const v = vals[i] || 0;
        console.log(`  ${n.padEnd(10)} ${hex(v)}  (${v >>> 0})`);
      });
    }
  } finally { if (resumed) { try { await pp.resume(); } catch {} } }
}

async function cmdRead(pp, addrS, bytesS) {
  const addr = parseAddr(addrS);
  const n = bytesS === undefined ? 4 : parseInt(bytesS, 10);
  if (![1, 2, 4].includes(n)) {
    const r = await pp.call("memory.read", { address: addr, size: n });
    if (!r.base64) throw new Error("no data returned");
    const bytes = Buffer.from(r.base64, "base64");
    console.log(`${hex(addr)} [${bytes.length} bytes]:`);
    hexdump(bytes, addr);
    return;
  }
  const ev = n === 1 ? "memory.read_u8" : n === 2 ? "memory.read_u16" : "memory.read_u32";
  const r = await pp.call(ev, { address: addr });
  // B14: undefined means the read failed — printing 0 would fake success
  // (e.g. `wait ADDR == 0` passing on a dead connection).
  if (r.value === undefined) throw new Error(`no value returned for ${hex(addr)}`);
  console.log(`${hex(addr)}: ${r.value >>> 0} (${hex(r.value >>> 0)})`);
}

async function cmdTriage(pp, addrS) {
  await cmdInfo(pp);
  const c = await pp.call("cpu.status");
  const focus = addrS !== undefined ? parseAddr(addrS) : ((c.pc || 0) >>> 0);
  console.log(`--- registers ---`);
  await cmdRegs(pp);
  console.log(`--- 256B around ${hex(focus)} ---`);
  const r = await pp.call("memory.read", { address: (focus - 128) >>> 0, size: 256 });
  if (r.base64) hexdump(Buffer.from(r.base64, "base64"), (focus - 128) >>> 0);
  console.log(`--- next: scripts/decode-crash.sh <log> <elf> maps fault PCs to src lines ---`);
}

async function cmdBp(pp, op, addrS) {
  if (op === "list") {
    const r = await pp.call("cpu.breakpoint.list");
    const bps = r.breakpoints || [];
    if (!bps.length) { console.log("(no breakpoints)"); return; }
    for (const b of bps) console.log(`  ${hex(b.address ?? 0)} enabled=${!!b.enabled} ${b.code || ""}`);
    return;
  }
  if (addrS === undefined) throw new Error(`bp ${op} needs an address`);
  const addr = parseAddr(addrS);
  const r = await pp.call(op === "add" ? "cpu.breakpoint.add" : "cpu.breakpoint.remove", { address: addr });
  console.log(op === "add" ? `breakpoint set at ${hex(addr)}` : `breakpoint removed at ${hex(addr)}`);
  void r;
}

async function cmdPress(pp, seq) {
  for (const tok of seq.split(",").map((t) => t.trim()).filter(Boolean)) {
    const w = /^wait:(\d+)$/.exec(tok);
    if (w) { await new Promise((r) => setTimeout(r, parseInt(w[1], 10))); continue; }
    const m = /^([a-z]+)(?::(\d+))?$/.exec(tok);
    if (!m || !BUTTONS.has(m[1])) throw new Error(`bad token: ${tok} (button[:frames] or wait:ms)`);
    await pp.call("input.buttons.press", { button: m[1], duration: parseInt(m[2] || "5", 10) });
    console.log(`pressed ${m[1]}`);
  }
}

async function runStep(pp, args) {
  const [cmd, ...rest] = args;
  switch (cmd) {
    case "info": await cmdInfo(pp); break;
    case "regs": await cmdRegs(pp); break;
    case "read": {
      if (!rest[0]) throw new Error("read needs an address");
      await cmdRead(pp, rest[0], rest[1]);
      break;
    }
    case "triage": await cmdTriage(pp, rest[0]); break;
    case "write": {
      // Usage: write 0xADDR U32VALUE — single little-endian u32 store.
      // Prefer batch + writerange for bulk forging (one round trip).
      if (rest.length < 2) throw new Error("usage: write 0xADDR U32VALUE");
      const addr = parseAddr(rest[0]), val = parseAddr(rest[1]);
      await pp.call("memory.write_u32", { address: addr, value: val });
      console.log(`${hex(addr)} <- ${hex(val)}`);
      break;
    }
    case "writerange": {
      // Usage: writerange 0xADDR HEXSTRING — bulk store (hex pairs, no spaces).
      // Forges whole structs in one call (e.g. 64 event slots = 6656 bytes).
      if (rest.length < 2) throw new Error("usage: writerange 0xADDR HEXSTRING");
      const addr = parseAddr(rest[0]);
      const hexs = rest[1].replace(/\s+/g, "");
      if (!/^[0-9a-fA-F]*$/.test(hexs) || hexs.length % 2 !== 0) throw new Error("bad hex string");
      const buf = Buffer.from(hexs, "hex");
      await pp.call("memory.write", { address: addr, size: buf.length, base64: buf.toString("base64") });
      console.log(`${hex(addr)} <- ${buf.length} bytes`);
      break;
    }
    case "bp": {
      if (!rest[0] || !["add", "remove", "list"].includes(rest[0])) throw new Error("bp add|remove|list [addr]");
      await cmdBp(pp, rest[0], rest[1]);
      break;
    }
    case "press": {
      if (!rest[0]) throw new Error("press needs a sequence");
      await cmdPress(pp, rest.join(" "));
      break;
    }
    case "pause": await pp.pause(); console.log("paused"); break;
    case "resume": await pp.resume(); console.log("resumed"); break;
    case "hold": {
      // Persistent hold via input.buttons.send (merge semantics per button).
      // Usage: hold ltrigger+rtrigger  (undo with: release)
      const btns = {};
      for (const b of (rest.join(" ").split(/[,+]/).map((t) => t.trim()).filter(Boolean))) {
        if (!BUTTONS.has(b)) throw new Error(`bad button: ${b}`);
        btns[b] = true;
      }
      await pp.call("input.buttons.send", { buttons: btns });
      console.log(`holding: ${Object.keys(btns).join("+") || "(none)"}`);
      break;
    }
    case "release": {
      // Usage: release [a+b] — no args releases all 13 explicitly.
      const names = rest.length
        ? rest.join(" ").split(/[,+]/).map((t) => t.trim()).filter(Boolean)
        : [...BUTTONS];
      const btns = {};
      for (const b of names) {
        if (!BUTTONS.has(b)) throw new Error(`bad button: ${b}`);
        btns[b] = false;
      }
      await pp.call("input.buttons.send", { buttons: btns });
      console.log(`released: ${Object.keys(btns).join("+")}`);
      break;
    }
    case "sleep": {
      const ms = parseInt(rest[0] || "1000", 10);
      await new Promise((r) => setTimeout(r, ms));
      console.log(`slept ${ms}ms`);
      break;
    }
    case "wait": {
      // Poll a u32 until it compares true: wait 0xADDR ==|!= VALUE [MASK] [TIMEOUT_MS]
      // The assert primitive: press cross | wait <stage-addr> == 2
      if (rest.length < 3) throw new Error("usage: wait 0xADDR ==|!= VALUE [MASK] [TIMEOUT_MS]");
      const addr = parseAddr(rest[0]), op = rest[1], want = parseAddr(rest[2]);
      const mask = rest[3] !== undefined ? parseAddr(rest[3]) : 0xFFFFFFFF;
      const timeout = rest[4] !== undefined ? parseInt(rest[4], 10) : 120000;
      const t0 = Date.now();
      for (;;) {
        const r = await pp.call("memory.read_u32", { address: addr });
        if (r.value === undefined) throw new Error(`no value returned for ${hex(addr)} (debugger may be unreachable)`);
        const v = (r.value >>> 0) & (mask >>> 0);
        const ok = op === "!=" ? v !== (want >>> 0) : v === (want >>> 0);
        if (ok) { console.log(`${hex(addr)} = ${hex(r.value >>> 0)} after ${Date.now() - t0}ms`); break; }
        if (Date.now() - t0 > timeout) throw new Error(`${hex(addr)} never became ${op} ${hex(want)} (last ${hex(r.value >>> 0)})`);
        await new Promise((r2) => setTimeout(r2, 500));
      }
      break;
    }
    default: throw new Error(`unknown command: ${cmd}`);
  }
}

async function main() {
  const argv = process.argv.slice(2);
  const [cmd, ...rest] = argv;
  if (!cmd || cmd === "-h" || cmd === "--help") {
    console.log("usage: ppsspp-debug.cjs info|regs|read|triage|bp|press|pause|resume|batch [...]");
    console.log("  read 0x08800000 [bytes] | triage [0xADDR] | bp add|remove|list [0xADDR]");
    console.log("  write 0xADDR U32VALUE | writerange 0xADDR HEXSTRING");
    console.log('  press "down,down,cross:10,wait:2000,start"');
    console.log('  batch "info | read 0x08800000 32 | bp list"  (one connection, many steps)');
    process.exit(cmd ? 0 : 2);
  }
  const host = process.env.PPSSPP_HOST || "127.0.0.1";
  const port = resolvePort();
  const pp = new PPSSPP(host, port);
  try { await pp.connect(); }
  catch (e) { console.error(e.message); process.exit(2); }
  try {
    if (cmd === "batch") {
      const steps = (rest.join(" ")).split("|").map((s) => s.trim()).filter(Boolean);
      if (!steps.length) throw new Error("batch needs at least one step");
      // B12: isolate steps — one failure records and continues; the batch
      // exits non-zero iff any step failed. Only main() exits, so the
      // finally below always closes the socket (B13).
      let failed = 0;
      for (const step of steps) {
        console.log(`--- $ ${step}`);
        try { await runStep(pp, step.split(/\s+/)); }
        catch (e) { failed++; console.error(`--- FAILED: ${step}: ${e.message}`); }
      }
      if (failed) throw new Error(`${failed} batch step(s) failed`);
    } else {
      await runStep(pp, argv);
    }
  } catch (e) { console.error(e.message); process.exit(1); }
  finally { pp.close(); }
}

main();
