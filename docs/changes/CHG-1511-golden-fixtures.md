---
type: change
status: archived
area: project
tags: [chg, golden,fixtures]
created: |
---

# CHG-1511-golden-fixtures

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1511: the eight golden frames are compared only when somebody runs `make golden-test`
locally. CI's golden step lives in the `psp-boot` job, which is gated
`workflow_dispatch && inputs.run_smoke` — no PR and no main push runs it — and even when it
does run it **SKIPs**, because the job's own comment says CI cannot provision `Balatro.exe`
(the `.love` archive is gitignored and the original data is licensed).

The issue lists three options and says option 3 — *"make the gate say so"* — is free and
useful whatever else is chosen. This lands option 3, plus the part the options did not
cover: the fixtures themselves are checkable **without** a runtime, and nothing checked
them.

## What landed

| piece | why |
|-------|-----|
| `tests/unit/check_golden_fixtures.py` | verifies the committed fixtures: every screen in `golden.json` has its `<screen>_frame_<index>.raw`; each is the full 480×272 RGBA frame (522240 B), not a truncated blob; each frame's sha256 **equals the sha256 recorded for it**; and the set is mutually distinct via the shipped `check_distinct.py` |
| `tests/unit/Makefile` (`check-golden-fixtures`, a prerequisite of `run`) | this is what makes it reach CI: `.github/workflows/ci.yml:309` runs `make -C tests/unit && make -C tests/unit run` |
| `scripts/pre-merge-check.sh` summary | states that the gate never compares a rendered frame (#1511's option 3), so "gate passed" cannot be read as "pixels verified" |

The three rules the record cannot enforce are the ones with real failure modes: a golden
committed without its frame (or the pair committed inconsistently, which the capture
harness checks at capture time and nothing checked afterwards), a frame truncated by a
partial commit, and two screens recording one picture — the last being the state where the
gate compares a screen against itself and passes forever.

Written in Python rather than the sibling shell guards (`check_golden_json_style.sh`
etc.) because the work is JSON, byte counts and hashing, and `shasum` versus `sha256sum`
differ between this host and the Linux runner.

## Evidence

Against the committed fixtures:

```
ok   blinds: 522240 bytes, sha256 matches the record
... (eight screens)
golden distinctness OK: 8 screens, 8 distinct frames
NOTE fixtures verified only — CI has no runtime, so NO frame was compared against a build here.
```

Teeth — one mutation per class the check claims to catch, each restored and re-verified
(the frame's sha256 compared against its pre-mutation value, `git status` clean at the
end):

| mutation | caught by |
|----------|-----------|
| one flipped byte in a frame | `sha256 … does not match the record's` |
| frame truncated to 500000 B | `truncated or partial commit` |
| record's sha256 edited without re-capturing | `does not match the record's` |
| frame replaced with another screen's **and** the record updated to match | `check_distinct.py exited 1 — two goldens are byte-identical` |
| frame deleted | `no frame at …` |

The fourth needed isolating deliberately: replacing a frame *without* fixing its record is
caught by the sha rule first, so the distinctness rule is only exercised by the dangerous
state — two screens agreeing *consistently*. Worth recording, because a teeth-check that
stops at the first failure proves less than it looks.

Host suite with the new target wired: **76 PASS, 0 FAIL**, `All suites passed`.

## What this does not do

It does not verify rendering. A frame that is wrong but consistently recorded passes here
exactly as it passes a tolerance comparison — a build whose pixels moved is still caught
only by `make golden-test` with a deployed runtime. That is the spend decision #1511 leaves
open (options 1 and 2: golden runs on main pushes, or nightly), and option 1 as written is
**blocked on archive provisioning**, which neither option answers: a job that runs the
comparison needs `Balatro.exe` in the runner, and no path for that exists in the repo
today. A `push: main` golden job landed without it would SKIP on every run, which is not a
check — so that decision is commented on the issue rather than guessed at here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
