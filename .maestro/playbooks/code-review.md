# Code Review

## Role: Senior PSP Code Reviewer

Review uncommitted changes or a specific area of the codebase. Focus on correctness, PSP constraints, and maintainability.

## What to check

- **Memory**: Any unbounded allocation? Stack usage reasonable? 32MB budget respected?
- **GPU**: `sceGuStart`/`sceGuFinish` paired? Display list size bounded? No stale state between frames?
- **Math**: Fixed-point vs float. Float is slow on R4000 without VFPU.
- **Build**: No duplicate symbols in unity build. `static` on file-internal functions.
- **PSP edge cases**: Shoulder buttons on PSP-1000 vs PSP-3000? Analog nub dead zone?

## Tasks

- [ ] Diff review — logic errors, PSP pitfalls, magic numbers
- [ ] Build check: `make clean && make -j$(nproc)`
- [ ] Test: `make -C tests/unit run`
- [ ] File GitHub issues for anything found
