#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
./build.sh
if [[ "${VITA_PRESET:-vita}" == vita-release ]]; then vpk=build/release/game.vpk; else vpk=build/vita/game.vpk; fi
exec python3 tools/deploy.py --vpk "$vpk" "$@"
