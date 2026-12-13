#!/usr/bin/env bash
# check-assets.sh — Validate PSP asset constraints.
#
# Checks (this block is the ONLY place these limits are stated — the script
# previously disagreed with itself: header said 256, test said 512, message
# said 1024):
#   - Images: max 512x512 (PSP GE hardware max for GU_PSM_8888/4444; 1024 is a
#             PPSSPP-only extension and is NOT accepted). NPOT is not a
#             violation: carrays are pow2-padded by tools/build_textures.py.
#   - Audio: file size max 2MB
#   - Unsupported source formats flagged (psd/xcf/svg/tiff)
#
# Deliberately NOT checked here: 16-bit vs 32-bit pixel format. That is a C
# call-site decision (graphics_load_texture_from_image[_16bit]() in
# src/graphics.c), not a property of the PNG — no filename convention encodes
# it. The old "_16bit suffix" advisory flagged 21 legitimate 512x512 RGBA
# source PNGs under assets/originals/ and failed the build for nothing.
#
# Usage:
#   scripts/check-assets.sh [--dir assets/] [--json]
#
# Output:
#   {"exit":0,"violations":[],"total":42}

set -euo pipefail
RETRY_SH="$(dirname "$0")/lib/retry.sh"
if [ -f "$RETRY_SH" ]; then
  # shellcheck disable=SC1090
  source "$RETRY_SH"
fi

SCRIPT_NAME="check-assets"

# Unified JSON output wrapper
# Note: the previous version built this with an unquoted heredoc and a
# ${5:-...} default whose brace nesting emitted an extra "}" -- the output was
# not parseable JSON (json.decoder: "Extra data"). printf keeps it honest.
json_output() {
    local status="$1" exit_code="$2" summary="$3" details_json="$4"
    local state_json="${5:-}"
    if [ -z "$state_json" ]; then
        state_json="{\"scripts.${SCRIPT_NAME}.last_exit\":${exit_code}}"
    fi
    printf '{"script":"%s","version":1,"status":"%s","exit_code":%s,"state_update":%s,"summary":"%s","details":%s,"errors":[]}\n' \
        "$SCRIPT_NAME" "$status" "$exit_code" "$state_json" "${summary//\"/\\\"}" "$details_json"
}

SCAN_DIR="assets"
JSON=false
MAX_TEX=512   # PSP GE hardware max for GU_PSM_8888/4444 -- see header comment

while [[ $# -gt 0 ]]; do
    case "$1" in
        --dir) SCAN_DIR="$2"; shift 2 ;;
        --json) JSON=true; shift ;;
        *) json_output "FAIL" 1 "Unknown arg: $1" "{\"error\":\"Unknown arg: $1\"}"; exit 1 ;;
    esac
done

if [[ ! -d "$SCAN_DIR" ]]; then
    json_output "FAIL" 1 "Directory not found: ${SCAN_DIR}" "{\"error\":\"Directory not found: ${SCAN_DIR}\"}"
    exit 1
fi

violations=()
total=0
unmeasurable=()

# #2142: print "<width> <height>" for a PNG, or nothing if it is not one we can
# read. A PNG's IHDR chunk is always first: the 8-byte signature, then a 4-byte
# length (13), the 4-byte type "IHDR", then width and height as big-endian
# uint32 — bytes 16..23 of the file. `od` is in coreutils, so this works on a
# bare CI runner with no sips and no ImageMagick.
#
# Deliberately narrow: this is a FALLBACK for the 512x512 rule, not a general
# image library. A non-PNG, a truncated file, or a header that does not parse
# prints nothing, and the caller then treats the dimensions as unreadable —
# which is a distinct, loud verdict rather than a silent pass.
png_dimensions() {
    local f="$1" sig wh hh
    sig=$(od -An -tx1 -N8 "$f" 2>/dev/null | tr -d ' \n')
    [[ "$sig" == "89504e470d0a1a0a" ]] || return 1
    # Width and height are big-endian uint32 at bytes 16..19 and 20..23.
    #
    # Read them as 4 hex bytes each and swap by hand rather than asking od for a
    # big-endian number: BSD od (macOS, the default /usr/bin/od) has no
    # --endian and is little-endian, so `--endian=big` fails there and a plain
    # -tu4 read yields 2214789120 for a 900-wide image. `od -tx1` plus
    # $((16#..)) is the one spelling that is correct on both BSD and GNU.
    wh=$(od -An -tx1 -j16 -N4 "$f" 2>/dev/null | tr -d ' \n')
    hh=$(od -An -tx1 -j20 -N4 "$f" 2>/dev/null | tr -d ' \n')
    [[ ${#wh} -eq 8 && ${#hh} -eq 8 ]] || return 1
    printf '%d %d\n' "$((16#$wh))" "$((16#$hh))"
}

# ── Image checks ────────────────────────────────────────────────────────────
while IFS= read -r f; do
    total=$((total + 1))
    ext="${f##*.}"
    ext_lower=$(echo "$ext" | tr '[:upper:]' '[:lower:]')

    case "$ext_lower" in
        png|jpg|jpeg|gif|bmp|tga|tm2)
            # Get dimensions via sips (built-in macOS)
            if command -v sips &>/dev/null; then
                w=$(sips -g pixelWidth "$f" 2>/dev/null | awk '/pixelWidth:/{print $2}')
                h=$(sips -g pixelHeight "$f" 2>/dev/null | awk '/pixelHeight:/{print $2}')
            elif command -v identify &>/dev/null; then
                read -r w h < <(identify -format "%w %h" "$f" 2>/dev/null)
            else
                # #2142: this used to be `w=0; h=0`, which made the whole
                # dimension check a no-op (`0 > 0` is false) and the run report a
                # clean "0 violation(s)". Identical input, opposite verdicts, with
                # the PASS being the wrong one: a 900x900 texture is a hard PSP GE
                # violation and a host without sips/identify reported it as fine.
                # The file-size checks still ran, which is why it passed unnoticed.
                #
                # So fall back to reading the dimensions straight out of the file
                # rather than giving up: a PNG's IHDR carries width and height as
                # two big-endian uint32 at a fixed offset (bytes 16..23), which is
                # all the 512x512 rule needs. No dependency, and the check works
                # on the runners that matter (#2087).
                read -r w h < <(png_dimensions "$f") || true
                if [[ "${w:-0}" -gt 0 && "${h:-0}" -gt 0 ]]; then
                    true    # measured from the PNG header — same verdict sips would give
                else
                    # Could not read it. Record it and let the run end UNCHECKED
                    # rather than silently counting it as within limits.
                    unmeasurable+=("$f")
                fi
            fi

            if [[ "${w:-0}" -gt 0 && "${h:-0}" -gt 0 ]]; then
                if [[ "$w" -gt "$MAX_TEX" || "$h" -gt "$MAX_TEX" ]]; then
                    violations+=("{\"file\":\"${f}\",\"rule\":\"texture_size\",\"detail\":\"${w}x${h} exceeds ${MAX_TEX}x${MAX_TEX} max (PSP GE hardware limit)\"}")
                fi
                # NPOT is not a violation: tools/build_textures.py pow2-pads every
                # carray, and runtime PNGs may stay NPOT. (Old inverted rule that
                # flagged small reference art is gone.)
            fi
            ;;
        wav|ogg|mp3|aiff)
            size_bytes=$(stat -f%z "$f" 2>/dev/null || stat -c%s "$f" 2>/dev/null || echo 0)
            if [[ "$size_bytes" -gt 2097152 ]]; then
                violations+=("{\"file\":\"${f}\",\"rule\":\"audio_size\",\"detail\":\"$((size_bytes/1048576)).$(((size_bytes%1048576)*10/1048576))MB exceeds 2MB limit\"}")
            fi
            ;;
        psd|xcf|svg|tiff)
            violations+=("{\"file\":\"${f}\",\"rule\":\"unsupported_format\",\"detail\":\"${ext_lower} not supported on PSP — convert to PNG/TM2\"}")
            ;;
    esac
done < <(find "$SCAN_DIR" -type f ! -path '*/.git/*' ! -path '*/node_modules/*' ! -path '*/svg/*' 2>/dev/null)

# set -u + bash <4.4 (macOS /bin/bash 3.2): expanding an EMPTY array with
# ${arr[*]} raises "unbound variable". Combined with the 21 standing false
# positives this hid for a while, it meant a *clean* run crashed instead of
# passing -- the validator could only ever report failure. Guard both spots.
JSON_VIOLATIONS="[]"
if [[ ${#violations[@]} -gt 0 ]]; then
    JSON_VIOLATIONS=$(IFS=,; echo "[${violations[*]}]")
fi
EXIT=0
[[ ${#violations[@]} -gt 0 ]] && EXIT=1

# #2142: "could not measure" is its own verdict, not a pass. The 512x512 GE
# limit is a hardware constraint, so a file whose dimensions nobody could read
# is UNCHECKED, and unchecked must never read as within limits. This is the
# shape #2136 hit in pre-merge-check.sh's cppcheck step: the check silently
# stopped checking and the run stayed green.
if [[ ${#unmeasurable[@]} -gt 0 ]]; then
    EXIT=1
fi

STATUS_LABEL="PASS"; [[ $EXIT -ne 0 ]] && STATUS_LABEL="FAIL"
SUMMARY="${#violations[@]} violations out of ${total} files"
DETAILS_JSON="{\"violations\":${JSON_VIOLATIONS},\"total\":${total}}"
STATE_JSON="{\"scripts.${SCRIPT_NAME}.last_exit\":${EXIT},\"scripts.${SCRIPT_NAME}.violations\":${#violations[@]}}"

if [[ "$JSON" == true ]]; then
    json_output "${STATUS_LABEL}" "${EXIT}" "${SUMMARY}" "${DETAILS_JSON}" "${STATE_JSON}"
else
    echo "Asset check: ${total} files, ${#violations[@]} violation(s)"
    for v in ${violations[@]+"${violations[@]}"}; do   # set -u safe on empty (bash 3.2)
        # shellcheck disable=SC2001
        file=$(echo "$v" | sed 's/.*"file":"\([^"]*\)".*/\1/')
        # shellcheck disable=SC2001
        rule=$(echo "$v" | sed 's/.*"rule":"\([^"]*\)".*/\1/')
        # shellcheck disable=SC2001
        detail=$(echo "$v" | sed 's/.*"detail":"\([^"]*\)".*/\1/')
        echo "  [${rule}] ${file} — ${detail}"
    done
    if [[ ${#unmeasurable[@]} -gt 0 ]]; then
        echo "  [dimensions_unreadable] ${#unmeasurable[@]} file(s) — the ${MAX_TEX}x${MAX_TEX} texture limit was NOT checked for these:"
        for u in ${unmeasurable[@]+"${unmeasurable[@]}"}; do
            echo "      ${u}"
        done
        echo "  Install sips (macOS) or ImageMagick (identify), or supply a PNG we can read."
        echo "  UNCHECKED is not PASSED — do not read this run as clearance."
    fi
fi

exit "$EXIT"
