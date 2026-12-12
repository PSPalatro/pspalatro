# CHG-1780-harness-stale-dumps

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1780: `ppsspp_headless_smoke.sh` deleted the previous dump from the
hermetic home and then `cp -rf`'d the whole `--runtime` dir over it. The
shared PPSSPP home accumulates per-run outputs (`frame_base.raw`,
`sweep_*.raw`, `frame_ingame.raw`, `mem_report.txt` from every lane's
runs), so the copy restored the "deleted" dump, the wait loop found it
instantly, and the gate compared a stale frame — including runs whose
binary never wrote anything. Cost the #1754 lane ~2h of misdiagnosis
(warps, transitions, ccache, and the draw path exonerated one by one).

## Change

One line in `install_runtime()` (`tests/integration/ppsspp_headless_smoke.sh`):
after all copies, `rm -f "$dst"/*.raw "$dst"/mem_report.txt`. Covers both
memstick roots (the function runs per root). `test_results.json` is
deliberately not matched — it is a legitimate TEST_MODE input.

## Verification

- `bash -n`: clean. `shellcheck -S warning`: clean.
- Functional, against the real patched function extracted from the file:
  runtime seeded with `frame_base.raw` + `frame_ingame.raw` +
  `sweep_07.raw` + `mem_report.txt` → after install, 0 raws and no
  mem_report in either root; `Balatro.exe`, `EBOOT.PBP`,
  `test_results.json` preserved.
- Mutant control: same harness against the pre-fix function leaves all 3
  stale raws in place — the check bites.
- No live emulator run (box OOM-kills PPSSPP at ~91MB free); the change
  is provision-time file hygiene, fully covered by the simulation above.
