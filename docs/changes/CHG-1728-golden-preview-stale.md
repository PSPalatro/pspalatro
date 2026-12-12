---
type: change
status: active
area: project
tags: [chg, goldens, tests, gate]
created: 2026-09-21
---

# CHG-1728-golden-preview-stale

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Two of the ten goldens' human-viewable previews no longer showed the frame their `.raw` holds.
`tests/integration/golden/README.md` calls the `.png` the "human-viewable preview (for
art director / visual review)" — the only half of a golden a human can read without a decoder —
and nothing asserted it. `tests/unit/check_golden_fixtures.py` compared the record's `sha256`
with the `.raw`; `ppsspp_headless_smoke.sh` compares captures with the `.raw`. Neither reads the
preview, so a re-record that skipped the preview left a document that quietly misdescribed a
shipping frame, in the one review path it exists for. `make test` was green throughout.

Measured by decoding each preview and comparing RGB with its committed `.raw` (480x272 RGBA,
522240 bytes — RGB only: the dump's alpha is 0 where the preview's is 255):

| preview | differing RGB pixels | dates to |
|---|---|---|
| `blinds_frame_120.png` | 194 | the `.raw` as of `269d4a30` |
| `shop_frame_120.png` | 484 | the `.raw` as of `32150e5b` |
| the other eight | 0 | — |

The dates are measured, not inferred. Each preview was compared against
`git show <sha>:tests/integration/golden/<screen>_frame_120.raw` for every revision of that file
and matches exactly one of them at 0 differing pixels — the commit where the `.png` was last
written:

- `blinds`: the preview is `269d4a30`'s frame; the `.raw` moved once after it — `cf6af2dc`
  (#1646, "move chip target right") rewrote `blinds_frame_120.raw` and `golden.json` without
  the `.png`. (For contrast, the next-older revision, `e587d20b`, differs by 381 pixels and
  `518135a9` by 21,682: the match on `269d4a30` is exact, not approximate.)
- `shop`: the preview is `32150e5b`'s frame (#1679); `d069af97` (the #1673 shop-button widening,
  whose `.raw` re-record is in the tree) did not update the preview. `e587d20b` differs by 2,032.

The writer is also best-effort by construction, which is one way this happens:
`ppsspp_headless_smoke.sh`'s preview snippet is a PIL block wrapped in `|| true` that exits 0 on
`ImportError`, so a re-record in a checkout without Pillow rewrites the `.raw` and silently leaves
the old preview behind.

This is the same class as the record-vs-`.raw` split #1719 fixed (`d38c36db`), one artifact over:
there the record disagreed with the `.raw`, here the preview does. It was found in that session
and filed separately because nothing gated it.

## Approach

**Fix the data with the encoder that already exists, then gate the property that drifted.**

1. Regenerate the two previews from their committed `.raw` with the harness's own encoder — the
   `--update-golden` path in `tests/integration/ppsspp_headless_smoke.sh`:
   `Image.frombytes("RGBA", (480, 272), raw).convert("RGB").save(png)`. No second PNG writer is
   introduced, and no runtime is needed: the `.raw` is the truth and the preview is derived from
   it. A re-record (`make golden-update …`) would also fix it, but it needs a runtime and rewrites
   frames that are not in question.
2. Add the missing assertion as check 7 of `tests/unit/check_golden_fixtures.py`: every preview
   must decode to its `.raw`. It is a gate, not a report (unlike the #1600 drift report) because
   nothing about it needs a runtime.

Two design decisions inside check 7:

- **RGB, never RGBA.** An RGBA equality would fail on all ten previews by construction and be
  turned off. Alpha carries no information about the frame.
- **No Pillow.** The check decodes with `zlib` + `struct`. A gate that needs Pillow is a gate that
  reads "cannot judge" as "clean" on the machines that lack it, and the harness's writer already
  demonstrates how a missing Pillow is swallowed. The stdlib decoder agrees with Pillow
  pixel-for-pixel on all ten committed previews (measured), so the gate and the encoder are not
  two opinions.

The checker's synthetic fixture in `check_golden_fixtures_selftest.sh` now writes a preview beside
each frame with the same trap baked in — the frame's alpha 0, the preview's alpha 255, as the
harness writes them — so a checker that compared RGBA would fail the control arm instead of passing
a sound record.

## Tasks

- [x] Measure every preview against its `.raw` and date the two that drifted
- [x] Regenerate `blinds_frame_120.png` and `shop_frame_120.png` from the committed `.raw`
- [x] Add check 7 (preview decodes to `.raw`) to `check_golden_fixtures.py`
- [x] Extend the selftest with the preview arms and the alpha trap in the fixture
- [x] Document the gate and the runtime-free fix in `tests/integration/golden/README.md`
- [x] Land with the change record and its `INDEX.md` row

## Verification

Reproduce, before the fix — the checker run against a golden dir built from `HEAD`'s previews:

```
$ python3 tests/unit/check_golden_fixtures.py --record <dir>/golden.json --golden-dir <dir>
--- Checking each preview decodes to its .raw (#1728) ---
  FAIL blinds: preview blinds_frame_120.png decodes to 194 differing RGB pixel(s) of 130560 (worst channel diff 214) …
  FAIL shop: preview shop_frame_120.png decodes to 484 differing RGB pixel(s) of 130560 (worst channel diff 238) …
rc 1
```

Those are the card's numbers exactly, and the eight others print `0 differing RGB`.

After the fix, on this tree:

```
$ python3 tests/unit/check_golden_fixtures.py        # rc 0
--- Checking each preview decodes to its .raw (#1728) ---
  ok   blinds: preview decodes to its .raw (130560 pixels, 0 differing RGB)
  ok   cashout: …   ok   credits: …   ok   ingame: …   ok   menu: …
  ok   run_setup: … ok   runinfo: …   ok   settings: … ok   shop: …
  ok   title: …
```

- **The two regenerated previews are byte-identical to the encoder's output.** Re-encoding each
  `.raw` with the harness snippet and comparing with the committed file: `blinds` 46,474 B and
  `shop` 59,816 B, `bytes same` — and the other eight reproduce byte-for-byte too, so this tree's
  encoder reproduces the committed set rather than merely resembling it.
- **Teeth, one arm per failure mode** (throwaway golden dirs, the real fixtures untouched):
  a preview of another screen's frame → rc 1 naming 87,471 differing pixels; a missing preview →
  rc 1 `no preview at`; a truncated PNG → rc 1 `not a readable PNG`; a byte-corrupted PNG → rc 1
  (the CRC catches it); a valid 10x10 PNG → rc 1 `is 10x10, expected 480x272`; an interlaced PNG →
  rc 1 `interlaced PNG`; and an RGBA preview whose alpha is 255 against a frame whose alpha is 0 →
  rc 0, which is the trap passing.
- `bash tests/unit/check_golden_fixtures_selftest.sh` → `47 checks: 47 passed, 0 failed` (41
  before; the six new arms include the control-arm assertion that the preview line is printed at
  all, which is what makes an RGBA comparison impossible to land quietly).
- `make test` → rc 0, `All suites passed` (the log records the check running inside the suite).
- `git clang-format --diff --commit <base> -- tests/` → no change; `bash scripts/check-chg-record.sh`
  and `python3 scripts/check-doc-index.py` → pass.

## Context sync

- [x] No — the change repairs two committed fixtures and extends an existing runtime-free check; no
      path, ownership or architecture changes.

## Notes

- **What the gate does not claim.** It asserts `preview == .raw`, not `raw == the frame the build
  renders` — that is still `make golden-test`'s pixel verdict and needs a runtime. A golden that is
  consistently wrong passes here exactly as it passes a tolerance comparison, which is the same
  stated limit `check_golden_fixtures.py` already documents for its own checks.
- **Why not re-record the two screens.** The frames are not in question: the `.raw`s are the
  committed truth (and `check-golden-fixtures` proves they match their records). A re-record would
  relabel provenance for frames nobody showed were wrong, and needs a runtime.
- **The `.png` is not byte-reproducible across Pillow versions.** `scripts/golden-update.sh` keeps
  the committed preview when the frame is byte-identical for exactly that reason (measured there:
  68,465 → 69,207 bytes from a byte-identical `.raw`). That is why the gate compares pixels and not
  bytes, and why the eight untouched previews stay untouched here.
- **The two previews also changed size on disk** (`blinds` 46,473 → 46,474 B; `shop` 59,804 →
  59,816 B), which is the encoder's output for the correct pixels, not a different encoder: both
  files re-encode byte-identically from their `.raw` with the harness snippet.
- **Correction to the reported attribution.** The card and the issue as filed dated the blinds
  drift to two `.raw` re-records, naming `a3b940c8` (#1681) and `cf6af2dc` (#1646). Measured on
  this tree, `cf6af2dc` is the only commit that moved that `.raw`: `a3b940c8` changed
  `src/screen/blinds.c` alone, and `git rev-parse a3b940c8:tests/integration/golden/blinds_frame_120.raw
  a3b940c8^:tests/integration/golden/blinds_frame_120.raw` prints one blob twice (`d0ba2b3a05`) —
  it re-recorded no golden, so it cannot have skipped a preview. The preview's date (`269d4a30`)
  and its 194 differing pixels are unaffected; only the count of intervening re-records was wrong.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
