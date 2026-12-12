#!/usr/bin/env python3
"""Emit sprite_poc_filelist.h from assets/manifest.json (single source of truth).

Selects manifest entries whose src lives under assets/sprite-poc/ and emits a
header with the bare PNG filenames in manifest order. Also supports --names
(space-separated names for the Makefile deploy list).
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
manifest = json.loads((ROOT / "assets" / "manifest.json").read_text())["textures"]
sprites = [e for e in manifest if e["src"].startswith("assets/generated/recipes/")]

if "--names" in sys.argv:
    print(" ".join(Path(e["src"]).name for e in sprites))
    sys.exit(0)

lines = ["// AUTO-GENERATED from assets/manifest.json (sprite_poc) - do not edit",
         f"#define SPRITE_POC_COUNT {len(sprites)}",
         "static const char *const g_sprite_files[SPRITE_POC_COUNT] = {"]
lines += [f'    "{Path(e["src"]).name}",' for e in sprites]
lines.append("};")
print("\n".join(lines) + "\n")
