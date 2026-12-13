#!/usr/bin/env python3
"""Read a real-hardware bench run's debug.log and report the R1-R7 evidence (#1063).

The port was instrumented for this bench before the bench was run: the callback
length (#1074), the silicon clock readback (#1076), every power-callback fire with
its raw bits (#1077) and the raw pad readout (#1078) are all in the tree. What did
not exist was a way to read them back — this is that.

Usage:
    scripts/bench-log-report.py <debug.log> [--qa-markers <qa_markers.log>]
                                [--expect-clock 222|333]

Two facts about the log format this script exists to absorb:

  * `debug_log_event(..., "cpu_mhz_i", value, ...)` logs the key **stripped of its
    type suffix** — the line carries `"cpu_mhz":222`, not `"cpu_mhz_i"`. Every
    field here is read through a suffix-tolerant lookup for that reason.
  * levels are DEBUG=0 INFO=1 WARN=2 ERROR=3 EVENT=4, so "the WARN lines" is `l:2`.

Prints one section per bench row with the evidence found and what the row still
needs from an operator. Every line it could not find is reported as NOT OBSERVED,
never as a pass: absence is evidence about the run, not about the silicon.

Exit: 0 report produced, 2 the log could not be read.
"""

import argparse
import collections
import json
import sys

# PSP power-callback bits (psppower.h). The logged power_info is a raw int, and a
# human cannot tell 0x80010000 from a typo; name the bits.
POWER_BITS = [
    (0x80000000, "POWER_SWITCH"),
    (0x40000000, "HOLD_SWITCH"),
    (0x00080000, "STANDBY"),
    (0x00040000, "RESUME_COMPLETE"),
    (0x00020000, "RESUMING"),
    (0x00010000, "SUSPENDING"),
    (0x00001000, "AC_POWER"),
    (0x00000100, "BATTERY_LOW"),
    (0x00000080, "BATTERY_EXIST"),
]

SAVE_FAULT_EVENTS = {"cksum_fail", "save_blob", "save_settings"}
AUDIO_EXPECTED_LEN = 4096  # src/audio.c's AUDIO_BUFFER_SIZE
LVL_WARN, LVL_ERROR = 2, 3


def load(path):
    rows = []
    with open(path, "r", errors="replace") as fh:
        for line in fh:
            line = line.strip()
            if not line.startswith("{"):
                continue
            try:
                rows.append(json.loads(line))
            except ValueError:
                continue
    return rows


def field(row, name):
    """Read a logged key, tolerating the type suffix the logger strips.

    The writer is handed "cpu_mhz_i" and emits "cpu_mhz"; both spellings are
    accepted so a log from either side of that behaviour reads the same.
    """
    for candidate in (name, name + "_i", name + "_u", name + "_s", name + "_bool"):
        if candidate in row:
            return row[candidate]
    return None


def decode_bits(value):
    names = [name for bit, name in POWER_BITS if value & bit]
    return "+".join(names) if names else "none of the named bits"


def section(title):
    print("\n" + title)
    print("-" * len(title))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("logfile")
    ap.add_argument("--qa-markers", default=None)
    ap.add_argument("--expect-clock", type=int, default=222,
                    help="CPU MHz the run should report (222 default, 333 with overclock on)")
    args = ap.parse_args()

    try:
        rows = load(args.logfile)
    except OSError as exc:
        print("cannot read %s: %s" % (args.logfile, exc), file=sys.stderr)
        return 2
    if not rows:
        print("no JSON lines in %s — wrong file, or the log never flushed" % args.logfile,
              file=sys.stderr)
        return 2

    by_event = collections.defaultdict(list)
    for r in rows:
        by_event[r.get("e")].append(r)

    frames = len(by_event["frame_end"])
    print("bench log: %s" % args.logfile)
    print("parsed %d events; %d frames logged (~%.0f s of run at 60/s)"
          % (len(rows), frames, frames / 60.0))

    # R6 — CPU frequency (#1076): what the silicon reports, logged unconditionally.
    section("R6 CPU frequency (clock_readback)")
    clocks = by_event["clock_readback"]
    if not clocks:
        print("  NOT OBSERVED — no clock_readback line (build older than #1076?)")
    for c in clocks[-3:]:
        cpu = field(c, "cpu_mhz")
        verdict = "as expected" if cpu == args.expect_clock else "UNEXPECTED"
        print("  cpu %s MHz / bus %s / mem %s  -> %s (expected cpu %d)"
              % (cpu, field(c, "bus_mhz"), field(c, "mem_mhz"), verdict, args.expect_clock))

    # R1 — audio callback length (#1074, t_ce29982b). The audiolib's second
    # argument is a FRAME count (pspaudiolib.h: PSP_NUM_AUDIO_SAMPLES = 1024,
    # confirmed in libpspaudiolib.a's AudioChannelThread), so the build logs it
    # against the frame count one ring chunk holds — 4096 B / 4 B per frame =
    # 1024 frames of 16-bit stereo. A match means the callback filled exactly
    # one audiolib buffer. Since t_ce29982b the callback logs once per *distinct*
    # length rather than once per callback, so the count below is lines, not
    # callbacks (a run of any length should print one line).
    section("R1 audio callback length (audio_callback_len)")
    lens = by_event["audio_callback_len"]
    if not lens:
        print("  NOT OBSERVED — no audio_callback_len line. With audio off in settings that is")
        print("  expected; otherwise the audio path never ran a callback.")
    else:
        seen = collections.Counter((field(c, "length"), field(c, "expected")) for c in lens)
        for (length, expected), n in seen.most_common():
            tag = "as expected" if length == expected else "MISMATCH"
            print("  length %s frames vs expected %s frames (%s), %d line(s)"
                  % (length, expected, tag, n))
        for (length, expected) in seen:
            if length != expected:
                print("  -> the audiolib hands the callback %s frames where one ring chunk holds"
                      % length)
                print("     %s. The callback fills min(%s frames * 4 B, chunk) bytes, so this"
                      % (expected, length))
                print("     never overruns — but a real mismatch means the chunk and the")
                print("     audiolib's period disagree, which is audible (gaps/repeats) and")
                print("     needs the device to settle.")

    # R2 — power/suspend (#1077, #1066, #855).
    section("R2 power / suspend (suspend_cb)")
    cbs = by_event["suspend_cb"]
    if not cbs:
        print("  NOT OBSERVED — no suspend_cb fire. This row needs a real power switch:")
        print("  press POWER once (suspend) and again (resume) while the game runs.")
    for c in cbs:
        bits = field(c, "power_info") or 0
        print("  power_info 0x%08X -> %s" % (bits, decode_bits(bits)))
    print("  suspend_deferred warnings: %d%s"
          % (len(by_event["suspend_deferred"]),
             " (a save was mid-flight; #855 deferred the power-off)" if by_event["suspend_deferred"] else ""))

    # R3/R4 — save integrity. Absence of faults is the signal; the files still
    # have to be inspected by hand after a power cut.
    section("R3/R4 save integrity (faults logged)")
    faults = [(e, r) for e in SAVE_FAULT_EVENTS for r in by_event[e]]
    if faults:
        for e, r in faults[:10]:
            print("  FAULT %s: %s" % (e, {k: v for k, v in r.items() if k not in ("t", "f", "l", "e")}))
    else:
        print("  no save faults logged (cksum_fail / save_blob / save_settings all absent)")
        print("  still inspect by hand after a power cut: save.dat present and loadable, and")
        print("  whether save.dat.bak was used for recovery (save.c commit dance)")
    warns = [r for r in rows if r.get("l") == LVL_WARN]
    errs = [r for r in rows if r.get("l") == LVL_ERROR]
    print("  WARN lines: %d, ERROR lines: %d (a failed init step logs at ERROR)" % (len(warns), len(errs)))

    # Boot health — a failed init step invalidates every other row.
    section("Boot (init steps)")
    steps = by_event["init"]
    bad = [s for s in steps if not field(s, "ok")]
    print("  init steps logged: %d, failures: %d" % (len(steps), len(bad)))
    for s in bad:
        print("  FAILED STEP: %s" % field(s, "step"))

    # R5/R7 — the two rows no log can answer.
    section("R5 VRAM + R7 input (not in this log)")
    print("  R5: dump a frame on the device and compare it on the host —")
    print("      make DEBUG=1 FRAMEBUFFER_DUMP=1 ... then scripts/golden-frame-diff.py")
    print("  R7: the raw pad readout is an on-screen overlay (#1078, DEBUG build only) —")
    print("      record PAD Lx/Ly/BTN at rest from the screen, not from this log.")

    section("Rows needing a human")
    print("  R2 (power switch), R3 (battery pull), R4 (second stick), R5 (frame + compare),")
    print("  R7 (overlay) — everything else above is from the run's own log.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
