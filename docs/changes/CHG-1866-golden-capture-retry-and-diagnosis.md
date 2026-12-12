# CHG-1866-golden-capture-retry-and-diagnosis
type: doc
status: done
area: project
tags: [goldens, test-infra, harness]

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

`tests/integration/ppsspp_headless_smoke.sh` emitted one message for every capture
that produced no frame:

```
HARNESS FAIL: emulator exited before frame dump was produced
```

Two causes produce it, and **neither is the build under test**:

1. **PPSSPP holds a single global mutex on this host.**
   `scripts/close-ppsspp.sh` ends in a host-wide `pkill -x ppsspp` for
   `PPSSPPSDL PPSSPP ppsspp PPSSPPHeadless`. A sibling session working through
   `make golden-test` calls it before each of its ten launches, so any capture
   running in any other worktree can be killed by that session's own pre-launch
   close. The danger is the shape: a capture starting just after a sibling's
   `pkill` survives, one starting just before it does not. The failure is
   intermittent and correlated with *other sessions' activity*.
2. **A cold `--home` can fail to dump**, while Vulkan warms its shader and
   pipeline cache. Cold-home failure then warm-home success is a cache, not
   non-determinism — but it produced the same text.

Both read as a red build. That is the worst signal shape there is: people learn
to ignore it, and the next real failure is ignored with it.

## Approach

**Retry once, then name both causes.** `CAPTURE_ATTEMPTS` (default 2, set 1 to
restore single-shot) re-runs the boot. Both causes self-heal on a second run in
practice, so the common case stops failing at all.

Each attempt clears any `frame_base.raw` left by a previous one, so a stale
frame can never be compared as the current capture. The timeout case is still
reported distinctly from the emulator-died case — only the second is consistent
with these causes.

**The failure message deliberately does not diagnose which cause it was.** A
failing run and a passing run were compared directly: their emulator logs are
the same shape line for line — 404 lines, the same `BOOT`, the same benign
`controls.ini` complaint, the same `Leaving main`. There is no signature to
grep for. A diagnostic that picked one would be guessing, and a wrong guess
sends the reader off to debug a build that is fine. The message names both and
says what to do: re-run with no other session using the emulator, and treat the
build as suspect only if it still fails.

## Tasks

- [x] Retry the capture once, clearing stale dumps per attempt
- [x] Keep the timeout and emulator-died failures distinct
- [x] Replace the single generic message with both causes and a next step
- [x] `CAPTURE_ATTEMPTS=1` restores the previous single-shot behaviour

## Verification

- [x] Failure path: a stub emulator that never dumps — retry fires, both
      attempts run, exit 2 preserved, new message printed
- [x] Retry path: a stub that fails once then writes a valid frame — attempt 1
      fails, attempt 2 dumps, the comparison runs normally
- [x] Happy path: a real EBOOT under real PPSSPP, `screen booster` — `RC=0`,
      `match: true`, no retry, so the common path is unchanged
- [x] `make test` passes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**The retry is the fix; the message is the honesty.** A retry alone would paper
over the flakiness, and a message alone would leave people hitting it. The
message is the part that has to be right, because a capture failure is the one
place where telling someone to go debug the wrong thing is most likely.

**Retry is not safe for `make golden-record` by argument, only by
construction.** The raw recorder overwrites the committed golden with whatever
it captures, so a retry that eventually succeeds is fine but a retry that
rescues a flake would commit a flaky frame. `CAPTURE_ATTEMPTS=1` is the escape
hatch if that ever matters; not needed today, because the retry only re-runs
when *no* frame was produced, so there is no bad frame to commit.

**Not addressed:** the underlying contention. `close-ppsspp.sh` is
host-wide by design (the script explains why `pkill -f` is unsafe), so two
sessions genuinely cannot capture at once on one host. Serialising sessions is
a workflow answer, not a harness one.

## See Also

- #1855 — found while measuring the seed-ordering fix
- #1863 — the `main`-level build break that blocked every `make golden-*` run
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
