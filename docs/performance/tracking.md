---
type: doc
status: done
area: perf
tags: [performance, tracking, automation]
priority: p1
---

# Performance Tracking

**Proposed** — never built: there is no automated performance tracker in this repository. The
measurements that exist are dated records, listed below.

## What is not here

This page used to carry inline listings for a `perf-track.sh` → `perf-compare.sh` pair that would
write JSON metrics under a `metrics/` directory, a dashboard file to read them back, and a GitHub
Actions workflow to run the pair in CI. None of those files was ever written, and the CI they
assumed has been retired, so the listings were removed rather than left to read as instructions a
contributor should follow.

If a tracker is wanted, it is a decision to take first: the CI it assumed does not exist, and the
host this port is measured on is not the PSP (see `docs/archive/performance_gameplay_2026-09.md`
for what a headless measurement here can and cannot settle).

## What does the job now

| Job | How it is done |
|---|---|
| Build a profiled binary | `make profile` (per-file `-O0 -g -pg`), then `make profile-deploy` |
| Read a run's per-frame timing log | `scripts/frame-log-summary.py` |
| Compare every committed golden screen | `scripts/golden-sweep.sh`, or `make golden-test` |
| Re-record goldens after a deliberate change | `scripts/golden-update.sh` |
| Real-hardware bench evidence | `scripts/bench-log-report.py`, `docs/audit/V16-BENCH-2026-08-15.md` |

## Recorded measurements

| Record | What it measured |
|---|---|
| `docs/archive/performance_baseline.md` | The July 2026 boot baseline |
| `docs/archive/performance_profile_2026-08.md` | The August 2026 psp-gprof pass (issue #954) |
| `docs/archive/performance_gameplay_2026-09.md` | What this repo can and cannot measure about frame cost (issue #1480) |
| `docs/audit/PERF-RESEARCH-2026-09-07.md` | Profiling research findings, 2026-09-07 |

## See Also

- [[docs/performance/profiling|Performance Profiling]]
- [[docs/testing/ppsspp|PPSSPP Testing]]
- [[HOME|Back to Home]]
