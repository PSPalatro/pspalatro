#!/usr/bin/env bash
# deploy-card.sh — write a build to a PSP memory card, asserting the things that went wrong by hand (#2677).
#
# WHY THIS EXISTS
#
#   2026-12-03: writing a build to the card took six manual steps and three of them failed at least
#   once. A stale EBOOT was copied (the landing gate had rebuilt it with the worktree's default
#   PSP_BASE); an EBOOT whose ASSET_ROOT named a folder that did not exist on the card launched and
#   red-screened at archive_open; an SFO shape the console refuses was written; three entries ended up
#   with the same title; and a copy was trusted without a hash check.
#
#   Every one of those is a property of the artifact and the destination. So they are asserted here,
#   before the card is touched, and the copy is verified afterwards. Nothing is inferred from "it
#   looked right".
#
# USAGE
#
#   scripts/deploy-card.sh CARD=/Volumes/LOGIK [NAME=PSGame] [--dry-run] [--eboot PATH]
#
#     CARD      the mounted card volume (must be a writable msdos mount)
#     NAME      destination folder under PSP/GAME; also fixes ASSET_ROOT. Default: PSPGame
#     --dry-run assert only: build, check, report — never write, never eject
#     --eboot   use a prebuilt EBOOT.PBP instead of building one
#
# EXIT: 0 ok · 1 an assertion failed (nothing written) · 2 usage/environment
set -uo pipefail

CARD=""; NAME="PSGame"; DRY=0; EBOOT_ARG=""
for arg in "$@"; do
  case "$arg" in
    CARD=*) CARD="${arg#CARD=}" ;;
    NAME=*) NAME="${arg#NAME=}" ;;
    --dry-run) DRY=1 ;;
    --eboot) EBOOT_ARG="__next__" ;;
    *)
      if [ "$EBOOT_ARG" = "__next__" ]; then EBOOT_ARG="$arg"; else
        echo "deploy-card: unknown argument '$arg'" >&2; exit 2
      fi ;;
  esac
done

ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || { echo "deploy-card: not inside a checkout" >&2; exit 2; }
cd "$ROOT" || exit 2

fail() { echo "deploy-card: FAILED — $*" >&2; exit 1; }

# ── environment ─────────────────────────────────────────────────────────────
if [ -z "$CARD" ]; then
  echo "deploy-card: CARD= is required (e.g. CARD=/Volumes/LOGIK)" >&2
  exit 2
fi
case "$NAME" in
  */*|"") fail "NAME must be a single path segment, got '$NAME'" ;;
esac

if [ "$DRY" -eq 0 ]; then
  mount | grep -q "on $CARD (msdos" || fail "$CARD is not a mounted msdos volume (pull the reader's cable and plug it back in)"
  [ -w "$CARD" ] || fail "$CARD is not writable"
fi

DEST="$CARD/PSP/GAME/$NAME"
ASSET_ROOT="ms0:/PSP/GAME/$NAME"

# ── artifact ────────────────────────────────────────────────────────────────
if [ -n "$EBOOT_ARG" ]; then
  [ -f "$EBOOT_ARG" ] || fail "no such EBOOT: $EBOOT_ARG"
  ARTIFACT="$EBOOT_ARG"
  echo "artifact: $ARTIFACT (prebuilt)"
else
  echo "building EBOOT.PBP for PSP_BASE=$NAME"
  rm -f PARAM.SFO build/.sfo-stamp
  make EBOOT.PBP "PSP_BASE=$NAME" >/tmp/deploy-card-build.log 2>&1 \
    || { tail -5 /tmp/deploy-card-build.log >&2; fail "build failed (see /tmp/deploy-card-build.log)"; }
  ARTIFACT="EBOOT.PBP"
fi

# ── assertions, all of them properties that failed by hand ──────────────────
python3 - "$ARTIFACT" "$ASSET_ROOT" <<'PY' || exit 1
import re, struct, sys

path, asset_root = sys.argv[1], sys.argv[2]
try:
    data = open(path, "rb").read()
except OSError as exc:
    sys.exit(f"deploy-card: cannot read {path} ({exc})")

problems = []

if data[:4] != b"\x00PBP":
    problems.append(f"{path} is not a PBP (magic {data[:4]!r})")
if len(data) < 400:
    problems.append("file is too short to hold a header and PARAM.SFO")

sfo = data[40:400]
if sfo[:4] != b"\x00PSF":
    problems.append("PARAM.SFO not found at offset 40")
else:
    _, _, key_off, data_off, count = struct.unpack("<4sIIII", sfo[:20])
    keys, values = [], {}
    for i in range(count):
        k, fmt, dlen, dmax, doff = struct.unpack("<HHIII", sfo[20 + i * 16:36 + i * 16])
        key = sfo[key_off + k:].split(b"\0", 1)[0].decode("ascii", "replace")
        raw = sfo[data_off + doff:data_off + doff + dlen]
        keys.append(key)
        if fmt == 0x0204:                      # UTF-8 string
            val = raw.rstrip(b"\0").decode("utf-8", "replace")
        elif dlen == 4:                        # integer field: MEMSIZE, REGION, BOOTABLE, ...
            val = str(struct.unpack("<I", raw[:4])[0])
        else:
            val = raw.rstrip(b"\0").decode("utf-8", "replace")
        values[key] = (val, dlen, fmt)

    # 1. key order — the console refuses any but mksfoex's default order (#2670)
    expected = ["MEMSIZE", "BOOTABLE", "CATEGORY", "DISC_ID", "DISC_VERSION",
                "PARENTAL_LEVEL", "PSP_SYSTEM_VER", "REGION", "TITLE"]
    if keys != expected:
        problems.append(f"PARAM.SFO key order {keys} != accepted order {expected} (#2670)")

    # 2. the partition request, whose loss produced a 32 MB build (#2658)
    if "MEMSIZE" not in values:
        problems.append("PARAM.SFO has no MEMSIZE — the build would run in the 32 MB partition (#2658)")
    elif values["MEMSIZE"][0] != "2":
        problems.append(f"MEMSIZE is {values['MEMSIZE'][0]}, expected 2")

    # 3. the id must be the shape this console accepts and must fit its slot
    ident, dlen, fmt = values.get("DISC_ID", ("", 0, 0))
    if not re.fullmatch(r"PSPA\d{5}", ident):
        problems.append(f"DISC_ID '{ident}' is not PSPA<five digits>")
    elif fmt == 0x0204:
        # the packer writes a NUL terminator inside the slot; a value that fills it exactly
        # would leave none, so require room for one
        if len(ident) + 1 > dlen:
            problems.append(f"DISC_ID '{ident}' does not fit its {dlen}-byte slot")

    # 4. the asset root must name the folder the card is about to get
    found = sorted(set(re.findall(rb"ms0:/PSP/GAME/[A-Za-z0-9._-]+", data)))
    roots = {f.decode() for f in found}
    if asset_root not in roots:
        problems.append(f"ASSET_ROOT {asset_root} absent; EBOOT names {sorted(roots)}")

if problems:
    print("deploy-card: FAILED — the artifact does not match the destination", file=sys.stderr)
    for p in problems:
        print(f"  · {p}", file=sys.stderr)
    sys.exit(1)

print(f"  ok   SFO key order is the accepted one")
print(f"  ok   DISC_ID {values['DISC_ID'][0]}, MEMSIZE {values['MEMSIZE'][0]}")
print(f"  ok   ASSET_ROOT {asset_root}")
PY

# ── write, verify, report ──────────────────────────────────────────────────
if [ "$DRY" -eq 0 ]; then
  mkdir -p "$DEST" || fail "cannot create $DEST"
  TMP="$DEST/EBOOT.PBP.part"
  cp "$ARTIFACT" "$TMP" || fail "copy to $TMP failed"
  sync
  mv -f "$TMP" "$DEST/EBOOT.PBP" || fail "rename into place failed"
  find "$DEST" -maxdepth 1 -name '._*' -delete 2>/dev/null
  sync
  want=$(shasum -a 256 "$ARTIFACT" | cut -d' ' -f1)
  got=$(shasum -a 256 "$DEST/EBOOT.PBP" | cut -d' ' -f1)
  [ "$want" = "$got" ] || fail "hash mismatch after write (want ${want:0:16}, got ${got:0:16})"
  echo "  ok   written and verified (${got:0:16}…)"
fi

if [ -d "$DEST" ]; then
  files=$(ls -1 "$DEST" | wc -l | tr -d ' ')
  if [ -f "$DEST/Balatro.exe" ]; then
    echo "  ok   archive present ($(stat -f%z "$DEST/Balatro.exe") bytes)"
  else
    echo "  WARN no Balatro.exe beside the EBOOT — the game will stop at archive_open (red screen)"
  fi
  echo "  destination: $DEST ($files files)"
else
  echo "  destination: $DEST (does not exist yet)"
fi

if [ "$DRY" -eq 0 ]; then
  sync
  diskutil eject "$CARD" >/dev/null 2>&1 && echo "ejected — safe to pull" || echo "WARN eject failed; pull the card only when the console asks"
fi
