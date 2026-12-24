#!/usr/bin/env bash
# check_phase_preflight.sh — one clear preflight block for the check phase.
#
# The check phase has three environment prerequisites that used to surface as
# failures deep inside individual checks:
#   * python3 + Pillow (texture/UI generators and drift checks),
#   * the game-derived asset set (`make assets-from-game`),
#   * a fresh integration ref (`github/main` / `origin/main`).
#
# Sourced by run_check_phase.sh on the real tests/unit directory, so exported
# fixes (PSP_LATRO_REF) reach the pooled checks. Executable directly for a
# standalone report.
#
# Exit codes: 0 = can continue (warnings allowed), 2 = Pillow missing (fail fast).

check_phase_preflight() {
    local root dir py pyver derived_total derived_present
    root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
    dir="$root"

    # ── Python / Pillow ────────────────────────────────────────────────────
    if ! command -v python3 >/dev/null 2>&1; then
        echo "check-phase preflight: FAIL Python — python3 not found on PATH." >&2
        echo "  Install Python 3 with Pillow, or put it on PATH, then re-run." >&2
        return 2
    fi
    py="$(command -v python3)"
    pyver="$(python3 -c 'import sys; print("%d.%d.%d" % sys.version_info[:3])' 2>/dev/null || echo '?')"
    if ! python3 -c 'import PIL' >/dev/null 2>&1; then
        echo "check-phase preflight: FAIL Python/Pillow — $py (Python $pyver) cannot import PIL." >&2
        echo "  Texture/UI checks will fail without Pillow." >&2
        echo "  Fix: install Pillow for that Python, or put a Python with Pillow first on PATH." >&2
        return 2
    fi

    # ── Derived assets (advisory; public trees legitimately lack them) ─────
    if ! bash "$root/scripts/check-derived-assets.sh" --quiet >/dev/null 2>&1; then
        derived_total=0
        derived_present=0
        if [ -f "$root/assets/originals/expected.sha256" ]; then
            while IFS= read -r line; do
                case "$line" in ''|'#'*) continue ;; esac
                derived_total=$((derived_total + 1))
                [ -f "$root/${line##*  }" ] && derived_present=$((derived_present + 1))
            done < "$root/assets/originals/expected.sha256"
        fi
        echo "check-phase preflight: WARN derived assets missing (${derived_present}/${derived_total} present)." >&2
        echo "  Run 'make assets-from-game' (needs your game.love) to enable art-dependent checks;" >&2
        echo "  those checks will report NOT JUDGED until then." >&2
    fi

    # ── Integration ref freshness ──────────────────────────────────────────
    local gh_ref or_ref gh_url
    gh_ref="$(git -C "$dir" rev-parse --verify --quiet refs/remotes/github/main 2>/dev/null || true)"
    or_ref="$(git -C "$dir" rev-parse --verify --quiet refs/remotes/origin/main 2>/dev/null || true)"
    if [ -n "${PSP_LATRO_REF:-}" ]; then
        if ! git -C "$dir" rev-parse --verify --quiet "$PSP_LATRO_REF" >/dev/null 2>&1; then
            echo "check-phase preflight: WARN stale refs — PSP_LATRO_REF='$PSP_LATRO_REF' does not resolve." >&2
            echo "  Ref-comparing checks (e.g. check-suite-erosion) may skip or fail; fix the ref or unset PSP_LATRO_REF." >&2
        fi
    elif [ -n "$gh_ref" ] && [ -n "$or_ref" ] && [ "$gh_ref" != "$or_ref" ]; then
        if ! gh_url="$(git -C "$dir" remote get-url github 2>/dev/null)"; then
            echo "check-phase preflight: WARN stale refs — github/main (${gh_ref:0:8}) is not a configured remote and differs from origin/main (${or_ref:0:8})." >&2
            echo "  Using PSP_LATRO_REF=origin/main for ref-comparing checks this phase; run 'git fetch origin' or remove stale refs to silence this." >&2
            export PSP_LATRO_REF=origin/main
        else
            echo "check-phase preflight: WARN stale refs — github/main (${gh_ref:0:8}) and origin/main (${or_ref:0:8}) differ." >&2
            echo "  Ref-comparing checks use github/main unless PSP_LATRO_REF is set; fetch/align the refs to avoid stale comparisons." >&2
        fi
    elif [ -z "$gh_ref" ] && [ -n "$or_ref" ]; then
        echo "check-phase preflight: WARN stale refs — github/main is missing; using PSP_LATRO_REF=origin/main for ref-comparing checks." >&2
        export PSP_LATRO_REF=origin/main
    elif [ -z "$gh_ref" ] && [ -z "$or_ref" ]; then
        echo "check-phase preflight: WARN stale refs — neither github/main nor origin/main resolves." >&2
        echo "  Run 'git fetch <remote>' so ref-comparing checks can judge the integration line." >&2
    fi
    return 0
}

if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    check_phase_preflight
    exit $?
else
    check_phase_preflight
fi
