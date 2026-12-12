#!/usr/bin/env python3
"""Classify PSPalatro build errors using TypeSafe Jev via OpenRouter.

Usage:
    scripts/jev-classify-errors.py [--json] [--verbose]

Reads build-errors.log, sends to Jev, returns structured classification.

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


def get_recent_changes() -> list[str]:
    """Get recently changed files from git."""
    try:
        result = subprocess.run(
            ["git", "diff", "--name-only", "HEAD~3"],
            capture_output=True,
            text=True,
            timeout=5,
        )
        if result.returncode == 0:
            return [f for f in result.stdout.strip().split("\n") if f]
    except Exception:
        pass
    return []


def classify_build_errors(errors_log: Path, verbose: bool = False) -> dict:
    """Classify build errors using Jev."""

    if not errors_log.exists():
        return {"status": "no_errors", "errors": []}

    errors = errors_log.read_text().strip().split("\n")
    if not errors or errors == [""]:
        return {"status": "no_errors", "errors": []}

    # Read recent git changes for context
    recent_changes = get_recent_changes()

    # Build state for Jev
    state = {
        "build_errors": errors[:10],  # Top 10 errors
        "error_count": len(errors),
        "recent_changes": recent_changes[:5],  # Last 5 changed files
        "project": "PSPalatro",
        "language": "C",
        "toolchain": "PSPSDK (psp-gcc)",
    }

    # Define questions for Jev (OpenRouter format with criteria)
    questions = {
        "root_cause": {
            "type": "choice",
            "instructions": "Classify the primary build error category",
            "criteria": {
                "type_error": "Variable type mismatch or incompatible type assignment",
                "missing_symbol": "Undefined function, variable, or macro",
                "missing_include": "Header file not included",
                "linker_error": "Unresolved symbols at link time",
                "macro_error": "Preprocessor macro undefined or misused",
                "syntax_error": "Code syntax violation (missing semicolon, bracket, etc.)",
                "incompatible_types": "Type casting or conversion error",
                "unknown": "Cannot determine error category"
            },
        },
        "fix_strategy": {
            "type": "choice",
            "instructions": "Suggested fix strategy for this error",
            "criteria": {
                "add_include": "Add missing #include directive",
                "fix_type_cast": "Add explicit type cast or fix type",
                "add_forward_decl": "Add forward declaration for struct/function",
                "fix_function_signature": "Fix function parameter types or return type",
                "add_missing_symbol": "Define missing function or variable",
                "fix_syntax": "Fix syntax error (brackets, semicolons, etc.)",
                "revert_change": "Revert recent change that caused the error",
                "needs_investigation": "Requires deeper code analysis"
            },
        },
        "severity": {
            "type": "score",
            "instructions": "How critical is this error: 0=trivial fix, 1=complex refactor",
        },
        "retry_worthwhile": {
            "type": "noul",
            "instructions": "Is this fixable in one more attempt or should we escalate to human review?",
            "criteria": {
                "true": "Error is straightforward and fixable in one attempt",
                "false": "Error requires investigation or multiple changes"
            },
        },
    }

    # Call Jev via OpenRouter decisions endpoint
    result = call_jev(state, questions)

    return {
        "status": "classified",
        "classification": result,
        "error_count": len(errors),
        "top_errors": errors[:5],
    }


def dry_run_classification(errors: list[str]) -> dict:
    """Return mock classification for testing without API."""
    return {
        "status": "classified",
        "classification": {
            "root_cause": "missing_symbol",
            "fix_strategy": "add_forward_decl",
            "severity": 0.35,
            "retry_worthwhile": True,
        },
        "error_count": len(errors),
        "top_errors": errors[:5],
    }


def main():
    import argparse

    parser = argparse.ArgumentParser(description="Classify build errors with Jev")
    parser.add_argument("--json", action="store_true", help="Output as JSON")
    parser.add_argument("--verbose", action="store_true", help="Show full details")
    parser.add_argument("--dry-run", action="store_true", help="Test without API call")
    args = parser.parse_args()

    project_root = Path(__file__).parent.parent
    errors_log = project_root / "build-errors.log"

    if args.dry_run:
        if not errors_log.exists():
            result = {"status": "no_errors", "errors": []}
        else:
            errors = errors_log.read_text().strip().split("\n")
            result = dry_run_classification(errors)
    else:
        result = classify_build_errors(errors_log, verbose=args.verbose)

    if args.json:
        print(json.dumps(result, indent=2))
    else:
        if result["status"] == "no_errors":
            print("✅ No build errors to classify")
            sys.exit(0)

        cls = result["classification"]
        print("🔍 Build Error Classification")
        print(f"   Errors: {result['error_count']}")
        print(f"   Root Cause: {cls.get('root_cause', 'unknown')}")
        print(f"   Fix Strategy: {cls.get('fix_strategy', 'needs_investigation')}")
        print(f"   Severity: {cls.get('severity', 0.5):.2f}")
        print(f"   Retry Worthwhile: {cls.get('retry_worthwhile', False)}")

        if args.verbose:
            print("\n   Top Errors:")
            for e in result["top_errors"][:3]:
                print(f"     {e}")

        # Exit code based on recommendation
        if not cls.get("retry_worthwhile", True):
            print("\n⚠️  Recommendation: Escalate to human review")
            sys.exit(2)
        else:
            print(f"\n💡 Suggested: {cls.get('fix_strategy', 'investigate')}")


if __name__ == "__main__":
    main()
