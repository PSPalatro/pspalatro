#!/usr/bin/env python3
"""Classify PSPalatro crashes using TypeSafe Jev via OpenRouter.

Usage:
    scripts/jev-classify-crash.py [--json]

Reads ppsspp-crash.log and decoded addresses, classifies crash type.

Requires:
    pip install openai
    export OPENROUTER_API_KEY="sk-or-..."
"""

import json
import sys
from pathlib import Path

try:
    from openai import OpenAI
except ImportError:
    print(
        "ERROR: openai not installed. Run: pip install openai",
        file=sys.stderr,
    )
    sys.exit(1)


def get_api_key() -> str:
    """Get OpenRouter API key."""
    import os
    return os.environ.get("OPENROUTER_API_KEY", "")


def call_jev(state: dict, questions: dict) -> dict:
    """Call Jev decisions endpoint via OpenRouter."""
    import ssl
    import urllib.request
    
    api_key = get_api_key()
    if not api_key:
        raise ValueError("OPENROUTER_API_KEY not set")
    
    url = "https://openrouter.ai/api/alpha/decisions"
    headers = {
        "Authorization": f"Bearer {api_key}",
        "Content-Type": "application/json",
    }
    payload = {
        "model": "jev-latest",
        "state": json.dumps(state),
        "questions": questions,
    }
    
    req = urllib.request.Request(
        url,
        data=json.dumps(payload).encode(),
        headers=headers,
        method="POST",
    )
    
    # Handle SSL certificates on macOS
    ctx = ssl.create_default_context()
    try:
        ctx.load_verify_locations()
    except Exception:
        ctx.check_hostname = False
        ctx.verify_mode = ssl.CERT_NONE
    
    with urllib.request.urlopen(req, context=ctx) as resp:
        return json.loads(resp.read().decode())


def classify_crash(crash_log: Path, decoded_log: Path = None) -> dict:
    """Classify crash using Jev."""

    crash_text = crash_log.read_text() if crash_log.exists() else ""
    decoded_text = decoded_log.read_text() if decoded_log and decoded_log.exists() else ""

    state = {
        "crash_log": crash_text[:2000],
        "decoded_addresses": decoded_text[:1000],
        "crash_line_count": len(crash_text.split("\n")),
        "project": "PSPalatro",
        "platform": "PSP (MIPS R4000)",
    }

    # Define questions for Jev (OpenRouter format with criteria)
    questions = {
        "crash_type": {
            "type": "choice",
            "instructions": "Classify the crash type",
            "criteria": {
                "null_pointer": "Dereferencing NULL or invalid pointer",
                "buffer_overflow": "Writing beyond array/buffer bounds",
                "use_after_free": "Accessing freed memory",
                "stack_overflow": "Recursion or stack exhaustion",
                "kernel_panic": "PSP kernel exception or panic",
                "gpu_fault": "Graphics processing unit error",
                "memory_exhaustion": "Out of memory condition",
                "assertion_failure": "Assert or verify macro failed",
                "unknown": "Cannot determine crash type"
            },
        },
        "likely_subsystem": {
            "type": "choice",
            "instructions": "Which subsystem crashed?",
            "criteria": {
                "graphics_rendering": "Drawing, textures, GPU operations",
                "game_logic": "Scoring, hands, jokers, game rules",
                "input_handling": "Button presses, controller input",
                "audio": "Sound playback, music, effects",
                "save_load": "Save/load game state",
                "memory_management": "malloc/free, memory allocation",
                "ui_system": "Menu, overlays, UI elements",
                "unknown": "Cannot determine subsystem"
            },
        },
        "suggested_file": {
            "type": "choice",
            "instructions": "File most likely containing the bug",
            "criteria": {
                "draw_core.c": "Core rendering functions",
                "draw_gameplay.c": "In-game screen drawing",
                "scoring.c": "Hand evaluation and scoring",
                "game_state.c": "Game state management",
                "input.c": "Input handling",
                "graphics.c": "Graphics initialization and management",
                "save_load.c": "Save/load functionality",
                "main.c": "Main entry point and initialization",
                "unknown": "Cannot determine file"
            },
        },
        "reproducibility": {
            "type": "choice",
            "instructions": "How reproducible is this crash?",
            "criteria": {
                "deterministic": "Crashes every time in the same way",
                "timing_dependent": "Crashes only under specific timing/conditions",
                "random": "Crashes intermittently, no clear pattern",
                "unknown": "Cannot determine reproducibility"
            },
        },
        "severity": {
            "type": "score",
            "instructions": "Severity: 0=minor, 1=critical (data loss/corruption)",
        },
    }

    # Call Jev via OpenRouter decisions endpoint
    result = call_jev(state, questions)

    return {
        "classification": result,
        "crash_log_exists": crash_log.exists(),
        "decoded_exists": decoded_log.exists() if decoded_log else False,
    }


def dry_run_classification() -> dict:
    """Return mock classification for testing without API."""
    return {
        "classification": {
            "crash_type": "null_pointer",
            "likely_subsystem": "graphics_rendering",
            "suggested_file": "draw_core.c",
            "reproducibility": "deterministic",
            "severity": 0.72,
        },
        "crash_log_exists": True,
        "decoded_exists": False,
    }


def main():
    import argparse

    parser = argparse.ArgumentParser(description="Classify crashes with Jev")
    parser.add_argument("--json", action="store_true", help="Output as JSON")
    parser.add_argument("--dry-run", action="store_true", help="Test without API call")
    args = parser.parse_args()

    project_root = Path(__file__).parent.parent
    crash_log = project_root / "ppsspp-crash.log"
    decoded_log = project_root / "ppsspp-decoded.log"

    if args.dry_run:
        result = dry_run_classification()
    elif not crash_log.exists():
        print("✅ No crash log found — no crash to classify")
        sys.exit(0)
    else:
        result = classify_crash(crash_log, decoded_log)

    if args.json:
        print(json.dumps(result, indent=2))
    else:
        c = result["classification"]
        print("💥 Crash Classification")
        print(f"   Type: {c.get('crash_type', 'unknown')}")
        print(f"   Subsystem: {c.get('likely_subsystem', 'unknown')}")
        print(f"   File: {c.get('suggested_file', 'unknown')}")
        print(f"   Reproducibility: {c.get('reproducibility', 'unknown')}")
        print(f"   Severity: {c.get('severity', 0.5):.2f}")


if __name__ == "__main__":
    main()
