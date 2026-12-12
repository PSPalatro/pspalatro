#!/usr/bin/env python3
"""Generate tools/prototype/collections-data.js from the game's own tables.

The collection prototype must not hand-maintain card positions: they live in
src/game_data.c (names + (u,v)), src/draw_core.c (deck/enhancer/seal pixel
coordinates), src/tag_data.c (tag order) and src/util_boss.c (blind order).

Run from the repo root:
    python3 tools/prototype/gen-collections-data.py
"""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def array_body(src, marker):
    start = src.index(marker)
    open_at = src.index("{", start)
    depth = 0
    for i in range(open_at, len(src)):
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
            if depth == 0:
                return src[open_at + 1:i]
    raise ValueError(marker)


def top_entries(body):
    out, depth, start = [], 0, 0
    for i, ch in enumerate(body):
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                out.append(body[start:i + 1])
                start = i + 1
    return out


def name_and_uv(entry):
    strings = re.findall(r'"([^"]*)"', entry)
    name = strings[0] if strings else ""
    bare = re.sub(r'"[^"]*"', "", entry)
    nums = [int(x) for x in re.findall(r"(?<![A-Za-z_])-?\d+(?![A-Za-z_])", bare)]
    if len(nums) < 2:
        return None
    return name, nums[-2], nums[-1]


def parse_centers(path, marker, count=None):
    entries = top_entries(array_body(read(path), marker))
    out = []
    for e in entries:
        got = name_and_uv(e)
        if got and got[0] and got[0] != "name":
            out.append(got)
    return out[:count] if count else out


def strip_tags(text):
    return re.sub(r"#[0-9-]*", "", text).strip()


def entry_hint(entry):
    strings = re.findall(r'"([^"]*)"', entry)
    return " ".join(strip_tags(s) for s in strings[1:] if s).strip()


def parse_decks():
    src = read("src/game_data.c")
    body = array_body(src, "const struct DeckConfig g_deck_configs")
    names = re.findall(r'\{"([^"]+)"', body)
    descs = re.findall(r'\{"[^"]+",\s*"([^"]*)"', body)
    coords = re.findall(r"\{(1|72|143|214|285|356|427),\s*(\d+)\}",
                        array_body(read("src/draw_core.c"), "struct TexCoords g_deck_tex_coords"))
    return names[:15], descs[:15], coords[:15]


def parse_enhancements():
    names = re.findall(r'"([^"]+)"', array_body(read("src/game_data.c"), "const char *g_enhancement_names"))
    coords = re.findall(r"\{(1|72|143|214|285|356|427),\s*(\d+)\}",
                        array_body(read("src/draw_core.c"), "struct TexCoords g_enhancement_tex_coords"))
    # index 0 is NONE; collection starts at Bonus
    return names[1:9], coords[1:9]


def parse_seals():
    names = ["Gold Seal", "Red Seal", "Blue Seal", "Purple Seal"]
    coords = re.findall(r"\{(\d+),\s*(\d+)\}",
                        array_body(read("src/draw_core.c"), "struct TexCoords g_seal_tex_coords"))[1:5]
    return names, coords


def parse_editions():
    names = re.findall(r'"([^"]+)"', array_body(read("src/game_data.c"), "const char *g_edition_names"))
    coords = re.findall(r"\{(\d+),\s*(\d+)\}",
                        array_body(read("src/draw_core.c"), "struct TexCoords g_editions_tex_coords"))
    return names[:5], coords[:5]


def parse_boosters():
    src = read("src/game_data.c")
    # type, size, image, u, v, name
    rows = re.findall(
        r"\{BOOSTER_PACK_TYPE_(\w+),\s*BOOSTER_PACK_SIZE_(\w+),\s*(\d+),\s*(\d+),\s*(\d+),\s*\"([^\"]+)\"",
        src,
    )
    out, seen = [], set()
    for typ, size, image, u, v, name in rows:
        if int(image) != 0:
            continue
        # The C names already carry the size prefix ("Jumbo Standard Pack").
        label = name
        if label in seen:
            continue
        seen.add(label)
        out.append((label, int(u), int(v)))
    return out


def parse_tags():
    src = read("src/tag_data.c")
    return re.findall(r'\[TAG_TYPE_\w+\]\s*=\s*\{\s*"([^"]+)"', src)


def parse_blinds():
    bosses = re.findall(r'"([^"]+)"', array_body(read("src/util_boss.c"), "const char *g_boss_names"))
    # Collection order: small, big, generic boss, then the 27 boss types.
    return ["Small Blind", "Big Blind", "Boss Blind"] + bosses[:27]


def main():
    jokers = parse_centers("src/game_data.c", "struct JokerType g_joker_types")
    tarots = parse_centers("src/game_data.c", "struct TarotType g_tarot_types")
    planets = parse_centers("src/game_data.c", "struct PlanetType g_planet_types")
    spectrals = parse_centers("src/game_data.c", "struct SpectralType g_spectral_types")
    vouchers = parse_centers("src/game_data.c", "struct VoucherType g_voucher_types")
    decks, deck_descs, deck_coords = parse_decks()
    enh, enh_coords = parse_enhancements()
    seals, seal_coords = parse_seals()
    editions, edition_coords = parse_editions()
    boosters = parse_boosters()
    tags = parse_tags()
    blinds = parse_blinds()

    def name_uv(rows):
        return {name: [u, v] for name, u, v in rows}

    def entry_descs(marker):
        out = {}
        for e in top_entries(array_body(read("src/game_data.c"), marker)):
            got = name_and_uv(e)
            if got and got[0]:
                out[got[0]] = entry_hint(e)
        return out

    data = {
        "items": {
            "jokers": [name for name, _, _ in jokers],
            "tarots": [name for name, _, _ in tarots],
            "planets": [name for name, _, _ in planets],
            "spectrals": [name for name, _, _ in spectrals],
            "decks": decks,
            "vouchers": [name for name, _, _ in vouchers],
            "enhanced": enh,
            "seals": seals,
            "editions": editions,
            "boosters": [name for name, _, _ in boosters],
            "tags": tags,
            "blinds": blinds,
        },
        "desc": {
            "jokers": entry_descs("struct JokerType g_joker_types"),
            "tarots": entry_descs("struct TarotType g_tarot_types"),
            "spectrals": entry_descs("struct SpectralType g_spectral_types"),
            "vouchers": entry_descs("struct VoucherType g_voucher_types"),
            "boosters": {n: "Booster pack." for n, _, _ in boosters},
            "decks": {n: d for n, d in zip(decks, deck_descs)},
            "planets": {n: "Upgrades a poker hand." for n, _, _ in planets},
            "enhanced": {n: "Card enhancement." for n in enh},
            "seals": {n: "Card seal." for n in seals},
            "editions": {n: "Card edition." for n in editions},
            "tags": {n: "Tag · one-shot effect." for n in tags},
            "blinds": {n: "Blind · antes 1–8." for n in blinds},
        },
        "art": {
            "jokers": name_uv(jokers),
            "tarots": name_uv(tarots),
            "planets": name_uv(planets),
            "spectrals": name_uv(spectrals),
            "vouchers": name_uv(vouchers),
            "boosters": {name: [u, v] for name, u, v in boosters},
            "decks": {name: [int(x), int(y)] for name, (x, y) in zip(decks, deck_coords)},
            "enhanced": {name: [int(x), int(y)] for name, (x, y) in zip(enh, enh_coords)},
            "seals": {name: [int(x), int(y)] for name, (x, y) in zip(seals, seal_coords)},
            "editions": {name: [int(x), int(y)] for name, (x, y) in zip(editions, edition_coords)},
        },
    }

    out = ROOT / "tools/prototype/collections-data.js"
    out.write_text(
        "// Generated by tools/prototype/gen-collections-data.py from src/game_data.c,\n"
        "// src/draw_core.c, src/tag_data.c and src/util_boss.c. Do not edit by hand.\n"
        "window.COLLECTION_DATA = " + json.dumps(data, indent=2) + ";\n",
        encoding="utf-8",
    )
    print(f"wrote {out.relative_to(ROOT)}")
    for k, v in data["items"].items():
        print(f"  {k:10} {len(v):3} item(s)")


if __name__ == "__main__":
    main()
