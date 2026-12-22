#!/usr/bin/env bash
# Build the PS Vita package (build/<preset>/game.vpk).
#
#   ./build.sh               RelWithDebInfo (preset "vita", default)
#   ./build.sh --release     Release        (preset "vita-release")
#   ./build.sh --debug       Debug, -O0     (preset "vita-debug")
#   ./build.sh --target APP  game (default), shader_baker, graphics_probe, platform_probe, blitz_probe, or aniso_probe
#   ./build.sh --clean ...   delete build/<preset> first (this also rebuilds the converted assets)
#   ./build.sh --verbose ... show full compiler command lines
#
# The game target also runs the asset pipeline (python3 tools/assets build --out build/<preset>/assets,
# cached on input hashes and tool versions); it needs python3 with Pillow and ffmpeg (no fallback).
# The other targets do not touch it.
#
# Environment: VITASDK (default $HOME/vitasdk), VITA_PRESET (overridden by the flags above).
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

die() { printf '[ERROR] %s\n' "$*" >&2; exit 1; }
warn() { printf '[WARN] %s\n' "$*" >&2; }
usage() { sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "${BASH_SOURCE[0]}"; }

preset="${VITA_PRESET:-vita}"
clean=0
target=game
deploy=0
build=1
vpk_override=
usb=()
verbose=()
if [[ ${1:-} == --deploy ]]; then
    deploy=1
    shift
fi
while (($#)); do
    case "$1" in
        --target)
            [[ $# -ge 2 ]] || die "--target needs an app name."
            target=$2; shift ;;
        --drive|--root|--vpk)
            ((deploy)) && [[ $# -ge 2 ]] || die "$1 needs deploy.sh and a value."
            if [[ $1 == --vpk ]]; then vpk_override=$2; else usb+=("$1" "$2"); fi
            shift ;;
        --no-build) ((deploy)) || die "Use --no-build with deploy.sh."; build=0 ;;
        --install) ((deploy)) || die "Use --install with deploy.sh."; usb+=("$1") ;;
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

dir="build/$preset"
case "$target" in
    game) package_dir="$dir" ;;
    shader_baker|graphics_probe) package_dir="$dir/tools/graphics_probe" ;;
    platform_probe) package_dir="$dir/tools/platform_probe" ;;
    blitz_probe) package_dir="$dir/tools/blitz_probe" ;;
    aniso_probe) package_dir="$dir/tools/aniso_probe" ;;
    *) die "Unknown target '$target'. Choose game, shader_baker, graphics_probe, platform_probe, blitz_probe or aniso_probe." ;;
esac
vpk="${vpk_override:-$package_dir/$target.vpk}"
if ((!build)); then
    ((clean == 0)) || die "--clean and --no-build cannot be combined."
    exec python3 tools/deploy.py --vpk "$vpk" "${usb[@]}"
fi

export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"

# --- Prerequisites --------------------------------------------------------------------------
[[ -f "$VITASDK/share/vita.toolchain.cmake" ]] || die "VitaSDK not found at $VITASDK. Install it or export VITASDK."
command -v arm-vita-eabi-gcc >/dev/null || die "arm-vita-eabi-gcc not found in $VITASDK/bin."
for tool in cmake ninja unzip python3 git; do
    command -v "$tool" >/dev/null || die "'$tool' is required (Ubuntu packages: cmake ninja-build unzip python3 git)."
done
if [[ $target == game ]]; then
    # The asset pipeline (tools/assets) has no fallback: stop here with a clear message (D-015).
    python3 -c 'import PIL' 2>/dev/null || die "Python Pillow is required by the asset pipeline (Ubuntu: sudo apt install python3-pil)."
    for tool in ffmpeg ffprobe; do
        command -v "$tool" >/dev/null || die "'$tool' is required by the asset pipeline (Ubuntu: sudo apt install ffmpeg)."
    done
fi
cmake_version="$(cmake --version | awk 'NR==1 {print $3}')"
printf '3.21.0\n%s\n' "$cmake_version" | sort -V -C || die "CMake >= 3.21 required for presets (found $cmake_version)."
if [[ "$PWD" =~ [[:space:]] || "$VITASDK" =~ [[:space:]] ]]; then
    die "Project and SDK paths must not contain spaces (VitaSDK packaging macro limitation)."
fi
case "$PWD" in
    /mnt/[a-zA-Z]/*) warn "Project is on a Windows drive ($PWD). Builds are much slower there; prefer a path under ~/." ;;
esac

# --- Build ----------------------------------------------------------------------------------
git submodule update --init -- third_party/vitaGL
if ((clean)); then
    rm -rf -- "$dir"
fi
# All targets share the same pinned library and cache. Only the selected VPK is built.
cmake --preset "$preset" -DVITA_GRAPHICS_PROBE=ON -DVITA_PLATFORM_PROBE=ON -DVITA_BLITZ_PROBE=ON -DVITA_ANISO_PROBE=ON
cmake --build --preset "$preset" --target "$target.vpk-vpk" --parallel "$(nproc)" "${verbose[@]}"

unzip -tq "$vpk" >/dev/null || die "$vpk failed the zip integrity check."
printf '[OK] %s/%s (%s)\n' "$PWD" "$vpk" "$(du -h "$vpk" | cut -f1)"
printf '[OK] Unstripped ELF for addr2line: %s/%s/%s.elf\n' "$PWD" "$package_dir" "$target"
if ((deploy)); then
    exec python3 tools/deploy.py --vpk "$vpk" "${usb[@]}"
fi
