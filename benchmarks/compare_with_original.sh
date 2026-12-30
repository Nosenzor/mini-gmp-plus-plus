#!/bin/sh
# Compares the speed of this fork with Bruno Levy's version it starts from,
# and prints the "Speed" table of the README.
#
#   benchmarks/compare_with_original.sh [extra cmake options]
#
# Needs a git clone that contains the baseline commit, CMake, a C and C++
# compiler and, unless -DMINI_GMP_ENABLE_SIMD=OFF is given, xsimd.  Linux and
# macOS.  BASELINE and CC can be set in the environment.
set -eu

BASELINE=${BASELINE:-e861772645e09ecea53ec4f990fd7ef381a97a07}
CC=${CC:-cc}
export CC
root=$(cd "$(dirname "$0")/.." && pwd)
src=$root/benchmarks/compare_with_original.c

git -C "$root" cat-file -e "$BASELINE^{commit}" 2>/dev/null || {
    echo "Commit $BASELINE is missing: use a full clone (git fetch --unshallow)." >&2
    exit 1
}

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

mkdir "$work/src-orig"
git -C "$root" archive "$BASELINE" | tar -x -C "$work/src-orig"

echo "Building both libraries..." >&2
cmake -S "$work/src-orig" -B "$work/build-orig" -DCMAKE_BUILD_TYPE=Release "$@" >"$work/log" 2>&1 &&
    cmake --build "$work/build-orig" >>"$work/log" 2>&1 &&
    cmake -S "$root" -B "$work/build-fork" -DCMAKE_BUILD_TYPE=Release "$@" >>"$work/log" 2>&1 &&
    cmake --build "$work/build-fork" --target mini-gmp-plus-plus >>"$work/log" 2>&1 || {
    cat "$work/log" >&2
    exit 1
}

# build <output> <headers> <library dir> <library> [compiler flags]
# -lm: the fork's library calls sqrt() but, built without SIMD, does not link
# the math library itself.
build() {
    out=$1 inc=$2 dir=$3 lib=$4
    shift 4
    "$CC" -O2 "$@" -I"$inc" "$src" -o "$work/$out" -L"$dir" -l"$lib" -lm -Wl,-rpath,"$dir"
}
build orig "$work/src-orig" "$work/build-orig" mini-gmp-plus
build fork "$root" "$work/build-fork" mini-gmp-plus-plus
build fused "$root" "$work/build-fork" mini-gmp-plus-plus -DFUSED

# Interleave the three programs, so that a slow spell of the machine does not
# fall on only one of them.
echo "Running (best of 10)..." >&2
for i in 1 2 3 4 5 6 7 8 9 10; do
    for v in orig fork fused; do
        "$work/$v" >"$work/out"
        sed "s/^/$v /" "$work/out" >>"$work/results"
    done
done

awk '
{
    key = $1 SUBSEP $2
    if (!(key in best) || $3 + 0 < best[key]) best[key] = $3 + 0
    if (!($2 in sum)) { sum[$2] = $4; order[++n] = $2 }
    else if (sum[$2] != $4) { printf "Results differ for %s\n", $2; bad = 1 }
}
function ns(x) { return sprintf(x < 10 ? "%.1f" : "%.0f", x) }
function cell(v, k) {
    if (!((v SUBSEP k) in best)) return ""
    return sprintf("%s (%.1fx)", ns(best[v, k]), best["orig", k] / best[v, k])
}
END {
    if (bad) exit 1
    print "| Kernel and input bits | Original (ns) | Fork, same calls | Fork, fused functions |"
    print "|---|---:|---:|---:|"
    for (i = 1; i <= n; i++) {
        k = order[i]
        printf "| %s | %s | %s | %s |\n", k, ns(best["orig", k]), cell("fork", k), cell("fused", k)
    }
}' "$work/results"
