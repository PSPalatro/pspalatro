#!/usr/bin/env python3
"""check_unmapped_allowlist.py — known-uncovered allowlist stays reasoned and bounded (#2593)."""
import subprocess, sys, tomllib
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
overlay = tomllib.load(open(ROOT / "tests/gates/path-map.overlay.toml", "rb"))
allow = overlay.get("allowlist", {})
files_map = tomllib.load(open(ROOT / "tests/gates/path-map.toml", "rb")).get("files", {})
files_build = overlay.get("files_build", {})
errors = []
for path, reason in allow.items():
    if not (ROOT / path).is_file(): errors.append(f"allowlist names missing path {path}")
    if not isinstance(reason, str) or not reason.strip(): errors.append(f"allowlist path {path} has no reason")
    if path in files_map: errors.append(f"allowlist path {path} is already mapped")
    if path in files_build: errors.append(f"allowlist path {path} is already in files_build")
sources = [f for f in subprocess.check_output(["git", "ls-files", "src"], cwd=ROOT, text=True).splitlines() if f.endswith(".c")]
unmapped = sorted(f for f in sources if f not in files_map and f not in allow)
print(f"unmapped src/*.c count: {len(unmapped)}")
if unmapped: errors.append("unmapped sources not listed in allowlist: " + ", ".join(unmapped))
rink = subprocess.run(["python3", str(ROOT / "scripts/gates/resolve_paths.py")], input="\n".join(sorted(allow)) + "\n", text=True, capture_output=True, cwd=ROOT)
if rink.returncode != 0:
    errors.append(f"resolve_paths failed on allowlist: {rink.stderr.strip()}")
else:
    for row in rink.stdout.splitlines():
        cols = row.split("|")
        if len(cols) != 5 or cols[3] != "0" or not cols[4]:
            errors.append(f"allowlist row should be build-only non-gap with reason: {row}")
probe = subprocess.run(["python3", str(ROOT / "scripts/gates/resolve_paths.py")], input="src/__unmapped_probe__.c\n", text=True, capture_output=True, cwd=ROOT)
if probe.returncode != 0 or probe.stdout.strip().split("|")[-2:] != ["1", ""]:
    errors.append(f"unmapped source did not stay a gap: {probe.stdout.strip()} {probe.stderr.strip()}")
if errors:
    for e in errors: print(f"FAIL: {e}", file=sys.stderr)
    sys.exit(1)
print("PASS: allowlist has reasons for every known-uncovered source; new unmapped sources stay gaps")
