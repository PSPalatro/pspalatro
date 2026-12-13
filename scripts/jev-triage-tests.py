#!/usr/bin/env python3
"""Triage PSP-latro test failures using TypeSafe Jev via OpenRouter.

Usage:
    scripts/jev-triage-tests.py [--json]

Reads test output, classifies failures, suggests fix priority.

Requires:
    pip install openai
    export OPENROUTER_API_KEY="sk-or-..."
"""

import json
import subprocess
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


def run_tests_and_capture() -> dict:
    """Run make test and capture structured output."""
    project_root = Path(__file__).parent.parent
    result = subprocess.run(
        ["make", "test"],
        capture_output=True,
        text=True,
        timeout=300,
        cwd=project_root,
    )

    # Parse failures
    failures = []
    for line in result.stdout.split("\n"):
        if "FAIL" in line or "Error" in line or "error:" in line.lower():
            failures.append(line.strip())

    return {
        "exit_code": result.returncode,
        "stdout": result.stdout[-2000:],  # Last 2000 chars
        "stderr": result.stderr[-1000:],
        "failures": failures[:20],  # Top 20 failure lines
    }


def triage_test_failures(test_output: dict) -> dict:
    """Classify test failures using Jev."""

    state = {
        "test_output": test_output["stdout"][-1500:],
        "failures": test_output["failures"],
        "exit_code": test_output["exit_code"],
        "project": "PSP-latro",
        "test_suites": [
            "scoring",
            "game_state",
            "joker_effects",
            "shop",
            "blinds",
            "events",
            "graphics",
            "ui",
            "save_load",
        ],
    }

    # Define questions for Jev (OpenRouter format with criteria)
    questions = {
        "primary_failure": {
            "type": "choice",
            "instructions": "What type of failure is this?",
            "criteria": {
                "scoring_regression": "Scoring logic produces wrong values",
                "state_corruption": "Game state becomes inconsistent or corrupted",
                "rendering_bug": "Visual rendering produces incorrect output",
                "input_handling": "Input events not processed correctly",
                "memory_leak": "Memory not freed or allocated incorrectly",
                "test_flaky": "Test passes sometimes, fails other times",
                "test_environment": "Test infrastructure or setup issue",
                "unknown": "Cannot determine failure type"
            },
        },
        "root_cause_file": {
            "type": "choice",
            "instructions": "Which source file likely has the bug?",
            "criteria": {
                "scoring.c": "Hand evaluation and scoring logic",
                "game_state.c": "Core game state management",
                "joker_effects.c": "Joker card effect implementations",
                "draw_core.c": "Core rendering and drawing functions",
                "draw_gameplay.c": "In-game screen rendering",
                "input.c": "Input handling and event processing",
                "save_load.c": "Save/load functionality",
                "test_stubs.c": "Test stub implementations",
                "unknown": "Cannot determine source file"
            },
        },
        "is_regression": {
            "type": "noul",
            "instructions": "Is this a regression from a recent change?",
            "criteria": {
                "true": "Test was passing before, now fails after recent changes",
                "false": "Test has been failing for a while or is a new test"
            },
        },
        "fix_priority": {
            "type": "score",
            "instructions": "Priority: 0=skip, 0.5=fix soon, 1=fix now",
        },
        "should_skip": {
            "type": "noul",
            "instructions": "Should this test be skipped while investigating?",
            "criteria": {
                "true": "Test blocks other work, skip temporarily",
                "false": "Test should remain active during investigation"
            },
        },
    }

    # Call Jev via OpenRouter decisions endpoint
    result = call_jev(state, questions)

    return {
        "triage": result,
        "failure_count": len(test_output["failures"]),
        "exit_code": test_output["exit_code"],
    }


def dry_run_triage(failures: list[str]) -> dict:
    """Return mock triage for testing without API."""
    return {
        "triage": {
            "primary_failure": "scoring_regression",
            "root_cause_file": "scoring.c",
            "is_regression": True,
            "fix_priority": 0.75,
            "should_skip": False,
        },
        "failure_count": len(failures),
        "exit_code": 1,
    }


def main():
    import argparse

    parser = argparse.ArgumentParser(description="Triage test failures with Jev")
    parser.add_argument("--json", action="store_true", help="Output as JSON")
    parser.add_argument("--dry-run", action="store_true", help="Test without API call")
    args = parser.parse_args()

    if args.dry_run:
        print("🧪 Running tests (dry-run mode)...")
        print("✅ All tests passed (mock)")
        sys.exit(0)

    print("🧪 Running tests...")
    test_output = run_tests_and_capture()

    if test_output["exit_code"] == 0:
        print("✅ All tests passed")
        sys.exit(0)

    print(f"❌ {len(test_output['failures'])} failures detected")
    print("🔍 Classifying with Jev...")

    triage = triage_test_failures(test_output)

    if args.json:
        print(json.dumps(triage, indent=2))
    else:
        t = triage["triage"]
        print("\n📋 Test Triage Results")
        print(f"   Failure Type: {t.get('primary_failure', 'unknown')}")
        print(f"   Likely File: {t.get('root_cause_file', 'unknown')}")
        print(f"   Regression: {t.get('is_regression', False)}")
        print(f"   Priority: {t.get('fix_priority', 0.5):.2f}")
        print(f"   Skip Test: {t.get('should_skip', False)}")

        if t.get("is_regression"):
            print("\n⚠️  REGRESSION DETECTED — check recent commits")


if __name__ == "__main__":
    main()
