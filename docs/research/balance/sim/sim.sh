#!/usr/bin/env bash
# The balance simulator (docs/research/BALANCE.md, section E). Host tool for research only: not part of the game or its build.
#   sim.sh build                                          converts the meshes, compiles the game with the sim's players (about 1 minute)
#   sim.sh enc <ACT> <player:n,...> <first seed> [k=v..]  one encounter alone, e.g. sim.sh enc LIGHTS novice:64,average:64 10000 lights_fair=3
#   sim.sh run <upper|lower|second> <player> <n> <seed> <stop floor> [k=v..]     whole runs (stop floors 51, 127, 163)
#   sim.sh learn <section> <n> <seed> <stop floor> [k=v..]                       a newcomer who tries again and remembers
#   sim.sh any <ACT> <n> <seed> [tries=12]                is there any play that survives, per map
#   sim.sh tool <conn|dead|bottle|end1|valid|freq|enc|phys|seal|spawn|stuck> [args]          the small tools; the first line of each t_*.cpp says what it does
# Players: novice (first-time), average, expert (experienced), perfect. k=v: rebalanced=1 and the field names of the game's
# table (src/game/balance.h; default: the classic column), see tune.h; proposal.txt = the rebalanced column, harder.txt = the harder set.
# Output goes to $SIM_OUT (default /tmp/scp-balance-sim), nothing is written to the repository.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); root=$(cd "$here/../../../.." && pwd); out=${SIM_OUT:-/tmp/scp-balance-sim}
export here root out
flags="-std=c++17 -O3 -march=native -ffp-contract=off -w -I$out/overlay -I$here/shim -I$here -I$root/src"; export flags
one() { local o="$out/obj/$(echo "${1#$root/}" | tr / _).o" s=$1; local rel=${1#$root/src/}; [ -f "$out/overlay/$rel" ] && s="$out/overlay/$rel"; g++ $flags -c "$s" -o "$o"; }
export -f one
case ${1:-} in
build)
    mkdir -p "$out/assets/memo" "$out/obj" "$out/bin"
    [ -f "$out/assets/meshes.txt" ] || python3 "$here/gen_assets.py" "$out/assets"
    python3 "$here/mkoverlay.py" "$out/overlay"; rm -f "$out"/obj/*.o
    common=(core.cpp shim/host_platform.cpp nav.cpp agent.cpp lab.cpp tune.cpp ending.cpp); mains=(labmain.cpp $(cd "$here" && ls t_*.cpp))
    { sed "s#^#$root/#" "$here/sources.txt"; printf "$here/%s\n" "${common[@]}" "${mains[@]}"; } | xargs -P"$(nproc)" -I{} bash -c 'one {}'
    obj() { echo "$out/obj/$(echo "${1#$root/}" | tr / _).o"; }
    shared=(); while read -r f; do shared+=("$(obj "$root/$f")"); done < "$here/sources.txt"; for f in "${common[@]}"; do shared+=("$(obj "$here/$f")"); done
    for m in "${mains[@]}"; do g++ "$(obj "$here/$m")" "${shared[@]}" -o "$out/bin/$(basename "$m" .cpp)" -lpthread; done
    echo "built in $out/bin" ;;
enc) a=$2 p=$3 s=$4; shift 4; "$out/bin/labmain" enc "$out/assets" "$a" "$p" 1 "$s" "$@"; python3 "$here/memo.py" "$out/assets" >/dev/null ;;
any) a=$2 n=$3 s=$4; shift 4; "$out/bin/labmain" any "$out/assets" "$a" perfect "$n" "$s" "$@" ;;
run) x=$2 p=$3 n=$4 s=$5 e=$6; shift 6; "$out/bin/labmain" run "$out/assets" "$x" "$p" "$n" "$s" "$e" "$@" ;;
learn) x=$2 n=$3 s=$4 e=$5; shift 5; "$out/bin/labmain" learn "$out/assets" "$x" novice "$n" "$s" "$e" "$@" ;;
tool) t=$2; shift 2; "$out/bin/t_$t" "$out/assets" "$@" ;;
*) sed -n '2,12p' "${BASH_SOURCE[0]}"; exit 1 ;;
esac
