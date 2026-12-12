#!/usr/bin/env python3
"""JEV parity check: does this C function implement the same OBSERVABLE
behaviour as its Lua reference counterpart?

Prototype scope: one function pair at a time. JEV is a classifier, not a
differ — it flags WHERE to look (pass / review / flag), it cannot tell you
WHAT is wrong. Flagged pairs go to LLM/human review.

Usage:
    python3 scripts/jev-parity-check.py --pair juice [--json] [--dry-run]
    python3 scripts/jev-parity-check.py \\
        --lua "Balatro V0.11/game_unpacked/engine/moveable.lua:250-276" \\
        --c "src/entity_event.c:955-996"
    python3 scripts/jev-parity-check.py --all [--pairs pairs.json]
        [--out reports/jev-parity] [--file-issues] [--delay 1.0]

Sweep mode (--all) runs every registered pair unattended and writes a
severity-ordered triage report. One pair's API failure never kills the sweep.
--file-issues files GitHub issues for FLAG gates (dupe-checked); default off
because unreviewed machine verdicts are noisy — review the report first.

Rules (see docs/jev-integration.md §5):
  - Ask about OBSERVABLE BEHAVIOUR, never textual similarity. The port
    rewrites hot paths structurally; `structural-rewrite` is expected.
  - Keep chunks small (one function). JEV accuracy rots with context size;
    inputs over ~150 lines total are truncated with a warning.
  - Skip Lua-runtime-hosted code (coroutines, metatables, loadstring) —
    hosted, not ported, comparison is vacuous.
"""
import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

try:
    import requests
except ImportError:
    print("Error: requests not installed. Run: pip install requests")
    sys.exit(1)

MAX_LINES = 150

# Pilot pairs: name -> (lua ref, c ref, notes for the classifier)
PAIRS = {
    "juice": (
        "Balatro V0.11/game_unpacked/engine/moveable.lua:250-276",
        "src/entity_event.c:955-996",
        "Lua Moveable:juice_up + move_juice vs C event_add_juice + "
        "event_init_juice + event_func_juice. 0.4s damped-sine wobble. "
        "Note: C defaults follow the Card:juice_up wrapper (x0.4), not base Moveable.",
    ),
    "juice-math": (
        "Balatro V0.11/game_unpacked/engine/moveable.lua:267-276",
        "src/juice_math.c:1-34",
        "Pure formula pair: Lua move_juice per-frame math vs C juice_scale_mod / "
        "juice_rot_mod / juice_pre_dip. Expected near-identical. Calibration anchor for PASS.",
    ),
    "rental": (
        "Balatro V0.11/game_unpacked/card.lua:2273-2278",
        "src/game_items.c:374-391",
        "Card:calculate_rental vs game_charge_rental_fees. Small numeric logic; "
        "reference ease_dollars does NOT floor at 0 (common_events.lua:68-98). "
        "Calibration anchor for PASS.",
    ),
    "dissolve-kick": (
        "Balatro V0.11/game_unpacked/card.lua:2132-2160",
        "src/entity_event.c:1037-1117",
        "Card:start_dissolve setup vs C event_add_dissolve + init. Known deliberate "
        "approximation: PSP has no shader mask (scale/alpha burn instead of particle "
        "burn). Per-frame func (1118-1157) excluded. Calibration anchor for REVIEW.",
    ),
    "shake": (
        "Balatro V0.11/game_unpacked/functions/common_events.lua:1127-1154",
        "src/shake_math.c:1-52",
        "update_canvas_juice math vs shake_math.c pure functions (offsets, jiggle "
        "decay, vibration). Stateful accumulators live in draw_core.c — math only.",
    ),
    "stay-flipped": (
        "Balatro V0.11/game_unpacked/blind.lua:605-622",
        "src/util_boss.c:494-535",
        "Blind:stay_flipped predicate vs game_util_stay_flipped. Four boss rules "
        "(Wheel/House/Mark/Fish) asked per card at draw time.",
    ),
    "undiscovered-wobble": (
        "Balatro V0.11/game_unpacked/card.lua:4432-4439",
        "src/undiscovered.c:20-28",
        "Undiscovered-card idle wobble: sine scale/rotation. Constants inline "
        "on both sides. Expected closest match in the queue.",
    ),
    "flip-kick": (
        "Balatro V0.11/game_unpacked/card.lua:4115-4144",
        "src/entity_event.c:332-360",
        "Card:flip state machine vs event_add_flip_card kick. Kick-only scope: "
        "per-frame pinch lives in move_wh / flip func elsewhere on both sides.",
    ),
    "flip-func": (
        "Balatro V0.11/game_unpacked/card.lua:4129-4144",
        "src/entity_event.c:906-936",
        "Card:update flip phase (face swap at pinch minimum) vs "
        "event_init/func_flip_card. Continues flip-kick: kick + per-frame.",
    ),
    "dissolve-func": (
        "Balatro V0.11/game_unpacked/card.lua:2160-2215",
        "src/entity_event.c:1118-1157",
        "Dissolve ease-out/removal vs event_func_dissolve. Continues "
        "dissolve-kick: setup + per-frame. Known shader-mask approximation.",
    ),
    "shatter-kick": (
        "Balatro V0.11/game_unpacked/card.lua:2081-2130",
        "src/entity_event.c:1256-1300",
        "Card:shatter setup vs event_add_shatter + init. 42 frames (0.7s), "
        "shard burst, caller removes at ~0.55x. Kick-only scope.",
    ),
    "explode-rot": (
        "Balatro V0.11/game_unpacked/card.lua:2006-2014",
        "src/juice_math.c:36-48",
        "Explode per-frame juice vs explode_rot_mod/scale_mod. Incoherent "
        "frequencies; Lua runs on G.TIMERS.TOTAL, C on passed t_sec — "
        "time-base parity is the question."
    ),
    "rng-streams": (
        "Balatro V0.11/game_unpacked/functions/misc_functions.lua:323-346",
        "src/util_deck.c:30-42",
        "Lua per-key hashed streams (pseudoseed/pseudorandom) vs C two-stream "
        "split (gameplay g_game_rng + cosmetic g_cosmetic_rng, #853). Directly "
        "adjudicates open #1786 (Wheel stream parity).",
    ),
    "joker-usage": (
        "Balatro V0.11/game_unpacked/functions/misc_functions.lua:1037-1049",
        "src/save_profile.c:255-272",
        "set_joker_usage vs stats_record_joker_usage. Keying (center_key "
        "string vs type enum), stored fields (order/wins/losses vs count), "
        "save timing (immediate vs deferred), challenge gating.",
    ),
    "explode-setup": (
        "Balatro V0.11/game_unpacked/card.lua:1976-2006",
        "src/entity_event.c:1159-1225",
        "Card:explode setup vs event_add_explode + init. Watch: Lua scales "
        "explode_time by sqrt(GAMESPEED); C comment says fixed 1.3s. Also "
        "particle colours and buildup SFX placement.",
    ),
}


def read_spec(spec: str) -> str:
    """FILE[:START-END] -> source text."""
    if ":" in spec and "[" not in spec:
        path, _, rng = spec.rpartition(":")
        start, _, end = rng.partition("-")
        lines = Path(path).read_text().splitlines()
        return "\n".join(lines[int(start) - 1 : int(end)])
    return Path(spec).read_text()


def call_jev(state: dict, questions: dict) -> dict:
    api_key = os.environ.get("TYPESAFE_API_KEY")
    if not api_key:
        print("Error: TYPESAFE_API_KEY not set")
        sys.exit(1)
    response = requests.post(
        "https://api.typesafe.ai/v1/systemone",
        headers={"Authorization": f"Bearer {api_key}", "Content-Type": "application/json"},
        json={"state": state, "model": "jev-latest", "questions": questions},
        timeout=30,
    )
    response.raise_for_status()
    return response.json()["answers"]


def check(lua_src: str, c_src: str, notes: str = "", dry_run: bool = False) -> dict:
    lua_lines, c_lines = lua_src.count("\n") + 1, c_src.count("\n") + 1
    truncated = False
    if lua_lines + c_lines > MAX_LINES:
        # Trim proportionally; behaviour questions need whole functions,
        # so warn loudly instead of silently degrading.
        budget = MAX_LINES // 2
        lua_src = "\n".join(lua_src.splitlines()[:budget])
        c_src = "\n".join(c_src.splitlines()[:budget])
        truncated = True

    state = {
        "lua_reference": lua_src,
        "c_port": c_src,
        "context": "Balatro PSP port. Lua is the reference implementation; "
        "C is a structural rewrite for PSP hardware. " + notes,
    }
    questions = {
        "behaviour_match": {
            "type": "noul",
            "instructions": "The C port produces the same observable behaviour "
            "(same outputs, timing, and side effects for the same inputs) "
            "as the Lua reference",
        },
        "divergence": {
            "type": "choice",
            "instructions": "What kind of difference exists between the two",
            "criteria": {
                "match": "Same behaviour, only structural/syntactic differences",
                "structural_rewrite": "Deliberately restructured for the port, behaviour preserved",
                "wrong_constant": "A numeric constant, duration, or amplitude differs",
                "wrong_order": "Operations happen in a different order",
                "missing_feature": "Behaviour present in Lua is absent in C",
                "extra_behaviour": "C does something Lua does not",
            },
        },
        "severity": {
            "type": "score",
            "instructions": "How severe is any behavioural difference for gameplay parity",
            "criteria": ["identical", "cosmetic", "noticeable", "gameplay_affecting", "breaking"],
        },
    }

    if dry_run:
        return {"dry_run": True, "lua_lines": lua_lines, "c_lines": c_lines,
                "truncated": truncated, "questions": list(questions)}
    answers = call_jev(state, questions)

    match = answers["behaviour_match"]["noul"]
    sev = answers["severity"]["score"]
    div = answers["divergence"]["choice"]
    # CALIBRATION (4 pairs, 2026-09-21): cross-language match-Noul saturates
    # low for every pair (0.05-0.23, even formula-identical ones), so it
    # carries no PASS signal. Divergence category + severity do the routing:
    # divergence was the right category 4/4; severity ordered the known
    # approximation (dissolve, 1.9) above the clean pairs. JEV therefore
    # routes (which pairs deserve review, in what order) — it never clears.
    if div in ("missing_feature", "wrong_order", "wrong_constant") or sev >= 3.0:
        gate = "FLAG"
    elif div == "match" and sev < 1.0:
        gate = "PASS"
    else:
        gate = "REVIEW"
    return {"answers": answers, "gate": gate, "divergence": div,
            "truncated": truncated}


def main():
    ap = argparse.ArgumentParser(description="JEV parity check: Lua ref vs C port")
    ap.add_argument("--pair", choices=list(PAIRS), help="Named pair")
    ap.add_argument("--lua", help="Lua ref as FILE[:START-END]")
    ap.add_argument("--c", help="C port as FILE[:START-END]")
    ap.add_argument("--notes", default="", help="Extra context for the classifier")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--dry-run", action="store_true", help="Build the query without calling JEV")
    ap.add_argument("--all", action="store_true", help="Run every registered pair, write triage report")
    ap.add_argument("--pairs", help="JSON file of extra pairs {name: [lua, c, notes]}, merged over builtins")
    ap.add_argument("--out", default="reports/jev-parity", help="Report output dir for --all")
    ap.add_argument("--file-issues", action="store_true", help="File GitHub issues for FLAG gates (dupe-checked)")
    ap.add_argument("--delay", type=float, default=1.0, help="Seconds between JEV calls in a sweep")
    args = ap.parse_args()

    if args.all:
        run_sweep(args)
        return

    if args.pair:
        lua_spec, c_spec, notes = PAIRS[args.pair]
        notes = args.notes or notes
    elif args.lua and args.c:
        lua_spec, c_spec, notes = args.lua, args.c, args.notes
    else:
        ap.error("need --pair, both --lua and --c, or --all")

    result = check(read_spec(lua_spec), read_spec(c_spec), notes, args.dry_run)
    result["pair"] = args.pair or f"{lua_spec} vs {c_spec}"

    if args.json:
        print(json.dumps(result, indent=2))
        return
    if args.dry_run:
        print(f"pair: {result['pair']}")
        print(f"lua lines: {result['lua_lines']}, c lines: {result['c_lines']}, "
              f"truncated: {result['truncated']}")
        print(f"questions: {', '.join(result['questions'])}")
        return
    a = result["answers"]
    print(f"\n=== JEV parity: {result['pair']} ===\n")
    print(f"behaviour_match: {a['behaviour_match']['noul']:.2f}")
    print(f"divergence: {result['divergence']} "
          f"(confidence: {a['divergence']['confidence']:.0%})")
    print(f"severity: {a['severity']['score']:.1f}")
    print(f"\nGATE: {result['gate']}")
    if result["truncated"]:
        print("(warning: inputs truncated, re-run on smaller chunks)")


def load_registry(extra_path):
    """Builtin PAIRS merged with an optional JSON registry file."""
    pairs = dict(PAIRS)
    if extra_path:
        extra = json.loads(Path(extra_path).read_text())
        for name, spec in extra.items():
            pairs[name] = tuple(spec)
    return pairs


def severity_of(result):
    try:
        return float(result["answers"]["severity"]["score"])
    except (KeyError, TypeError):
        return -1.0


def run_sweep(args):
    pairs = load_registry(args.pairs)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    results = {}
    for i, (name, (lua_spec, c_spec, notes)) in enumerate(pairs.items()):
        if i:
            time.sleep(args.delay)
        try:
            lua_src = read_spec(lua_spec)
            c_src = read_spec(c_spec)
        except (OSError, ValueError) as e:
            results[name] = {"pair": name, "error": f"bad spec: {e}", "gate": "ERROR"}
            print(f"[{i + 1}/{len(pairs)}] {name}: ERROR ({e})")
            continue
        try:
            r = check(lua_src, c_src, notes, args.dry_run)
        except Exception as e:  # one pair never kills the sweep
            results[name] = {"pair": name, "error": str(e), "gate": "ERROR"}
            print(f"[{i + 1}/{len(pairs)}] {name}: ERROR ({e})")
            continue
        r["pair"] = name
        r["specs"] = {"lua": lua_spec, "c": c_spec}
        results[name] = r
        if args.dry_run:
            print(f"[{i + 1}/{len(pairs)}] {name}: dry-run ok "
                  f"(lua={r['lua_lines']} lines, c={r['c_lines']} lines, "
                  f"truncated={r['truncated']})")
            continue
        sev = severity_of(r)
        print(f"[{i + 1}/{len(pairs)}] {name}: {r['gate']} "
              f"(div={r.get('divergence', '?')}, sev={sev:.1f})")

    (out / "report.json").write_text(json.dumps(results, indent=2))
    if args.dry_run:
        lines = ["# JEV parity sweep (dry run)", "",
                 "| Pair | Lua lines | C lines | Truncated |",
                 "|---|---|---|---|"]
        for r in results.values():
            lines.append(f"| `{r['pair']}` | {r['lua_lines']} | {r['c_lines']} | {r['truncated']} |")
        (out / "parity-report.md").write_text("\n".join(lines) + "\n")
        print(f"\nWrote {out / 'report.json'} and {out / 'parity-report.md'}")
        return
    ordered = sorted(results.values(),
                     key=lambda r: (r["gate"] != "FLAG", -severity_of(r)))
    lines = ["# JEV parity sweep", "",
             "| Pair | Gate | Divergence | Severity |",
             "|---|---|---|---|"]
    for r in ordered:
        div = r.get("divergence", r.get("error", "?"))
        lines.append(f"| `{r['pair']}` | {r['gate']} | {div} | {severity_of(r):.1f} |")
    (out / "parity-report.md").write_text("\n".join(lines) + "\n")
    print(f"\nWrote {out / 'report.json'} and {out / 'parity-report.md'}")

    if args.file_issues and not args.dry_run:
        file_flag_issues(ordered)


def issue_exists_for_pair(name):
    """True if any open or closed issue already references this pair name."""
    for query in (name, name.replace("-", " ")):
        cp = subprocess.run(
            ["gh", "issue", "list", "--search", query, "--state", "all",
             "--json", "number,title", "--jq", "length"],
            capture_output=True, text=True)
        if cp.stdout.strip() not in ("", "0"):
            return True
    return False


def file_flag_issues(ordered):
    """Create one GitHub issue per FLAG gate, skipping existing ones."""
    for r in ordered:
        if r["gate"] != "FLAG":
            continue
        name = r["pair"]
        if issue_exists_for_pair(name):
            print(f"  {name}: issue exists, skipping")
            continue
        specs = r.get("specs", {})
        title = (f"[jev] Parity FLAG: {name} ({r.get('divergence', '?')}, "
                 f"severity {severity_of(r):.1f})")
        body = (
            f"Raised by `scripts/jev-parity-check.py --all` (unreviewed machine verdict — verify before acting).\n\n"
            f"Pair: `{name}`\n"
            f"- Lua: `{specs.get('lua', '?')}`\n- C: `{specs.get('c', '?')}`\n"
            f"- Divergence: {r.get('divergence', '?')}, severity {severity_of(r):.1f}\n\n"
            f"Full machine output in `reports/jev-parity/report.json` under key `{name}`.")
        cp = subprocess.run(
            ["gh", "issue", "create", "--title", title, "--label", "task",
             "--body", body], capture_output=True, text=True)
        print(f"  {name}: {cp.stdout.strip() or cp.stderr.strip()}")


if __name__ == "__main__":
    main()
