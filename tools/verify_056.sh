#!/usr/bin/env bash
# Compare directly with 0.5.5. Identical route targets, budget and starts.
set -euo pipefail
cd "$(dirname "$0")/.."
exec bash tools/verify_055.sh "${1:-build/recheck-056}" "${2:-}" 056
