---
type: doc
status: done
area: build
tags: [classifier, laya, jev, crash-triage, error-classification, parity-check, psp-dev]
---

# Unified Classifier for PSP Development

**Current** — crash triage and error-classification CLI (`scripts/classifier.py`).

**TL;DR:** `scripts/classifier.py` — single CLI + Python API for crash triage, error classification, test failure analysis, parity checking, and OCR text classification. Two backends: **Laya** (local, free, ~200ms) and **JEV** (API, calibrated, 70ms). Auto-fallback between them.

## Quick Start

### CLI
```bash
# Crash triage
python scripts/classifier.py --backend auto --type crash "Segfault at 0x08804000 in draw_gameplay.c:849" --json

# Build error classification
python scripts/classifier.py --backend laya --type error "undefined reference to 'gfx_draw_rect'" --json

# Test failure triage
python scripts/classifier.py --backend jev --type test "FAIL test_shuffle: assertion failed" --json

# Parity check (Lua ref vs C port)
python scripts/classifier.py --backend auto --type parity lua_ref.lua c_port.c --json

# OCR text from screenshot
python scripts/classifier.py --backend laya --type image "SCORE: 12345\nGAME OVER" --json
```

### Python API
```python
from scripts.classifier import Classifier

clf = Classifier(backend="auto")  # tries Laya, falls back to JEV

# Crash triage
result = clf.classify_crash("Segfault at 0x08804000 in draw_gameplay.c:849")
# {'crash_type': 'segfault', 'severity': 'critical', 'is_reproducible': False, 'root_cause_domain': 'memory'}

# Build error
result = clf.classify_error("undefined reference to 'gfx_draw_rect'")
# {'error_category': 'linking', 'severity': 'major', 'action': 'fix_now'}

# Test failure
result = clf.classify_test_failure("FAIL test_shuffle: assertion failed")
# {'failure_type': 'assertion_fail', 'is_flaky': False, 'action': 'fix_now'}

# Parity check (Lua ref vs C port)
lua = "function Card:juice_up(s) Moveable.juice_up(self, s*0.4) end"
c = "void event_add_juice(DrawObject* d, float a) { d->juice_scale = 1-0.6*a; }"
result = clf.classify_parity(lua_code, c_code)
# {'match': False, 'divergence': 'wrong_constant', 'severity': 'breaking'}

# OCR text from screenshot
result = clf.classify_image_text("SCORE: 12345\nGAME OVER", "screenshot.png")
# {'content_type': 'score', 'has_numbers': True, 'has_errors': False, 'language': 'english', 'urgency': 'high_priority'}
```

## Backends

| Backend | Latency | Cost | Zero-shot | Best for |
|---------|---------|------|-----------|----------|
| **Laya** | ~200ms | Free (local) | ~0.35 | Crash triage, error classification, offline/air-gapped |
| **JEV** | 70ms | $0.00002/call (free until Sep 2026) | High | Parity checks, complex reasoning, calibrated severity |

**Auto mode** (default): tries Laya first, falls back to JEV on failure.

## Schemas

| Type | Fields | Use case |
|------|--------|----------|
| **crash** | crash_type, severity, is_reproducible, root_cause_domain | Crash logs, segfaults, asserts |
| **error** | error_category, severity, action | Build errors, linker errors, runtime errors |
| **test** | failure_type, is_flaky, action | Test failures, CI failures |
| **parity** | match, divergence, severity | Lua ref vs C port comparison |
| **image** | content_type, has_numbers, has_errors, language, urgency | OCR text from screenshots |

## CLI Reference

```bash
python scripts/classifier.py --backend {auto,laya,jev} --type {crash,error,test,parity,image} INPUT [--json]
```

| Flag | Values | Default |
|------|--------|---------|
| `--backend` | auto, laya, jev | auto |
| `--type` | crash, error, test, parity, image | required |
| `--json` | flag | false |
| `--file` | flag (read from file) | false |

**Parity mode:** expects two inputs (Lua ref, C port) or file paths.
**Image mode:** expects OCR text string or file path.

## Integration with PSP Development

### Crash Triage (PPSSPP)
```bash
# From PPSSPP crash log
python scripts/classifier.py --type crash "$(cat crash.log)" --json
# → {crash_type, severity, is_reproducible, root_cause_domain}
```

### Build Error Classification
```bash
# From make output
make 2>&1 | python scripts/classifier.py --type error - --json
# → {error_category, severity, action}
```

### CI Test Failure Triage
```bash
# In CI pipeline
python scripts/classifier.py --type test "$(cat test_output.log)" --json
# → {failure_type, is_flaky, action}
```

### Parity Checking (Lua → C)
```bash
# Compare Lua ref implementation with C port
python scripts/classifier.py --type parity lua_ref.lua c_port.c --json
# → {match, divergence, severity}
```

### Visual Regression (OCR + classify)
```bash
# OCR screenshot → classify
ocr_text=$(tesseract screenshot.png stdout)
python scripts/classifier.py --type image "$ocr_text" --json
# → {content_type, has_numbers, has_errors, urgency}
```

## Python API

```python
from scripts.classifier import Classifier, ClassificationResult

clf = Classifier(backend="auto")  # or "laya", "jev"

# Single classification
result = clf.classify_crash("Segfault at 0x08804000")
if result.success:
    print(result.data)  # dict
    print(result["severity"])  # direct access

# File-based
result = clf.classify_crash_file("crash.log")
result = clf.classify_error_file("build.log")

# Check result
if result.success:
    print(f"[{result.backend}] {result.data}")
else:
    print(f"FAILED: {result.error}")
```

### ClassificationResult
```python
@dataclass
class ClassificationResult:
    backend: str          # "laya" or "jev"
    success: bool
    data: dict            # classification fields
    error: Optional[str]  # error message if failed

    def __getitem__(self, key): return self.data[key]
    def get(self, key, default=None): return self.data.get(key, default)
```

## Backend Configuration

### Laya (Local)
```bash
pip install laya
# Model auto-downloads from Hugging Face (~250MB, cached in ~/.cache/huggingface)
```

### JEV (API)
```bash
export TYPESAFE_API_KEY="sk-..."
# Free until Sep 2026, then ~$0.002/day
```

### Auto Mode
```python
clf = Classifier(backend="auto")  # tries Laya → falls back to JEV
```

## PSP Development Workflows

### 1. Crash Triage in PPSSPP
```bash
# Hook into PPSSPP crash handler
ppsspp_crash_handler() {
    python scripts/classifier.py --type crash "$1" --json \
        | jq -r '.data | "\(.crash_type) \(.severity) \(.root_cause_domain)"'
}
```

### 2. Build Pipeline
```yaml
# .github/workflows/build.yml
- name: Classify build failures
  if: failure()
  run: |
    make 2>&1 | python scripts/classifier.py --type error - --json \
      | jq -r '.data.action' | xargs -I {} echo "::error::Build failed: {}"
```

### 3. Parity Check in PR
```bash
# PR checks: compare changed Lua refs with C ports
for f in changed_lua_files; do
    c_file=$(lua_to_c_port "$f")
    python scripts/classifier.py --type parity "$f" "$c_file" --json
done
```

### 4. Visual Regression
```bash
# Capture frame → OCR → classify
python scripts/frame-log-summary.py --golden-diff
for png in diff_frames; do
    text=$(tesseract "$png" stdout)
    python scripts/classifier.py --type image "$text" --json
done
```

## Agent Awareness

**Yes, agents should know about this tool.** Add to agent instructions:

```
## Classification Tool (scripts/classifier.py)

Available backends: Laya (local), JEV (API). Use `Classifier(backend="auto")`.

### When to use:
- Crash logs → classify_crash()
- Build errors → classify_error()
- Test failures → classify_test_failure()
- Lua ↔ C parity → classify_parity()
- OCR text → classify_image_text()

### Backend choice:
- "laya" or "auto" for local/offline (crash triage, errors)
- "jev" for parity checks, complex reasoning, calibrated severity

### Result format:
ClassificationResult with .backend, .success, .data (dict), .error
```

### Example agent task:
> "Classify the crash in crash.log and create a GitHub issue with the severity and root cause domain."

## Limitations

- **Laya zero-shot** ~0.35 accuracy — fine-tune for production use
- **JEV free tier** ends Sep 2026 (~$0.002/day after)
- **Parity schema** simplified (match/divergence/severity) — complex diffs need LLM
- **Laya temperature warning** — some outputs may be uncalibrated

## See Also

- [[docs/jev-integration|JEV Integration Guide]]
- [[docs/design/component-library|Component Library]] — the UI reference this replaced
- [[scripts/jev-parity-check.py|Parity Checker]]
- [[scripts/jev-ocr-classify.py|OCR + JEV Pipeline]]