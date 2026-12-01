#!/usr/bin/env bash
# Build the PS Vita package (build/<preset>/game.vpk).
#
#   ./build.sh               RelWithDebInfo (preset "vita", default)
#   ./build.sh --release     Release        (preset "vita-release")
#   ./build.sh --debug       Debug, -O0     (preset "vita-debug")
#   ./build.sh --clean ...   delete build/<preset> first
#   ./build.sh --verbose ... show full compiler command lines
#
# Environment: VITASDK (default $HOME/vitasdk), VITA_PRESET (overridden by the flags above).
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

die() { printf '[ERROR] %s\n' "$*" >&2; exit 1; }
warn() { printf '[WARN] %s\n' "$*" >&2; }
usage() { sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "${BASH_SOURCE[0]}"; }

preset="${VITA_PRESET:-vita}"
clean=0
verbose=()
while (($#)); do
    case "$1" in
        -r|--release) preset=vita-release ;;
        -d|--debug) preset=vita-debug ;;
        -c|--clean) clean=1 ;;
        -v|--verbose) verbose=(--verbose) ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; die "Unknown option: $1" ;;
    esac
    shift
done
case "$preset" in
    vita|vita-release|vita-debug) ;;
    *) die "Unknown preset '$preset' (expected vita, vita-release or vita-debug)." ;;
esac

export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"

# --- Prerequisites --------------------------------------------------------------------------
[[ -f "$VITASDK/share/vita.toolchain.cmake" ]] || die "VitaSDK not found at $VITASDK. Install it or export VITASDK."
command -v arm-vita-eabi-gcc >/dev/null || die "arm-vita-eabi-gcc not found in $VITASDK/bin."
for tool in cmake ninja unzip; do
    command -v "$tool" >/dev/null || die "'$tool' is required (Ubuntu: sudo apt install cmake ninja-build unzip)."
done
cmake_version="$(cmake --version | awk 'NR==1 {print $3}')"
printf '3.21.0\n%s\n' "$cmake_version" | sort -V -C || die "CMake >= 3.21 required for presets (found $cmake_version)."
if [[ "$PWD" =~ [[:space:]] || "$VITASDK" =~ [[:space:]] ]]; then
    die "Project and SDK paths must not contain spaces (VitaSDK packaging macro limitation)."
fi
case "$PWD" in
    /mnt/[a-zA-Z]/*) warn "Project is on a Windows drive ($PWD). Builds are much slower there; prefer a path under ~/." ;;
esac

# --- Build ----------------------------------------------------------------------------------
dir="build/$preset"
if ((clean)); then
    rm -rf -- "$dir"
fi
cmake --preset "$preset"
cmake --build --preset "$preset" --parallel "$(nproc)" ${verbose[@]+"${verbose[@]}"}

vpk="$dir/game.vpk"
unzip -tq "$vpk" >/dev/null || die "$vpk failed the zip integrity check."
printf '[OK] %s/%s (%s)\n' "$PWD" "$vpk" "$(du -h "$vpk" | cut -f1)"
printf '[OK] Unstripped ELF for addr2line: %s/%s/game.elf\n' "$PWD" "$dir"
