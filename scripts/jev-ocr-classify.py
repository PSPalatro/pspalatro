#!/usr/bin/env python3
"""OCR + JEV: Extract text from images, then classify with JEV."""

import argparse
import json
import subprocess
import sys
from pathlib import Path

try:
    import requests
except ImportError:
    print("Error: requests not installed. Run: pip install requests")
    sys.exit(1)


def ocr_image(image_path: str) -> str:
    """Extract text from image using Tesseract OCR."""
    try:
        result = subprocess.run(
            ["tesseract", image_path, "stdout", "--psm", "6"],
            capture_output=True,
            text=True,
            timeout=30,
        )
        return result.stdout.strip()
    except FileNotFoundError:
        print("Error: tesseract not installed. Run: brew install tesseract")
        sys.exit(1)
    except subprocess.TimeoutExpired:
        return ""


def call_jev(state: dict, questions: dict) -> dict:
    """Call TypeSafe JEV API."""
    api_key = __import__("os").environ.get("TYPESAFE_API_KEY")
    if not api_key:
        print("Error: TYPESAFE_API_KEY not set")
        sys.exit(1)

    response = requests.post(
        "https://api.typesafe.ai/v1/systemone",
        headers={
            "Authorization": f"Bearer {api_key}",
            "Content-Type": "application/json",
        },
        json={
            "state": state,
            "model": "jev-latest",
            "questions": questions,
        },
        timeout=10,
    )
    response.raise_for_status()
    return response.json()["answers"]


def classify_ocr_text(text: str, filename: str) -> dict:
    """Classify extracted text with JEV."""
    state = {
        "ocr_text": text[:2000],  # Truncate for API
        "filename": filename,
        "context": "PSP game development - Balatro port",
    }

    questions = {
        "content_type": {
            "type": "choice",
            "instructions": "What type of content is in this text",
            "criteria": {
                "score": "Score, points, or numeric values",
                "ui_text": "Menu labels, buttons, or UI elements",
                "debug": "Debug output, logs, or error messages",
                "code": "Code snippets or technical output",
                "dialog": "Conversation or narrative text",
                "unknown": "Cannot determine content type",
            },
        },
        "has_numbers": {
            "type": "noul",
            "instructions": "The text contains numeric values",
        },
        "has_errors": {
            "type": "noul",
            "instructions": "The text contains error messages or warnings",
        },
        "language": {
            "type": "choice",
            "instructions": "What language is the text in",
            "criteria": {
                "english": "English text",
                "code": "Programming language or technical notation",
                "mixed": "Multiple languages or mixed content",
            },
        },
        "urgency": {
            "type": "score",
            "instructions": "How urgent or important is this content",
            "criteria": [
                "informational",
                "low_priority",
                "medium_priority",
                "high_priority",
                "critical",
            ],
        },
    }

    return call_jev(state, questions)


def extract_numbers(text: str) -> list:
    """Extract numeric values from OCR text."""
    import re
    return re.findall(r'\d+\.?\d*', text)


def main():
    parser = argparse.ArgumentParser(description="OCR + JEV image classifier")
    parser.add_argument("image", help="Path to image file")
    parser.add_argument("--json", action="store_true", help="Output as JSON")
    parser.add_argument("--ocr-only", action="store_true", help="Only run OCR, skip JEV")
    parser.add_argument("--extract-numbers", action="store_true", help="Extract numeric values")
    args = parser.parse_args()

    if not Path(args.image).exists():
        print(f"Error: Image not found: {args.image}")
        sys.exit(1)

    # Step 1: OCR
    print(f"OCR: {args.image}...")
    text = ocr_image(args.image)

    if args.ocr_only:
        print("\n=== OCR Output ===\n")
        print(text)
        return

    if not text.strip():
        print("No text found in image")
        return

    if args.extract_numbers:
        numbers = extract_numbers(text)
        print(f"Extracted numbers: {numbers}")
        return

    # Step 2: JEV classification
    print("Classifying with JEV...")
    result = classify_ocr_text(text, Path(args.image).name)

    if args.json:
        print(json.dumps({
            "ocr_text": text,
            "classification": result,
        }, indent=2))
    else:
        print("\n=== OCR Output ===\n")
        print(text)
        print("\n=== JEV Classification ===\n")
        for key, value in result.items():
            if isinstance(value, dict):
                if "choice" in value:
                    print(f"{key}: {value['choice']} (confidence: {value['confidence']:.0%})")
                elif "score" in value:
                    print(f"{key}: {value['score']:.1f} (confidence: {value['confidence']:.0%})")
                elif "noul" in value:
                    print(f"{key}: {'YES' if value['noul'] > 0.5 else 'NO'} ({value['noul']:.0%})")
            else:
                print(f"{key}: {value}")


if __name__ == "__main__":
    main()
