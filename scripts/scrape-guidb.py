#!/usr/bin/env python3
"""Scrape Game UI Database gallery pages (e.g. Balatro id=1935).

Cloudflare blocks plain requests to the .php page, but direct
/uploads/*.jpg downloads work. So this script parses a SAVED HTML
file (browser Save As, or webfetch output) and downloads full-size
images with metadata into assets/originals/guidb/.

Usage:
    # 1. Save the page in your browser, then:
    python3 scripts/scrape-guidb.py --html /tmp/guidb.html
    # 2. Or point at a webfetch-saved HTML file:
    python3 scripts/scrape-guidb.py --html page.html --out assets/originals/guidb --limit 20
    # 3. Try live fetch (usually 403 via Cloudflare, prints hint):
    python3 scripts/scrape-guidb.py --url "https://www.gameuidatabase.com/gameData.php?id=1935"

Output:
    <out>/<imageid>_<slug>.jpg + manifest.json
    (skips files that already exist; 1s delay between downloads)
"""
import argparse
import html as htmlmod
import json
import re
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

UA = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36"


def parse_gallery(html_text):
    """Extract gallery entries from page HTML. Returns list of dicts."""
    entries = []
    # Each gallery item is an <a class="...galleryimage..." href="FULL" ...> with data-* attrs
    for m in re.finditer(r'<a\b[^>]*class="[^"]*galleryimage[^"]*"[^>]*>', html_text):
        tag = m.group(0)
        # section header: nearest preceding <h4 ...>...</h4>
        sec = re.findall(r"<h4[^>]*>(.*?)</h4>", html_text[: m.start()])
        section = htmlmod.unescape(re.sub(r"<[^>]+>", "", sec[-1]).strip()) if sec else ""
        href = re.search(r'href="(https://[^"]+)"', tag)
        if not href:
            continue
        full = href.group(1)
        if "_thumb" in full:
            continue

        def data(name):
            mm = re.search(r'data-%s="(.*?)"' % name, tag)
            return htmlmod.unescape(mm.group(1)).strip() if mm else ""

        title = data("title")
        imageid = data("imageid") or re.search(r"(\d+)(?:_thumb)?\.(jpg|png)", full).group(1)
        # tag buttons live in the card-body div right after the anchor
        tail = html_text[m.end() : m.end() + 3000]
        body = re.search(r'<div class="card-body gamedata">(.*?)</div>', tail, re.S)
        tags = []
        if body:
            tags = [
                htmlmod.unescape(t).strip()
                for t in re.findall(r"<button[^>]*>(.*?)</button>", body.group(1), re.S)
            ]
        entries.append(
            {
                "imageid": imageid,
                "full_url": full,
                "thumb_url": data("thumb"),
                "title": title,
                "section": section,
                "size": data("size"),
                "screen_url": data("url"),
                "tags": tags,
            }
        )
    # dedupe by imageid
    seen, out = set(), []
    for e in entries:
        if e["imageid"] not in seen:
            seen.add(e["imageid"])
            out.append(e)
    return out


def slug(s, n=40):
    s = re.sub(r"[^a-z0-9]+", "-", s.lower()).strip("-")
    return (s[:n] or "untitled").strip("-")


def parse_inspector(html_text):
    """Extract palette, screen types, OCR text from an inspector.php response."""
    txt = re.sub(r"<script.*?</script>", " ", html_text, flags=re.S)
    txt = re.sub(r"<style.*?</style>", " ", txt, flags=re.S)
    text = htmlmod.unescape(re.sub(r"<[^>]+>", "\n", txt))
    lines = [ln.strip().lstrip("#").strip() for ln in text.splitlines() if ln.strip().lstrip("#").strip()]

    def section(name):
        try:
            i = next(i for i, ln in enumerate(lines) if ln.upper() == name)
        except StopIteration:
            return []
        out = []
        for ln in lines[i + 1 :]:
            if ln.isupper() and len(ln.split()) <= 3:
                break
            out.append(ln)
        return out

    return {
        "palette": section("PALETTE"),
        "screen_types": section("SCREEN TYPES"),
        "ocr_text": section("TEXT"),
        "visual_properties": section("VISUAL PROPERTIES"),
    }


def download(url, dest):
    # Prefer curl: macOS Python often lacks the CA chain that curl has.
    try:
        r = subprocess.run(
            ["curl", "-sL", "--max-time", "30", "-A", UA, url, "-o", str(dest)],
            capture_output=True,
            timeout=40,
        )
        if r.returncode == 0 and Path(dest).exists() and Path(dest).stat().st_size > 0:
            return
    except FileNotFoundError:
        pass
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    with urllib.request.urlopen(req, timeout=30) as resp, open(dest, "wb") as f:
        f.write(resp.read())


def main():
    ap = argparse.ArgumentParser(description="Scrape GUIDB gallery HTML -> images + manifest")
    ap.add_argument("--html", help="Path to saved page HTML")
    ap.add_argument("--url", help="Live page URL (often blocked by Cloudflare)")
    ap.add_argument("--out", default="assets/originals/guidb", help="Output dir")
    ap.add_argument("--limit", type=int, default=0, help="Max images (0=all)")
    ap.add_argument("--delay", type=float, default=1.0, help="Seconds between downloads")
    ap.add_argument("--manifest", default="manifest.json")
    ap.add_argument("--inspector-dir", help="Dir of saved inspector.php?id=*.html files to merge")
    ap.add_argument("--inspector-json", help="JSON file mapping imageid -> saved inspector page (html or md)")
    args = ap.parse_args()

    if args.html:
        html_text = Path(args.html).read_text(errors="ignore")
    elif args.url:
        req = urllib.request.Request(args.url, headers={"User-Agent": UA})
        try:
            with urllib.request.urlopen(req, timeout=30) as r:
                html_text = r.read().decode("utf-8", "ignore")
        except Exception as e:
            print(f"Live fetch failed ({e}).")
            print("Hint: open the URL in your browser, Save As HTML, then rerun with --html <file>.")
            sys.exit(2)
    else:
        ap.error("need --html or --url")
        return

    entries = parse_gallery(html_text)
    print(f"Found {len(entries)} gallery entries")
    if args.limit:
        entries = entries[: args.limit]

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    manifest_path = out / args.manifest
    manifest = {}
    if manifest_path.exists():
        manifest = json.loads(manifest_path.read_text())

    ok, skipped, failed = 0, 0, 0
    for e in entries:
        fname = f"{e['imageid']}_{slug(e['title'] or e['section'])}.jpg"
        dest = out / fname
        prior = manifest.get(e["imageid"], {})
        manifest[e["imageid"]] = {**e, "file": fname}
        if "inspector" in prior:  # keep previously merged detail data
            manifest[e["imageid"]]["inspector"] = prior["inspector"]
        if dest.exists():
            skipped += 1
            continue
        try:
            download(e["full_url"], dest)
            ok += 1
        except Exception as ex:
            print(f"FAIL {e['full_url']}: {ex}")
            failed += 1
        time.sleep(args.delay)

    manifest_path.write_text(json.dumps(manifest, indent=2))
    print(f"Downloaded {ok}, skipped {skipped} (exist), failed {failed} -> {out}/")

    if args.inspector_json:
        combo = json.loads(Path(args.inspector_json).read_text())
        n = 0
        for eid, content in combo.items():
            if eid in manifest:
                manifest[eid]["inspector"] = parse_inspector(content)
                n += 1
        manifest_path.write_text(json.dumps(manifest, indent=2))
        print(f"Merged inspector data for {n} entries from {args.inspector_json}")

    if args.inspector_dir:
        insp = Path(args.inspector_dir)
        n = 0
        for e in entries:
            for cand in (insp / f"{e['imageid']}.html", insp / f"{e['imageid']}.md"):
                if cand.exists():
                    manifest[e["imageid"]]["inspector"] = parse_inspector(cand.read_text(errors="ignore"))
                    n += 1
                    break
        manifest_path.write_text(json.dumps(manifest, indent=2))
        print(f"Merged inspector data for {n}/{len(entries)} entries")


if __name__ == "__main__":
    main()
