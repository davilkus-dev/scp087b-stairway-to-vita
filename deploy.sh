#!/usr/bin/env bash
# Build, then copy the package to a Vita exposed over VitaShell USB mode (SD2Vita as ux0).
# Read docs/DEPLOYMENT.md first; close the game on the Vita before running this.
#
#   ./deploy.sh                    build (default preset) + deploy, Windows drive auto-detected
#   ./deploy.sh --release          build/deploy the Release preset (--debug for Debug)
#   ./deploy.sh --no-build         deploy the existing VPK without rebuilding
#   ./deploy.sh --drive E:         explicit Windows drive letter
#   ./deploy.sh --root /mnt/e      already-mounted ux0 root
#   ./deploy.sh --install          always stage the VPK for a VitaShell install
#
#   ./deploy.sh --target graphics_probe --debug   deploy one developer app
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

usage() { sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "${BASH_SOURCE[0]}"; }

for arg in "$@"; do
    case "$arg" in -h|--help) usage; exit 0 ;; esac
done
exec ./build.sh --deploy "$@"
