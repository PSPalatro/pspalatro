#!/usr/bin/env bash
# Git-ref issue leases (#1454). Python keeps JSON/time/error handling portable.
set -euo pipefail
exec python3 "$(dirname "${BASH_SOURCE[0]}")/lib/issue_lease.py" "$@"
