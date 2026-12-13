---
type: doc
status: done
area: build
tags: [jev, typesafe, classification, ocr, pipeline]
---

# JEV Integration for PSP-latro

**Reference** — the JEV classification toolkit: scripts, setup, primitives, patterns, costs.

**TL;DR:** TypeSafe JEV model for classification tasks. Fast (70ms), cheap ($0.00002/call), no hallucinations.

## Overview

JEV = TypeSafe's System One model. Returns typed decisions (Choice, Score, Noul) instead of text. Used for classification, routing, and scoring tasks.

**Constraint:** JEV is text-only. No image support. Use OCR for image text extraction.

## Architecture

```
Input → JEV (classify, 70ms) → Code (route) → LLM (only if needed)
         $0.00002                FREE              $0.01-0.10
```

## Scripts

### 1. Crash Log Classifier

**File:** `scripts/jev-classify-crash.py`

**Purpose:** Classify crash logs by type and severity.

**Usage:**
```bash
python scripts/jev-classify-crash.py [--json]
```

**Example:**
```bash
cat crash.log | python scripts/jev-classify-crash.py
```

**Output:**
```json
{
  "crash_type": {"choice": "memory", "confidence": 0.89},
  "severity": {"score": 3.38, "confidence": 0.61},
  "is_reproducible": {"noul": 0.37}
}
```

### 2. Error Classifier

**File:** `scripts/jev-classify-errors.py`

**Purpose:** Classify error messages by category.

**Usage:**
```bash
python scripts/jev-classify-errors.py [--json] [--verbose]
```

**Example:**
```bash
cat error.log | python scripts/jev-classify-errors.py
```

**Output:**
```json
{
  "error_category": {"choice": "memory", "confidence": 0.85},
  "severity": {"score": 2.5, "confidence": 0.7},
  "action": {"choice": "investigate", "confidence": 0.8}
}
```

### 3. Test Failure Triage

**File:** `scripts/jev-triage-tests.py`

**Purpose:** Triage test failures by type and action.

**Usage:**
```bash
python scripts/jev-triage-tests.py [--json]
```

**Example:**
```bash
cat test_output.log | python scripts/jev-triage-tests.py
```

**Output:**
```json
{
  "failure_type": {"choice": "assertion_fail", "confidence": 0.9},
  "is_flaky": {"noul": 0.2},
  "action": {"choice": "investigate", "confidence": 0.85}
}
```

### 4. Image Classifier

**File:** `scripts/jev-classify-image.py`

**Purpose:** Classify game screenshots and sprites by filename metadata.

**Usage:**
```bash
python scripts/jev-classify-image.py <image> [--mode screenshot|sprite|compare] [--golden <ref>]
```

**Modes:**
- `screenshot` (default): Classify game screen type
- `sprite`: Classify sprite type and condition
- `compare`: Compare against golden reference

**Example:**
```bash
python scripts/jev-classify-image.py tests/integration/golden/ingame_frame_120.png
```

**Output:**
```json
{
  "screen_type": {"choice": "in_game", "confidence": 0.71},
  "visual_quality": {"score": 1.8, "confidence": 0.56},
  "has_issues": {"noul": 0.44},
  "issue_type": {"choice": "none", "confidence": 0.91}
}
```

**Note:** JEV is text-only. Classification is based on filename metadata, not image pixels.

### 5. Parity Checker (Lua ref vs C port)

**File:** `scripts/jev-parity-check.py`

**Purpose:** Check whether a C function preserves the observable behaviour of
its Lua reference counterpart. JEV triages, it does not diff — flagged pairs
go to LLM/human review.

**Usage:**
```bash
python scripts/jev-parity-check.py --pair juice [--json] [--dry-run]
python scripts/jev-parity-check.py --lua <FILE:START-END> --c <FILE:START-END>
```

**Questions per pair:** `behaviour_match` (Noul), `divergence` (Choice:
match, structural-rewrite, wrong-constant, wrong-order, missing-feature,
extra-behaviour), `severity` (Score).

**Gate (calibrated):** FLAG on `missing_feature`/`wrong_order`/`wrong_constant`
or severity ≥ 3.0; PASS only on `match` with severity < 1.0 (near-unreachable
by design — JEV routes, never clears); else REVIEW.

**Sweep mode:** `python scripts/jev-parity-check.py --all` runs all 15
registered pairs unattended (~2 min, ~$0.0003) and writes a severity-ordered
triage report to `reports/jev-parity/` (gitignored, regenerable). Extra pairs
via `--pairs file.json`; `--file-issues` files FLAG issues with dupe-check
(default off — machine verdicts need human review first; all sweep FLAGs to
date already had hand-filed issues). First full sweep: 5 FLAG / 10 REVIEW,
consistent with the calibrated hand runs.

**Rules:** one function pair per call (inputs over ~150 lines truncate with a
warning); ask about behaviour, never textual similarity; skip
Lua-runtime-hosted code (coroutines, metatables, `loadstring`) — hosted, not
ported. Four-pair calibration below replaced the original thresholds
(first pilot run returned FLAG under the old gate).

**Calibration result (4 pairs):** the cross-language match-Noul saturates low
for every pair (0.05–0.23, including formula-identical `juice-math`), across
three question phrasings — it carries no PASS signal and JEV reads negations
literally, so keep questions positively framed. What works: the divergence
Choice (right category 4/4) and severity ordering (known approximation
`dissolve-kick` scored highest at 1.9). Gate logic encodes this: JEV routes
(which pairs deserve review, in severity order) — it never clears. Verdicts
stay with LLM/human review.

| Pair | Match | Divergence | Severity | Gate |
|---|---|---|---|---|
| `juice` | 0.08 | structural-rewrite (50%) | 1.3 | REVIEW* |
| `juice-math` | 0.23 | structural-rewrite (66%) | 1.7 | REVIEW |
| `rental` | 0.23 | structural-rewrite (48%) | 1.5 | REVIEW |
| `dissolve-kick` | 0.05 | structural-rewrite (58%) | 1.9 | REVIEW |
| `shake` (broad) | 0.08 | missing-feature (40%) | 2.1 | FLAG† |
| `shake` (narrow) | 0.06 | missing-feature (93%) | 1.6 | FLAG‡ |
| `stay-flipped` | 0.15 | structural-rewrite (29%) | 2.7 | REVIEW§ |

*Manual review confirmed two genuine caveats (frame-counted vs wall-clock
time; completion snap vs ease-back) — the router aimed correctly.
†Mis-scoped pair: Lua chunk included cursor/rumble handling that lives
outside `shake_math.c` by design. Lesson: scope pairs to one responsibility.
‡Correct call: C comments admit the cursor-follow term is dropped (no pointer
on PSP). 93% confidence on a documented-as-deliberate omission.
§Manual review confirmed the rest matches and surfaced one real question:
Wheel roll uses shared `game_util_rand`, Lua uses dedicated `pseudoseed('wheel')`
stream — seed-determinism impact needs a verdict (see RNG stream split, #853).
Filed as #1786.
| `undiscovered-wobble` | 0.08 | wrong-constant (35%) | 1.9 | FLAG† |
| `flip-kick` | 0.06 | structural-rewrite (60%) | 2.9 | REVIEW‡ |

†Likely false positive on the label (constants identical on both sides), but
review confirmed time-base and reduced-motion handling in 2 minutes — true
positive on attention. Filed as #1787 (verification, probably closable).
‡Justified: C reveals instantly under reduced_motion where the reference
pinches, and `wheel_flipped` clearing is unverified on the C side. Highest
REVIEW in the queue; stays open for human eyes, no issue filed (not a FLAG).
| `flip-func` | 0.09 | structural-rewrite (54%) | 2.6 | REVIEW§ |
| `dissolve-func` | 0.09 | structural-rewrite (61%) | 1.9 | REVIEW |

§Concrete question, not just a feeling: Lua swaps the face at true zero width
(`VT.w<=0`, pure pinch, no rotation); C swaps `facing` at t=0.5 while adding a
full 2π spin (`draw->angle = 2π·t`, composed directly at
`src/draw_gameplay.c:63`) with scale bottoming at 0.15, never 0. Spin-pinch
hybrid vs pure pinch — intent or drift? No issue filed (REVIEW, not FLAG).
| `shatter-kick` | 0.08 | missing-feature (44%) | 2.5 | FLAG* |
| `explode-rot` | 0.24 | structural-rewrite (24%) | 1.6 | REVIEW |

*Confirmed by hand: Lua `Card:shatter` kicks `juice_up()`; the C caller
(`src/events_score.c:1272`) substitutes a vibration kick, documented in-comment
as port-equivalent. Filed as #1788 (record deviation or restore the kick).
| `rng-streams` | 0.06 | structural-rewrite (50%) | 3.2 | FLAG* |

*Highest severity in the queue. Lands on open #1786 rather than a new issue:
Lua per-key hashed streams vs port's two shared streams — commented the
verdict there with a concrete proposal (seeded-run determinism test with a
Wheel game as decider). No duplicate filed.
| `joker-usage` | 0.05 | missing-feature (72%) | 2.2 | FLAG* |

*Highest-confidence FLAG yet. Human review part-overturned it: wins/losses
are covered by sibling recorders (`stats_record_joker_win`, sticker tally).
Filed as #1790 narrowed to the two residuals: missing `order` field for
collection display, and deferred-save crash window.
| `explode-setup` | 0.07 | wrong-constant (53%) | 2.2 | FLAG* |

*Confirmed: fixed 78-frame duration vs `1.3·fac·sqrt(GAMESPEED)` — diverges at
non-1x speeds. Filed as #1791, including the follow-up sweep (which other timed
events should scale with game speed?).

### 6. OCR + JEV Pipeline

**File:** `scripts/jev-ocr-classify.py`

**Purpose:** Extract text from images with Tesseract OCR, then classify with JEV.

**Usage:**
```bash
python scripts/jev-ocr-classify.py <image> [--ocr-only] [--extract-numbers]
```

**Modes:**
- Default: OCR + JEV classification
- `--ocr-only`: Only extract text, skip JEV
- `--extract-numbers`: Extract numeric values from text

**Example:**
```bash
python scripts/jev-ocr-classify.py tests/integration/golden/settings_frame_120.png
```

**Output:**
```
OCR: tests/integration/golden/settings_frame_120.png...
Classifying with JEV...

=== OCR Output ===

Game_ Video Graphics Audio
...

=== JEV Classification ===

content_type: ui_text (confidence: 96%)
has_numbers: NO (24%)
has_errors: NO (7%)
language: english (confidence: 45%)
urgency: 0.6 (confidence: 51%)
```

**OCR Quality by Image Type:**

| Image Type | OCR Quality | JEV Accuracy |
|------------|-------------|--------------|
| Clear text (debug, errors) | ✅ Excellent | ✅ 99%+ |
| Settings screens | ⚠️ Partial | ✅ 96% |
| Game screenshots | ❌ Garbled | ⚠️ Low |
| Credits text | ✅ Good | ✅ 99% |

## Setup

### 1. Install Dependencies

```bash
# Python SDK
pip install typesafe-sdk requests

# OCR (optional)
brew install tesseract
```

### 2. Set API Key

```bash
export TYPESAFE_API_KEY="sk-..."
```

### 3. Test Connection

```bash
curl -X POST https://api.typesafe.ai/v1/systemone \
  -H "Authorization: Bearer $TYPESAFE_API_KEY" \
  -H "Content-Type: application/json" \
  -d '{
    "state": "test",
    "model": "jev-latest",
    "questions": {
      "is_test": {"type": "noul", "instructions": "This is a test"}
    }
  }'
```

## JEV Primitives

### Choice

Pick one option from a list (up to 255).

```python
Choice(
    instructions="What type of crash is this",
    criteria={
        "oom": "Out of memory",
        "segfault": "Segmentation fault",
        "assert": "Assertion failure",
    }
)
```

Returns: `choice`, `probabilities`, `confidence`

### Score

Rate on a spectrum (2-10 levels).

```python
Score(
    instructions="How severe is this",
    criteria=["trivial", "minor", "major", "critical"]
)
```

Returns: `score` (can be between levels), `probabilities`, `confidence`

### Noul

Yes/no as probability (0-1).

```python
Noul(instructions="This crash is reproducible")
```

Returns: `noul` (0.0 = no, 1.0 = yes)

## Patterns

### Pattern 1: Speculative Fan-out

Ask everything at once. 10th question costs tokens but almost no time.

```python
response = client.system_one(
    state=crash_log,
    questions={
        "crash_type": Choice(...),
        "severity": Score(...),
        "is_reproducible": Noul(...),
    }
)
```

### Pattern 2: Confidence-Gated Routing

Different thresholds per action.

```python
if response.answers["severity"].score > 3:
    escalate_to_human(crash)
elif response.answers["is_reproducible"].noul > 0.7:
    auto_fix(crash)
else:
    log_and_continue(crash)
```

### Pattern 3: The Cascade

JEV routes, code handles simple, LLM handles hard.

```python
def triage(task):
    classification = classify_with_jev(task)
    
    if classification["can_jev"]:
        return handle_with_jev(task)
    else:
        return handle_with_llm(task)
```

## Failure Modes

| Failure | Cause | Fix |
|---------|-------|-----|
| Reads literally | Negations land at face value | Write exactly what you mean |
| Bad at counting | Error grows with count | Iterate in code, one Noul per item |
| Dates are text | Not ordered quantities | Use Choice over enumerated dates |
| Context rot | Accuracy falls with irrelevant state | Retrieve and filter first |
| No generation | Cannot write text/code | Use regex/LLM for extraction |

## Cost

| Token Type | Cost |
|------------|------|
| Input | $0.042 / MTok |
| Output | FREE |

**Typical costs:**

| Use Case | Calls/day | Cost/day |
|----------|-----------|----------|
| Crash triage | 10 | $0.0002 |
| Code review | 20 | $0.0008 |
| Issue prioritization | 50 | $0.0006 |
| **Total** | 80 | **$0.002** |

**Free until September 25, 2026.**

## See Also

- [[docs/classifier|Classifier]] — the crash/error/parity front door
- [[docs/crash-debugging|Crash Debugging]]
- [[HOME|Back to Home]]
