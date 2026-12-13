# CHG-1901-golden-capture-no-kill-optout
type: fix
status: done
area: project
tags: [test-infra, integration, qa]

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

`scripts/close-ppsspp.sh` ends in `pkill -x` over `PPSSPPSDL PPSSPP ppsspp
PPSSPPHeadless` -- **every** PPSSPP on the machine, including a sibling
session's in-flight capture. Two concurrent agents on one host kill each other's
runs.

The repo already solved this in two places. `tests/integration/qa_case.sh:147`
honours `QA_CASE_NO_KILL=1` and says why in a comment. `scripts/golden-sweep.sh:68`
refuses to start when a capture is already in flight, and `Makefile:1011`
documents that the refusal exits 2 so a sweep that did not run never reads as one
that passed.

The gap: the two scripts on the hot path did neither.

- `tests/integration/ppsspp_headless_smoke.sh:276` and `:557` -- **`make golden-test`**
- `scripts/ppsspp-capture.sh:72` -- **`make deploy` / screenshot capture**

## Change

All three call sites now sit behind the existing `QA_CASE_NO_KILL=1` gate, so
the flag `qa_case.sh` already documents means what it says across the
integration suite:

```sh
if [ "${QA_CASE_NO_KILL:-0}" != "1" ]; then
    bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true
fi
```

Default behaviour is unchanged -- the pkill still runs unless a session opts
out. This does not make concurrent captures safe; it stops a session that knows
it shares the machine from doing collateral damage. The underlying collision is
the shared Memory Stick (`~/.config/ppsspp/PSP`), where save state, settings.ini,
the deployed EBOOT and the capture/log paths are all read by whichever instance
started last. Serialising is the honest fix there, and is not this change.

#1866 (`86d5db43`) made this failure *diagnosable* -- the message names host
contention and a cold `--home` as causes outside the build, and retries once. It
did not remove the collision, and a retry can be defeated by a second kill. This
removes the second kill.

## Tasks

- [x] Gate both `ppsspp_headless_smoke.sh` call sites
- [x] Gate the `ppsspp-capture.sh` call site
- [x] Match the existing `qa_case.sh` gate exactly, including the env var name
- [x] Prove both directions of the gate

## Verification

| Check | Result |
|---|---|
| `bash -n` on both edited scripts | OK |
| instrumented probe, flag unset | `close-ppsspp.sh WAS called` |
| instrumented probe, `QA_CASE_NO_KILL=1` | `close-ppsspp.sh was NOT called` |
| every call site in both files gated | 2 of 2 in the smoke script, 1 in the capture script |

The control-flow probe substitutes an instrumented `close-ppsspp.sh` that drops
a marker file, then asserts on whether the marker appears. The pkill behaviour
itself is pre-existing and untouched; what this change alters is *whether the
script is called*.

## Context sync

- [x] No -- change is internal, no context update needed

## Notes

**A process-level test was attempted first and could not be made to work on this
host.** The natural test is to spawn a decoy named `ppsspp` and check whether
`pkill -x` reaches it. The decoy is SIGKILLed within ~0.5s of launch, before any
pkill could -- so both the control and the test case read "dead", and the
discrimination the test existed to make was impossible. Two earlier versions of
that script reported results anyway (one backgrounded the decoy in a subshell so
its PID did not survive; one then asserted on a decoy that was already dead).
Neither proved anything. Replaced with the marker-file probe above, which tests
the control flow this change actually adds.

**Not done: `golden-sweep.sh`'s busy refusal, replicated here.** It is a
behavioural change rather than an opt-out -- refusing to run, and exiting 2 --
and it deserves its own issue rather than riding along in a fix whose claim is
"honour the existing flag".

## See Also

- [[docs/changes/CHG-1866-golden-capture-retry-and-diagnosis.md]] -- the retry
  and honest diagnosis this completes
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
