#!/usr/bin/env bash
# check-toolchain-env.sh — report PSP toolchain presence as environment status (#2370).
#
# A missing PSP toolchain is an environment result, not a code-gate failure:
# this script ALWAYS exits 0 and reports what it found as JSON. Callers gate
# on the `status` field (`ok` vs `env-missing`), never on the exit code.
#
# Usage:
#   scripts/check-toolchain-env.sh
#
# Output:
#   {"psp_config_on_path":true,"pspsdk_path":"/usr/local/pspdev/psp/sdk","status":"ok"}
#   {"psp_config_on_path":false,"pspsdk_path":null,"status":"env-missing"}

set -euo pipefail

if command -v psp-config >/dev/null 2>&1; then
  sdk_path="$(psp-config --pspsdk-path 2>/dev/null || true)"
  if [ -n "${sdk_path}" ]; then
    escaped="$(printf '%s' "${sdk_path}" | sed 's/\\/\\\\/g; s/"/\\"/g')"
    printf '{"psp_config_on_path":true,"pspsdk_path":"%s","status":"ok"}\n' "${escaped}"
  else
    printf '{"psp_config_on_path":true,"pspsdk_path":null,"status":"env-missing"}\n'
  fi
else
  printf '{"psp_config_on_path":false,"pspsdk_path":null,"status":"env-missing"}\n'
fi

exit 0
