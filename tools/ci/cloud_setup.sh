#!/usr/bin/env bash
# Prepare a Claude Code cloud session to build the game (D-147). The Default cloud environment's setup
# script runs this for every new container:
#
#   if [ -d scp087b-stairway-to-vita ]; then bash scp087b-stairway-to-vita/tools/ci/cloud_setup.sh; fi
#
# Installs the pinned VitaSDK into ~/vitasdk (the default of build.sh), the host tools of the asset pipeline
# if missing, and the vitaGL submodule. Idempotent; safe to run by hand: bash tools/ci/cloud_setup.sh
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"

missing=()
command -v ffmpeg >/dev/null || missing+=(ffmpeg)
python3 -c 'import PIL' 2>/dev/null || missing+=(python3-pil)
for t in cmake ninja unzip git make; do
    command -v "$t" >/dev/null || missing+=("$([[ $t == ninja ]] && echo ninja-build || echo "$t")")
done
if ((${#missing[@]})); then
    apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq "${missing[@]}"
fi

python3 "$repo/tools/ci/install_vitasdk.py" --dest "${VITASDK:-$HOME/vitasdk}"
git -C "$repo" submodule update --init -- third_party/vitaGL
echo "[OK] cloud session ready: ./build.sh builds the game, tools/ci/check.sh runs every check"
