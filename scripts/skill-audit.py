#!/usr/bin/env python3
"""
skill-audit.py — Validate SKILL.md files against project format rules.

Rules enforced:
  1. No "## Workflow" heading (must be "## Procedure")
  2. Line count ≤ 200
  3. description frontmatter field uses "Use when" not "Use for"

Usage:
  python scripts/skill-audit.py [--path .] [--fix] [--json]

Exit codes:
  0 — all files pass
  1 — violations found
"""

import argparse
import json
import os
import re
import sys


def parse_frontmatter_line(line: str) -> tuple[str, str] | None:
    """Extract key: value from frontmatter line. Returns (key, value) or None."""
    m = re.match(r'^(\w+):\s+"(.+)"\s*$', line)
    if m:
        return m.group(1), m.group(2)
    return None


def check_file(path: str, fix: bool) -> list[dict]:
    """Check a single SKILL.md. Returns list of violations."""
    violations = []
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()
    lines = content.split("\n")

    # Rule 1: No ## Workflow heading
    for i, line in enumerate(lines, 1):
        if line.strip() == "## Workflow":
            if fix:
                lines[i - 1] = line.replace("## Workflow", "## Procedure")
                # ponytail: simple string replace, ok for single-line heading
            violations.append({
                "file": path,
                "line": i,
                "rule": "workflow_heading",
                "detail": "## Workflow found, must be ## Procedure",
                "fixed": fix,
            })

    # Rule 2: Line count ≤ 200
    actual_lines = len(lines)
    # If last line is empty, don't count it (common editor trailing newline)
    if actual_lines > 0 and lines[-1].strip() == "":
        actual_lines -= 1
    if actual_lines > 200:
        violations.append({
            "file": path,
            "line": None,
            "rule": "line_count",
            "detail": f"{actual_lines} lines, max 200",
            "fixed": False,
        })

    # Rule 3: description uses "Use when" not "Use for"
    in_frontmatter = False
    for i, line in enumerate(lines, 1):
        if line.strip() == "---":
            in_frontmatter = not in_frontmatter
            continue
        if in_frontmatter:
            kv = parse_frontmatter_line(line)
            if kv and kv[0] == "description":
                if "Use for" in kv[1] and "Use when" not in kv[1]:
                    new_desc = kv[1].replace("Use for", "Use when", 1)
                    if fix:
                        lines[i - 1] = line.replace(kv[1], new_desc)
                    violations.append({
                        "file": path,
                        "line": i,
                        "rule": "description_format",
                        "detail": "description uses 'Use for' instead of 'Use when'",
                        "fixed": fix,
                    })

    # Write fixes back if any violations were fixable
    if fix and violations:
        fixed_content = "\n".join(lines)
        with open(path, "w", encoding="utf-8") as f:
            f.write(fixed_content)

    return violations


def main():
    parser = argparse.ArgumentParser(description="Validate SKILL.md files")
    parser.add_argument("--path", default=".", help="Root path to scan")
    parser.add_argument("--fix", action="store_true", help="Auto-fix violations")
    parser.add_argument("--json", action="store_true", help="JSON output")
    args = parser.parse_args()

    root = os.path.abspath(args.path)
    all_violations = []
    total_files = 0

    for dirpath, _, filenames in os.walk(root):
        # Skip .git and hidden dirs
        if "/." in dirpath:
            continue
        for fn in filenames:
            if fn == "SKILL.md":
                total_files += 1
                full = os.path.join(dirpath, fn)
                all_violations.extend(check_file(full, args.fix))

    exit_code = 1 if all_violations else 0

    if args.json:
        result = {
            "exit": exit_code,
            "violations": all_violations,
            "count": len(all_violations),
        }
        output = {
            "script": "skill-audit",
            "version": 1,
            "status": "PASS" if exit_code == 0 else "FAIL",
            "exit_code": exit_code,
            "state_update": {},
            "summary": f"audited {total_files} files, {len(all_violations)} violations",
            "details": result,
            "errors": [],
        }
        print(json.dumps(output, indent=2))
    else:
        if all_violations:
            print(f"FAILED — {len(all_violations)} violation(s):")
            for v in all_violations:
                where = f":{v['line']}" if v["line"] else ""
                fixed = " [FIXED]" if v.get("fixed") else ""
                print(f"  {v['file']}{where} — {v['rule']}: {v['detail']}{fixed}")
        else:
            print("PASSED — all SKILL.md files compliant")

    sys.exit(exit_code)


if __name__ == "__main__":
    main()
