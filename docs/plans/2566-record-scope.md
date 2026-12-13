**Current** — the plan being implemented for #2566.

# 2566 — the record path derives its scope, and `--all` is explicit

## Today (measured)

`scripts/golden-update.sh` takes `--screens "name:id ..."` or nothing. Given nothing it
reads `GOLDEN_ALL_SCREENS` from the Makefile and records **all 25**, each captured twice
(record + verify, #1542). One screen's change therefore costs ~50 captures.

The compare path (`scripts/golden-fast.sh`) already derives: `diff ∩ sources`, with the
core five added as a backstop, and shared-infra/untracked widening to all 25.

## What this changes

- **A shared derivation**, a new scope script beside the other golden scripts: given a changed-file list, the map and
  the ordered screen list, print the derived `name:id` set and a reason per screen. Pure:
  no git, no emulator, so a selftest can drive it.
- **`golden-update.sh`** calls it when neither `--screens` nor `--all` is given, prints the
  derived set and its reasons **before** any capture, and records only those.
- **No core-set backstop on the record path.** A screen whose frame did not move gains
  nothing from a re-record and loses a good anchor; the ticket's rule.
- **`--all`** is the explicit every-screen re-record (what no-flag did before).
- **An empty set is a sentence, not a sweep**: `0 screens recorded — the diff touches no
  screen's declared source`, exit 0, no capture.
- **Shared infra and untracked sources still widen to all**, because those genuinely can
  move any screen; the difference from today is that the reason is printed, and the cost
  is paid only when the reason is real.
- **`--print-only`** on the record path, so the scope can be inspected without booting.

Verification stays exactly as it is: the derived set decides *which* screens, never
whether each is verified.

## Tests

- A new selftest beside the golden checks: fixture changed-lists → expected sets:
  a shop source, a shared-infra file, an untracked file, an empty/docs-only diff, and a
  change to a file no screen declares.
- The rule is copied from `golden-fast.sh` with the core set removed; both files carry a
  cross-reference comment, and the selftest pins the answers so a change to one is noticed.
