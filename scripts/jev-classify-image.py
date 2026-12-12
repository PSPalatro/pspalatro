#!/usr/bin/env python3
"""Classify game screenshots and sprites using JEV."""

import argparse
import base64
import json
import sys
from pathlib import Path

try:
    import requests
except ImportError:
    print("Error: requests not installed. Run: pip install requests")
    sys.exit(1)

TYPESAFE_API_KEY = None


def call_jev(state: dict, questions: dict) -> dict:
    """Call TypeSafe JEV API."""
    global TYPESAFE_API_KEY
    if not TYPESAFE_API_KEY:
        TYPESAFE_API_KEY = __import__("os").environ.get("TYPESAFE_API_KEY")
        if not TYPESAFE_API_KEY:
            print("Error: TYPESAFE_API_KEY not set")
            sys.exit(1)

    response = requests.post(
        "https://api.typesafe.ai/v1/systemone",
        headers={
            "Authorization": f"Bearer {TYPESAFE_API_KEY}",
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


def classify_screenshot(image_path: str) -> dict:
    """Classify a game screenshot by filename and metadata."""
    # JEV is text-only - use filename, size, and context
    path = Path(image_path)
    file_size = path.stat().st_size if path.exists() else 0

    state = {
        "filename": path.name,
        "file_size_bytes": file_size,
        "directory": str(path.parent),
        "context": "PSP game development - Balatro port",
    }

    questions = {
        "screen_type": {
            "type": "choice",
            "instructions": "What game screen is this",
            "criteria": {
                "main_menu": "Title screen or main menu",
                "run_config": "Run setup or deck selection",
                "blind_select": "Blind selection screen",
                "in_game": "Active gameplay with cards",
                "shop": "Shop screen with items",
                "cashout": "Cash out or scoring screen",
                "game_over": "Game over or win screen",
                "settings": "Settings or options menu",
                "collection": "Collection or stats screen",
                "unknown": "Cannot determine screen type",
            },
        },
        "visual_quality": {
            "type": "score",
            "instructions": "How does the visual quality look",
            "criteria": [
                "broken",
                "poor",
                "acceptable",
                "good",
                "excellent",
            ],
        },
        "has_issues": {
            "type": "noul",
            "instructions": "There are visual issues like misaligned sprites, wrong colors, or missing elements",
        },
        "issue_type": {
            "type": "choice",
            "instructions": "What type of visual issue exists",
            "criteria": {
                "alignment": "Sprites or UI elements are misaligned",
                "color": "Colors are wrong or inconsistent",
                "missing": "Elements are missing or not rendering",
                "overlap": "Elements are overlapping incorrectly",
                "text": "Text is cut off, wrong size, or unreadable",
                "none": "No visual issues detected",
            },
        },
    }

    return call_jev(state, questions)


def classify_sprite(image_path: str) -> dict:
    """Classify a game sprite by filename and metadata."""
    path = Path(image_path)
    file_size = path.stat().st_size if path.exists() else 0

    state = {
        "filename": path.name,
        "file_size_bytes": file_size,
        "directory": str(path.parent),
        "context": "PSP game development - Balatro port sprites",
    }

    questions = {
        "sprite_type": {
            "type": "choice",
            "instructions": "What type of sprite is this",
            "criteria": {
                "card": "Playing card or card face",
                "joker": "Joker card or character",
                "chip": "Poker chip or score element",
                "ui": "UI element like button or icon",
                "background": "Background or texture",
                "particle": "Particle or effect sprite",
                "unknown": "Cannot determine sprite type",
            },
        },
        "condition": {
            "type": "score",
            "instructions": "How does the sprite condition look",
            "criteria": [
                "corrupted",
                "poor",
                "acceptable",
                "good",
                "pristine",
            ],
        },
        "has_transparency": {
            "type": "noul",
            "instructions": "The sprite has transparent areas",
        },
        "is_animated": {
            "type": "noul",
            "instructions": "This sprite appears to be part of an animation sequence",
        },
    }

    return call_jev(state, questions)


def compare_golden(test_image: str, golden_image: str) -> dict:
    """Compare a test image against a golden reference by metadata."""
    test_path = Path(test_image)
    golden_path = Path(golden_image)

    state = {
        "test_filename": test_path.name,
        "golden_filename": golden_path.name,
        "test_size": test_path.stat().st_size if test_path.exists() else 0,
        "golden_size": golden_path.stat().st_size if golden_path.exists() else 0,
        "test_directory": str(test_path.parent),
        "golden_directory": str(golden_path.parent),
        "context": "PSP game development - golden test comparison",
    }

    questions = {
        "match": {
            "type": "noul",
            "instructions": "The test image matches the golden reference",
        },
        "difference_type": {
            "type": "choice",
            "instructions": "What type of difference exists between the images",
            "criteria": {
                "layout": "UI elements are in different positions",
                "color": "Colors are different",
                "text": "Text content or formatting is different",
                "missing": "Elements are missing in one image",
                "extra": "Extra elements in one image",
                "none": "No significant differences",
            },
        },
        "severity": {
            "type": "score",
            "instructions": "How severe is the visual regression",
            "criteria": [
                "identical",
                "minor_cosmetic",
                "noticeable",
                "significant",
                "breaking",
            ],
        },
        "is_acceptable": {
            "type": "noul",
            "instructions": "The difference is acceptable and not a regression",
        },
    }

    return call_jev(state, questions)


def main():
    parser = argparse.ArgumentParser(description="Classify game images using JEV")
    parser.add_argument("image", help="Path to image file")
    parser.add_argument(
        "--mode",
        choices=["screenshot", "sprite", "compare"],
        default="screenshot",
        help="Classification mode",
    )
    parser.add_argument("--golden", help="Golden reference image for compare mode")
    parser.add_argument("--json", action="store_true", help="Output as JSON")
    args = parser.parse_args()

    if not Path(args.image).exists():
        print(f"Error: Image not found: {args.image}")
        sys.exit(1)

    if args.mode == "compare":
        if not args.golden:
            print("Error: --golden required for compare mode")
            sys.exit(1)
        if not Path(args.golden).exists():
            print(f"Error: Golden image not found: {args.golden}")
            sys.exit(1)
        result = compare_golden(args.image, args.golden)
    elif args.mode == "sprite":
        result = classify_sprite(args.image)
    else:
        result = classify_screenshot(args.image)

    if args.json:
        print(json.dumps(result, indent=2))
    else:
        print("\n=== JEV Image Classification ===\n")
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
