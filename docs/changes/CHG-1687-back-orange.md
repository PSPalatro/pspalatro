# CHG-1687-back-orange

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`src/ui/ui_settings.c:704` builds the settings screen's Back button with `COLOR_BACK_ORANGE`, and that
constant rendered **blue**. `src/colors.h` stores colours as `0xAABBGGRR` (its own section header says
ABGR), so a literal's three low bytes read right-to-left as `#RRGGBB` — and this one was written in the
opposite order:

    COLOR_STAKE_ORANGE  0xFF4488FFu  ->  B=44 G=88 R=FF  ->  #FF8844  orange   (correct)
    COLOR_BACK_ORANGE   0xFFFF8844u  ->  B=FF G=88 R=44  ->  #4488FF  BLUE     (comment claimed "#FF8844")

Three independent sources agree on the intent, and none of them is a guess: the constant's own comment
(`// Orange (#FF8844)`), the file's convention as spelled correctly by `COLOR_STAKE_ORANGE` for the
identical target colour, and the design spec —
`docs/design/specs/settings-modal.md` §6: "Color: `COLOR_BACK_ORANGE` (#FF8844)".

The constant was added **today** by the lane that fixed #1635's C4 finding (the settings toggle), one
line from `COLOR_STEPPER_BG` — which is C3 of the same audit, "documented brown/orange and evaluates to
blue". So the fix for one finding in that file reproduced the neighbouring finding's defect class. This
is the check §4 of `docs/audit/WIDGETS-1635.md` asks for and which had not been run:

> **C3** — decide the intent and make the constant match, **then check the other constants with prose
> names for the same transposition.**

`COLOR_BACK_ORANGE` has exactly one user (`ui_settings.c:704`), so only the settings frame moves.

## Approach

One literal, corrected to the order the rest of the file uses:

    -#define COLOR_BACK_ORANGE 0xFFFF8844u // Orange (#FF8844) — back button bg (settings-modal spec)
    +#define COLOR_BACK_ORANGE 0xFF4488FFu // Orange (#FF8844) — back button bg (settings-modal spec)

The value is not inferred — `COLOR_STAKE_ORANGE` already spells the same target colour `#FF8844`, and
the fix copies that spelling.

**The class fix ships with it, because the defect is decidable from the file alone.**
`tests/unit/check_color_constants.sh` decodes every `COLOR_*` define that documents a `#RRGGBB` in its
comment and fails when the two disagree. It needs neither the emulator nor the Balatro reference, so it
belongs in the seconds-scale lane — wired as `check-color-constants` into `tests/unit/Makefile`'s `run:`
and `.PHONY`, alongside the other repo-hygiene guards.

A sweep of `main`'s tip over 54 colour-word constants flags 17 that disagree with their prose. Most are
hue-band judgement calls (`COLOR_STAKE_PURPLE` at exactly 300°, "slate teal" at 196°) and are
*candidates*, not findings — deciding those needs the reference to say whether the prose or the value is
wrong. That is #1635's remaining work; this record only claims the one defect provable from the file.

## Verification

- The guard bites on the real defect, proven against the pre-#1687 file taken out of git rather than a
  fixture: `git show <base>:src/colors.h > <local>/tmp/prefix-src/colors.h` then
  `bash tests/unit/check_color_constants.sh <local>/tmp/prefix-src` names `COLOR_BACK_ORANGE`, prints both
  hexes, and exits 1 — while the same command on this tree reports
  `15 documented colour(s), each decodes to the hex it claims` and exits 0. A guard seen only passing is
  not evidence.
- `--selftest` drives four cases, and its first run **caught the guard itself**: the decode consumed ten
  hex digits where the literal has eight, so every line failed to match and the guard passed on nothing
  while claiming success. A second self-caught bug followed — a greedy match took the *last* `0x…` in the
  line, which for `COLOR_FELT_STANDARD` is the old value quoted in its own comment — so the value is now
  matched anchored after the define name. Both are recorded in the script's header, because a guard that
  passes on nothing is indistinguishable from a passing guard.
- `make -C tests/unit run` — `All suites passed`, including
  `check-color-constants: 15 documented colour(s)` and its selftest, with
  `check-test-targets: OK — 82 suites, every one wired`.
- **Golden, with the control arm that attributes it.** Written first as a mismatch, then attributed and
  re-recorded:
  - clean `main`'s tip, same runtime: **0 px over tolerance inside the Back-button rect** (x160..320,
    y200..228) and 14 px elsewhere — i.e. the committed anchor already matched main there, and the 14 is
    the same sub-tolerance baseline present on every build.
  - this branch: **1971 px over inside that rect**, 13 px elsewhere. The delta is the button and nothing
    else, and the two arms agree on the baseline.
  - after re-record: `GOLDEN PASS [settings]` with `pixels_over_tolerance: 0`, `max_channel_diff_any_pixel: 0`
    — a byte-exact reproduction, which is the strongest form this gate offers.
  - `--screens "settings:6"` re-recorded **only** the three settings files (`settings_frame_120.raw`,
    `.png`, `golden.json`); `git status` confirmed no other screen moved, and `golden distinctness OK:
    10 screens, 10 distinct frames` still holds. The record's `game_build` advanced to main's tip
    (`v0.14.2-1072-g965250bb`), which is reachable from the integration line.
  - One measurement trap worth recording: the first bbox read said the diff spanned x180..429 y3..222,
    far wider than the button. It was right — it is the union of the button and the 14 px baseline — and
    the *cell map* that appeared to contradict it was the misleading one, because it floored each count
    to hundreds and so rendered "fewer than 100 px" identically to "none". Counts, not digits.

## Follow-ups

- #1635 stays open for the rest of `docs/audit/WIDGETS-1635.md` §4 — the colour-word candidates above
  need the reference to decide prose-vs-value, which this guard deliberately does not attempt.
- The guard judges only constants that *document* a hex. A constant whose comment names a colour without
  a hex (`// Green`) is unchecked by construction, and that is the larger half of the 17 — so this guard
  closes the transposition class, not the naming class.
