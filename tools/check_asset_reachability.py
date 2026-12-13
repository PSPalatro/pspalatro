#!/usr/bin/env python3
"""Reachability check for assets/manifest.json (GH #1327).

Every baked texture costs `.rodata` in the EBOOT, so every manifest entry must
be something the game can actually ask for. The runtime resolves a texture by
name through two families of call (src/graphics_api.h):

    graphics_load_texture_by_key(name)   -- carray table, then <name>.png
    graphics_load_texture(file, x, y)
    graphics_load_image(file)

An entry is reachable when its name is used as a *texture key*: an argument of
one of those calls, or an element of a string array that is passed to one. For
`role: "runtime_png"` entries -- deployed files rather than compiled carrays --
a call that loads the file `<name>.png` also counts. A `load_key` naming an
enum member that actually appears in src/ counts too.

This check deliberately does NOT grep for the bare name, because a string
literal is not a reference. `"tile"` is a structured-logging field name
(src/draw_gameplay.c: debug_log_event) and `"chips"` is a logging key
(src/debug_log_cats.c: dbg_dbl) -- both read as "referenced" to grep, which is
exactly the class of false positive that hides the dead entries this check
exists to find. Comments are stripped for the same reason: a commented-out
registration is not a reference.

Entries marked `"dev_only": true` are exempt: they are not part of the release
bake (tools/build_textures.py skips them unless --include-dev-only), so they
cannot waste EBOOT space.

Exit 0 when every baked entry is reachable, 1 otherwise, 2 on a usage error.
"""

import argparse
import json
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = REPO_ROOT / "assets" / "manifest.json"
SRC_DIR = REPO_ROOT / "src"

# Texture resolvers that take a *name* (not an Image handle).
RESOLVERS = ("graphics_load_texture_by_key", "graphics_load_texture", "graphics_load_image")

LITERAL_RE = re.compile(r'"((?:[^"\\]|\\.)*)"')
IDENT_RE = re.compile(r"[A-Za-z_]\w*")
ARRAY_RE = re.compile(
    r"(?:static\s+)?const\s+char\s*\*\s*(\w+)\s*\[\s*\]?\s*=\s*\{([^{}]*)\}", re.S)

VERSION = "1.0.0"


def strip_comments(text):
    """Return `text` with comments removed; string and char literals intact."""
    out = []
    i, n = 0, len(text)
    state = "code"
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if state == "code":
            if c == "/" and nxt == "/":
                state = "line"
                i += 2
                continue
            if c == "/" and nxt == "*":
                state = "block"
                i += 2
                continue
            if c in ('"', "'"):
                quote = c
                out.append(c)
                i += 1
                while i < n:
                    d = text[i]
                    if d == "\\" and i + 1 < n:
                        out.append(text[i:i + 2])
                        i += 2
                        continue
                    out.append(d)
                    i += 1
                    if d == quote:
                        break
                continue
            out.append(c)
            i += 1
        elif state == "line":
            if c == "\n":
                state = "code"
                out.append(c)
            i += 1
        else:  # block comment
            if c == "*" and nxt == "/":
                state = "code"
                i += 2
                continue
            if c == "\n":
                out.append(c)  # keep line structure
            i += 1
    return "".join(out)


def call_args(code, name):
    """Raw argument text of every call to `name` (paren-balanced, literals skipped)."""
    found = []
    for m in re.finditer(r"\b" + re.escape(name) + r"\s*\(", code):
        i = m.end()
        start = i
        depth = 1
        while i < len(code):
            ch = code[i]
            if ch == '"':
                i += 1
                while i < len(code):
                    if code[i] == "\\":
                        i += 2
                        continue
                    if code[i] == '"':
                        break
                    i += 1
            elif ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        found.append(code[start:i])
    return found


def collect_refs(sources):
    """Derive the reference sets from {path: source text}."""
    key_literals = set()      # names passed to a resolver, directly or via an array
    file_stems = set()        # "<name>.png" loaded through a resolver
    identifiers = set()       # every identifier in src, for load_key checks
    array_elems = {}

    for text in sources.values():
        code = strip_comments(text)
        identifiers |= set(IDENT_RE.findall(code))
        for ident, body in ARRAY_RE.findall(code):
            array_elems.setdefault(ident, set()).update(LITERAL_RE.findall(body))

    passed_idents = set()
    for text in sources.values():
        code = strip_comments(text)
        for name in RESOLVERS:
            for arg in call_args(code, name):
                for lit in LITERAL_RE.findall(arg):
                    key_literals.add(lit)
                    if lit.endswith(".png"):
                        file_stems.add(lit[:-len(".png")])
                passed_idents |= set(IDENT_RE.findall(arg))

    for ident in passed_idents:
        key_literals |= array_elems.get(ident, set())

    return {"key_literals": key_literals, "file_stems": file_stems,
            "identifiers": identifiers}


def classify(entries, refs):
    """Return [(entry, reachable: bool, how: str)] for every manifest entry."""
    verdicts = []
    for e in entries:
        name = e["name"]
        role = e.get("role")
        load_key = e.get("load_key")
        if name in refs["key_literals"]:
            verdicts.append((e, True, "texture key"))
        elif load_key and load_key in refs["identifiers"]:
            verdicts.append((e, True, f"load_key {load_key}"))
        elif role == "runtime_png" and name in refs["file_stems"]:
            verdicts.append((e, True, f'loads "{name}.png"'))
        else:
            verdicts.append((e, False, ""))
    return verdicts


def load_sources():
    sources = {}
    for path in sorted(SRC_DIR.rglob("*")):
        if path.is_file() and path.suffix in (".c", ".h"):
            sources[str(path.relative_to(REPO_ROOT))] = path.read_text(
                encoding="utf-8", errors="replace")
    return sources


def run_check():
    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    entries = manifest["textures"]
    verdicts = classify(entries, collect_refs(load_sources()))
    unreachable = [e for e, ok, _ in verdicts if not ok and not e.get("dev_only")]
    exempt = [e for e, ok, _ in verdicts if not ok and e.get("dev_only")]
    return entries, verdicts, unreachable, exempt


def emit_json(status, unreachable, exempt, entries, extra_errors=None):
    payload = {
        "script": "check_asset_reachability.py",
        "version": VERSION,
        "status": "ok" if status == 0 else "failed",
        "exit_code": status,
        "state_update": bool(status == 0),
        "summary": (f"{len(entries)} manifest entries, "
                    f"{len(unreachable)} baked-but-unreachable, "
                    f"{len(exempt)} dev_only exempt"),
        "details": {
            "entries": len(entries),
            "unreachable": [
                {"name": e["name"], "role": e.get("role"), "src": e.get("src"),
                 "load_key": e.get("load_key")} for e in unreachable],
            "dev_only": [e["name"] for e in exempt],
        },
        "errors": extra_errors or [],
    }
    print(json.dumps(payload, indent=2))


def self_test():
    """Prove the classifier flags dead entries and does not mistake logging keys for loads."""
    src = '''
    static const char *names[] = { "live_key", "arr_key" };
    void f(void) {
        // graphics_load_texture_by_key("commented_out");
        debug_log_event(EVT, "tile", 1);
        dbg_dbl("chips", 2.0);
        graphics_load_texture_by_key(names[i]);
        graphics_load_texture_by_key("direct_key");
        graphics_load_texture("editions.png", 0, 0);
        graphics_load_image("BlindChips.png");
    }
    '''
    entries = [
        {"name": "live_key", "role": "carray"},
        {"name": "arr_key", "role": "carray"},
        {"name": "direct_key", "role": "carray"},
        {"name": "tile", "role": "carray"},
        {"name": "chips", "role": "carray"},
        {"name": "editions", "role": "runtime_png"},
        {"name": "BlindChips", "role": "runtime_png"},
        {"name": "dead_carray", "role": "carray"},
        {"name": "dead_runtime", "role": "runtime_png"},
        {"name": "dead_dev", "role": "carray", "dev_only": True},
        {"name": "dangling_key", "role": "carray", "load_key": "TEX_GEN_COIN"},
        {"name": "live_enum", "role": "carray", "load_key": "TEX_GEN_SIDEBAR"},
    ]
    expected_reachable = {"live_key", "arr_key", "direct_key", "editions", "BlindChips",
                          "live_enum"}
    expected_dead = {"tile", "chips", "dead_carray", "dead_runtime", "dangling_key"}
    refs = collect_refs({"synthetic.c": src})
    refs["identifiers"].add("TEX_GEN_SIDEBAR")  # a live load_key; TEX_GEN_COIN is not in src

    failures = []
    for e, ok, how in classify(entries, refs):
        if e["name"] in expected_reachable and not ok:
            failures.append(f"{e['name']}: expected reachable, got dead")
        if e["name"] in expected_dead and ok:
            failures.append(f"{e['name']}: expected dead, got reachable ({how})")
        if e["name"] == "dead_dev" and ok:
            failures.append("dead_dev: dev_only should be classified dead-but-exempt")
    if "commented_out" in refs["key_literals"]:
        failures.append("comment was scanned as code")
    if failures:
        for f in failures:
            print(f"SELFTEST FAIL: {f}", file=sys.stderr)
        return 1
    print(f"SELFTEST PASS: {len(expected_reachable)} reachable forms, "
          f"{len(expected_dead)} dead forms, dev_only exempt, comments ignored")
    return 0


def main():
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("--json", action="store_true", help="emit the house JSON envelope")
    parser.add_argument("--selftest", action="store_true",
                        help="run the classifier against a synthetic fixture and exit")
    args = parser.parse_args()

    if args.selftest:
        return self_test()

    entries, verdicts, unreachable, exempt = run_check()
    if not args.json:
        for e, ok, how in verdicts:
            if not ok:
                tag = "dev_only (exempt)" if e.get("dev_only") else "UNREACHABLE"
                print(f"  {tag}: {e['name']} ({e.get('role')}) <- {e.get('src')}")
        if exempt:
            print(f"note: {len(exempt)} dev_only entry(ies) exempt from the release bake")
        if unreachable:
            print(f"FAIL: {len(unreachable)} baked manifest entry(ies) are unreachable — "
                  f"nothing in src/ resolves them by name:", file=sys.stderr)
            for e in unreachable:
                print(f"  - {e['name']} ({e.get('src')})", file=sys.stderr)
            print("  Wire it up, delete it from assets/manifest.json, or mark it "
                  '"dev_only": true (excluded from the release bake).', file=sys.stderr)
            return 1
        print(f"OK: all {len(entries)} manifest entries reachable "
              f"({sum(1 for _e, ok, _h in verdicts if ok)} by key/load_key/file)")
        return 0

    status = 1 if unreachable else 0
    emit_json(status, unreachable, exempt, entries)
    return status


if __name__ == "__main__":
    sys.exit(main())
