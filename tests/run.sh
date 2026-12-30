#!/usr/bin/env bash
# Local test harness: syntax checks + real-code tests for main.js and install.sh.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
node --check "$root/motion/dmtmotion/contents/code/main.js"
bash -n "$root/install.sh"
node "$root/tests/veil-climb.test.js"
bash "$root/tests/install-link-entry.test.sh"
node "$root/tests/veil-benchmark.js"
echo "All tests passed."
