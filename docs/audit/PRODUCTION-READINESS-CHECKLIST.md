---
type: doc
status: reviewed
---

# Production Readiness Checklist

## Blocking for release
- [ ] Host tests pass on Linux with ASan/UBSan (`make -C tests/unit run`)
- [ ] PSP native build passes (`make clean && make`)
- [ ] Memory budget met (`make pre-merge-check` step 2b)
- [ ] Hardware bench #1063 rows R1–R7 recorded
- [ ] Golden frames reproducible (#2294 resolved)
- [ ] Save-path integrity verified (gap audit #851/#852)
- [ ] Offline release gate recorded (`scripts/verify-release.sh`)
- [ ] No unwaived sanitizer findings

## Non-blocking / follow-up
- [ ] Reachability 83/114 baseline updated if new modules reachable
- [ ] Coverage baseline recorded
- [ ] Clang-tidy clean on changed paths
- [ ] Clang Tidy + cppcheck reports archived

## Evidence locations
- Bench log: `docs/qa/bench-log-template.md`
- Tests: `tests/integration/golden/`
- Release hash: `EBOOT.PBP`
- Report: `docs/audits/PRODUCTION-READINESS-YYYY-MM-DD.md`
