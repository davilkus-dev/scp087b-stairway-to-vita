#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
if [[ ! -f "$VITASDK/share/vita.toolchain.cmake" ]]; then
    echo "[ERROR] VitaSDK not found at $VITASDK. Set VITASDK." >&2; exit 1
fi
if [[ "$PWD" =~ [[:space:]] || "$VITASDK" =~ [[:space:]] ]]; then
    echo '[ERROR] Use a WSL project and SDK path without spaces (VitaSDK packager limitation).' >&2; exit 1
fi
preset="${VITA_PRESET:-vita}"
cmake --preset "$preset"
cmake --build --preset "$preset" --parallel "$(nproc)"
if [[ "$preset" == vita-release ]]; then dir=build/release; else dir=build/vita; fi
unzip -t "$dir/game.vpk" >/dev/null
printf '[OK] %s/%s/game.vpk\n' "$PWD" "$dir"
