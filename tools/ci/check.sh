#!/usr/bin/env bash
# The checks of AGENTS.md "Build, test, verify", in one command (D-147). GitHub Actions runs this on every
# pull request and push to main; a cloud session runs it after tools/ci/cloud_setup.sh.
#
#   tools/ci/check.sh            reference checksums, tool tests, asset inventory, clean game build,
#                                no project warnings, package listing
#   tools/ci/check.sh --no-build everything except the build
#
# Needs VITASDK (default ~/vitasdk, installed by tools/ci/install_vitasdk.py), python3 with Pillow, ffmpeg.
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.."
build=1
[[ ${1:-} == --no-build ]] && build=0

step() { printf '\n=== %s\n' "$*"; }

step "reference/ untouched"
(cd reference/original && sha256sum -c --quiet SHA256SUMS)
echo "[OK] reference/original/SHA256SUMS"

step "tool tests"
python3 -m unittest discover -s tests

step "asset inventory"
python3 tools/asset_inventory.py

((build)) || exit 0

step "clean game build"
mkdir -p build
./build.sh --clean 2>&1 | tee build/ci-build.log
# Project warnings only: third_party/ and the SDK may warn, our sources must not.
if grep -E '(^|/)(src|tools|cmake)/[^ :]+:[0-9]+(:[0-9]+)?: warning:' build/ci-build.log; then
    echo "[ERROR] project warnings (listed above)" >&2
    exit 1
fi
echo "[OK] no project warnings"

step "package contents"
unzip -l build/vita/game.vpk | tail -n 3
