#!/usr/bin/env python3
"""Unified classifier for PSP development — supports JEV (API) and Laya (local).

Usage:
    from scripts.classifier import Classifier
    clf = Classifier(backend="laya")  # or "jev"
    result = clf.classify_crash(crash_log)
    result = clf.classify_error(build_error)
    result = clf.classify_test_failure(test_output)
    result = clf.classify_parity(lua_code, c_code)
    result = clf.classify_image_text(ocr_text, filename)
"""
from __future__ import annotations
import json
import os
import sys
from abc import ABC, abstractmethod
from dataclasses import dataclass
from typing import Any, Optional

# JEV imports
try:
    import requests
except ImportError:
    requests = None

# Laya imports
try:
    from laya import Router
    LAYA_AVAILABLE = True
except ImportError:
    LAYA_AVAILABLE = False
    Router = None

# ──────────────────────────────────────────────────────────────────────
# Schemas (JSON Schema format for Laya, dict format for JEV)
# ──────────────────────────────────────────────────────────────────────

CRASH_SCHEMA = {
    "type": "object",
    "properties": {
        "crash_type": {
            "type": "string",
            "enum": ["oom", "segfault", "assert", "graphics", "input", "audio", "unknown"]
        },
        "severity": {
            "type": "string",
            "enum": ["trivial", "minor", "major", "critical", "blocker"]
        },
        "is_reproducible": {"type": "boolean"},
        "root_cause_domain": {
            "type": "string",
            "enum": ["memory", "rendering", "input", "audio", "game_logic", "ui", "save_system", "build_system"]
        }
    }
}

ERROR_SCHEMA = {
    "type": "object",
    "properties": {
        "error_category": {
            "type": "string",
            "enum": ["memory", "compilation", "linking", "runtime", "asset", "logic", "unknown"]
        },
        "severity": {
            "type": "string",
            "enum": ["trivial", "minor", "major", "critical"]
        },
        "action": {
            "type": "string",
            "enum": ["fix_now", "investigate", "defer", "ignore", "workaround"]
        }
    }
}

TEST_FAILURE_SCHEMA = {
    "type": "object",
    "properties": {
        "failure_type": {
            "type": "string",
            "enum": ["assertion_fail", "timeout", "crash", "wrong_output", "flaky", "setup", "environment"]
        },
        "is_flaky": {"type": "boolean"},
        "action": {
            "type": "string",
            "enum": ["fix_now", "investigate", "retry", "fix_test", "infra"]
        }
    }
}

PARITY_SCHEMA = {
    "type": "object",
    "properties": {
        "match": {"type": "boolean"},
        "divergence": {
            "type": "string",
            "enum": ["match", "structural_rewrite", "wrong_constant", "wrong_order", "missing_feature", "extra_behaviour"]
        },
        "severity": {
            "type": "string",
            "enum": ["identical", "cosmetic", "noticeable", "gameplay_affecting", "breaking"]
        }
    }
}

IMAGE_TEXT_SCHEMA = {
    "type": "object",
    "properties": {
        "content_type": {
            "type": "string",
            "enum": ["score", "ui_text", "debug", "code", "dialog", "unknown"]
        },
        "has_numbers": {"type": "boolean"},
        "has_errors": {"type": "boolean"},
        "language": {
            "type": "string",
            "enum": ["english", "code", "mixed"]
        },
        "urgency": {
            "type": "string",
            "enum": ["informational", "low_priority", "medium_priority", "high_priority", "critical"]
        }
    }
}

# ──────────────────────────────────────────────────────────────────────
# Backend implementations
# ──────────────────────────────────────────────────────────────────────

class Backend(ABC):
    @abstractmethod
    def classify(self, state: str, schema: dict) -> dict:
        pass

    @abstractmethod
    def name(self) -> str:
        pass


class JEVBackend(Backend):
    def __init__(self):
        if requests is None:
            raise RuntimeError("requests not installed")
        self.api_key = os.environ.get("TYPESAFE_API_KEY")
        if not self.api_key:
            raise RuntimeError("TYPESAFE_API_KEY not set")

    def name(self) -> str:
        return "jev"

    def classify(self, state: str, schema: dict) -> dict:
        # Convert JSON Schema to JEV question format
        questions = self._schema_to_jev(schema)
        response = requests.post(
            "https://api.typesafe.ai/v1/systemone",
            headers={
                "Authorization": f"Bearer {self.api_key}",
                "Content-Type": "application/json",
            },
            json={"state": state, "model": "jev-latest", "questions": questions},
            timeout=30,
        )
        response.raise_for_status()
        return self._jev_to_dict(response.json()["answers"])

    def _schema_to_jev(self, schema: dict) -> dict:
        questions = {}
        for name, prop in schema["properties"].items():
            if prop["type"] == "boolean":
                questions[name] = {"type": "noul", "instructions": f"Is {name} true?"}
            elif prop["type"] == "string" and "enum" in prop:
                criteria = {v: v.replace("_", " ").title() for v in prop["enum"]}
                questions[name] = {"type": "choice", "instructions": f"What is {name}?", "criteria": criteria}
            elif prop["type"] == "integer":
                questions[name] = {"type": "score", "instructions": f"Rate {name}", "criteria": prop["enum"]}
        return questions

    def _jev_to_dict(self, answers: dict) -> dict:
        result = {}
        for k, v in answers.items():
            if v["type"] == "noul":
                result[k] = v["noul"] > 0.5
            elif v["type"] == "choice":
                result[k] = v["choice"]
            elif v["type"] == "score":
                result[k] = v["score"]
            else:
                result[k] = v
        return result


class LayaBackend(Backend):
    def __init__(self):
        if not LAYA_AVAILABLE:
            raise RuntimeError("laya not installed (pip install laya)")
        self.router = Router(preload=True)

    def name(self) -> str:
        return "laya"

    def classify(self, state: str, schema: dict) -> dict:
        # Laya uses JSON Schema directly
        return self.router.decide(state, schema=schema)


# ──────────────────────────────────────────────────────────────────────
# Public API
# ──────────────────────────────────────────────────────────────────────

@dataclass
class ClassificationResult:
    backend: str
    success: bool
    data: dict
    error: Optional[str] = None

    def __getitem__(self, key):
        return self.data[key]

    def get(self, key, default=None):
        return self.data.get(key, default)


class Classifier:
    """Unified classifier for PSP development tasks."""

    def __init__(self, backend: str = "auto", fallback: bool = True):
        """
        Args:
            backend: "laya", "jev", or "auto" (tries laya first, falls back to jev)
            fallback: if True and preferred backend fails, try the other
        """
        self.backends = []
        self.fallback = fallback

        if backend in ("laya", "auto"):
            if LAYA_AVAILABLE:
                try:
                    self.backends.append(LayaBackend())
                except Exception as e:
                    if backend == "laya":
                        raise
        if backend in ("jev", "auto"):
            if requests and os.environ.get("TYPESAFE_API_KEY"):
                try:
                    self.backends.append(JEVBackend())
                except Exception as e:
                    if backend == "jev":
                        raise

        if not self.backends:
            raise RuntimeError("No backends available. Install laya or set TYPESAFE_API_KEY.")

    def _classify(self, state: str, schema: dict) -> ClassificationResult:
        last_error = None
        for backend in self.backends:
            try:
                data = backend.classify(state, schema)
                return ClassificationResult(backend=backend.name(), success=True, data=data)
            except Exception as e:
                last_error = e
                if not self.fallback:
                    break
                continue
        return ClassificationResult(backend="none", success=False, data={}, error=str(last_error))

    # ── Convenience methods ──

    def classify_crash(self, crash_log: str) -> ClassificationResult:
        return self._classify(crash_log, CRASH_SCHEMA)

    def classify_error(self, error_text: str) -> ClassificationResult:
        return self._classify(error_text, ERROR_SCHEMA)

    def classify_test_failure(self, test_output: str) -> ClassificationResult:
        return self._classify(test_output, TEST_FAILURE_SCHEMA)

    def classify_parity(self, lua_code: str, c_code: str) -> ClassificationResult:
        state = f"LUA REFERENCE:\n{lua_code}\n\nC PORT:\n{c_code}"
        return self._classify(state, PARITY_SCHEMA)

    def classify_image_text(self, ocr_text: str, filename: str = "") -> ClassificationResult:
        state = f"Filename: {filename}\nOCR Text:\n{ocr_text}"
        return self._classify(state, IMAGE_TEXT_SCHEMA)

    def classify_crash_file(self, path: str) -> ClassificationResult:
        with open(path) as f:
            return self.classify_crash(f.read())

    def classify_error_file(self, path: str) -> ClassificationResult:
        with open(path) as f:
            return self.classify_error(f.read())


# ──────────────────────────────────────────────────────────────────────
# CLI
# ──────────────────────────────────────────────────────────────────────

def main():
    import argparse
    parser = argparse.ArgumentParser(description="Classify PSP development artifacts")
    parser.add_argument("--backend", choices=["auto", "laya", "jev"], default="auto")
    parser.add_argument("--type", choices=["crash", "error", "test", "parity", "image"], required=True)
    parser.add_argument("input", nargs="+", help="Input file(s) or text")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    clf = Classifier(backend=args.backend)

    results = []
    for inp in args.input:
        if args.type == "crash":
            r = clf.classify_crash_file(inp) if os.path.exists(inp) else clf.classify_crash(inp)
        elif args.type == "error":
            r = clf.classify_error_file(inp) if os.path.exists(inp) else clf.classify_error(inp)
        elif args.type == "test":
            r = clf.classify_test_failure(inp)
        elif args.type == "parity":
            # Expect two files: lua_ref.c c_port.c
            if len(args.input) == 2 and all(os.path.exists(p) for p in args.input):
                with open(args.input[0]) as f: lua = f.read()
                with open(args.input[1]) as f: c = f.read()
                r = clf.classify_parity(lua, c)
            else:
                r = clf.classify_parity(args.input[0], args.input[1])
        elif args.type == "image":
            r = clf.classify_image_text(args.input[0])
        else:
            r = None
        if r:
            results.append(r)

    if args.json:
        print(json.dumps([{
            "backend": r.backend,
            "success": r.success,
            "data": r.data,
            "error": r.error
        } for r in results], indent=2))
    else:
        for r in results:
            if r.success:
                print(f"[{r.backend}] {r.data}")
            else:
                print(f"ERROR: {r.error}")


if __name__ == "__main__":
    main()