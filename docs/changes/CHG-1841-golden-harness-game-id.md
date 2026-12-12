# CHG-1841-golden-harness-game-id

`make golden-test` could not capture any frame at all.

## Context

Found while trying to verify the #1818 blind-select fix. On a clean worktree of
`github/main` (`c7b78dc2`) with **no game-code changes**, the golden run failed
with:

```
HARNESS FAIL: emulator exited before frame dump was produced
```

Goldens could not be captured or verified on any screen. This is the test
infrastructure being unable to run, not a rendering regression.

## Approach

PPSSPP derives the ms0 game directory from the **EBOOT title**, not from the path
it is launched at. The golden path in `tests/integration/ppsspp_headless_smoke.sh`
was welded to one hardcoded id in three places:

- `GAME_DIR_NAME="PSPalatroBGTest"` — the only id the runtime is installed under
- the pre-run cleanup, which removed `frame_base.raw` from the `PSPalatroBGTest`
  path only
- the boot command itself

A build whose EBOOT does not override the title mounts as `PSPalatro`, so the
runtime was installed where the game did not look. It had no assets, never
reached the render test, and the emulator exited with no frame dump.

Two distinct failures from one cause:

1. **No frame at all** — assets installed under an id the game never mounts.
2. **A stale frame compared as this run's** — the pre-run cleanup only cleared
   the `PSPalatroBGTest` path, so a dump left in the other id satisfied the
   `find "$HOME"` wait loop instantly.

The `test_results` path at line 482 already handled this correctly: it probes both
ids and picks whichever exists. The golden path never got the same treatment, so
the fix brings it in line rather than inventing a new mechanism.

**Changes:**

- `install_runtime` installs the runtime and EBOOT under **both** ids. The game
  reads whichever it mounts as.
- The pre-run cleanup removes `frame_base.raw` under **both** ids, so a stale
  dump can never be compared as this run's frame.

The `find "$HOME"` wait loop is deliberately left alone — it already finds the
dump wherever the game writes it, and narrowing it would reintroduce the
hardcoding this removes.

Test infrastructure only; no game code touched.

## Alternatives rejected

- **Boot the EBOOT from the `PSPalatro` path instead** — the title is what
  decides the mount, so the path is not the lever. Both are installed instead.
- **Parameterise the game id** — a third value to keep in sync with the build
  system, where the defect came from in the first place. Two known ids beats one
  wrong one.
- **Raise the wait timeout** — the emulator was exiting, not waiting. The frame
  was never coming.

## Outcome

On a clean `main` with no game-code changes:

```
GOLDEN PASS [menu]:   frame matches golden within tolerance
GOLDEN PASS [blinds]: frame matches golden within tolerance
```

Both previously failed to capture a frame at all.

## Follow-up found, not fixed here

The same run reached `ingame` and **captured and compared** it — the harness
working as intended — and reported a real content difference:

```
pixels_over_tolerance: 5390  (ratio 0.0413, tolerance 0.005)
max_channel_diff_any_pixel: 255
```

`ingame` has drifted from its recorded golden. It was previously unreachable
because the harness never compared it. That is a separate defect from the
harness fault and is tracked in the #1841 issue description.

## Related

- PR #1834 fixed the same hardcoded-game-id class of bug in the playthrough
  harness. This is the second instance, in the other harness.
