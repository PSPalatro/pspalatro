#!/usr/bin/env bash
set -euo pipefail
PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR"

echo "Step 1: clean build"
make clean && make

echo "Step 2: host tests"
make -C tests/unit run

echo "Step 3: reachability guard"
python3 scripts/check-test-reachability.py

echo "Step 4: asset pipeline"
bash scripts/check-assets.sh
python3 scripts/check-asset-pipeline.py

echo "Step 5: release hash"
sha256sum EBOOT.PBP

echo "Release verification complete."
