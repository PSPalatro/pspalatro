#!/usr/bin/env python3
"""check_memory_log_fields.py — memory logs report measurements, not constants (#2680).

The issue's re-scoped defect: debug_log_memory() wrote `total_kb` as a literal
32 * 1024, and that fabricated field was treated as proof the 64 MB partition
request was ignored. There is no sceKernel call for partition size, so the
field is removed; free_kb and max_block_kb remain the real measurements.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "src" / "debug_log_cats.c"


def main():
    text = SRC.read_text(encoding="utf-8")
    m = re.search(r"void\s+debug_log_memory\s*\(void\)\s*\{(.*?)\n\}", text, re.S)
    if not m:
        print(f"FAIL: debug_log_memory() not found in {SRC}", file=sys.stderr)
        return 2
    body = m.group(1)
    failures = []
    if re.search(r'\bdbg_int\s*\(\s*"total_kb"', body):
        failures.append('debug_log_memory still emits fabricated "total_kb"')
    if not re.search(r'\bdbg_int\s*\(\s*"free_kb"', body):
        failures.append('debug_log_memory lost the measured "free_kb" field')
    if not re.search(r'\bdbg_int\s*\(\s*"max_block_kb"', body):
        failures.append('debug_log_memory lost the measured "max_block_kb" field')
    if "hal_kernel_total_free_mem_size" not in body or "hal_kernel_max_free_mem_size" not in body:
        failures.append("debug_log_memory no longer reads the kernel free-memory measurements")
    if failures:
        for failure in failures:
            print(f"FAIL: {failure}", file=sys.stderr)
        return 1
    print("PASS: debug_log_memory emits only measured memory fields (no fabricated total_kb)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
