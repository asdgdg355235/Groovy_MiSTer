#!/usr/bin/env bash
set -euo pipefail
# Materialize each variant separately: the overlay's object names do not include _AF_XDP.
root=$(cd "$(dirname "$0")" && pwd)
pin=0272823a66cb7c601256406a2e80e8c6b2e93e13
out=${1:?Usage: build-component.sh output-directory}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
git clone -q --no-checkout "${MAIN_SOURCE:-https://github.com/psakhis/Main_MiSTer.git}" "$tmp/base"
export SOURCE_DATE_EPOCH=$(git -C "$tmp/base" show -s --format=%ct "$pin")
for variant in 0 1; do
    src="$tmp/src-$variant"
    mkdir "$src"
    git -C "$tmp/base" archive "$pin" | tar -x -C "$src"
    cp -a "$root/src/." "$src/"
    target=MiSTer_groovy
    if [[ $variant == 1 ]]; then target+=_XDP; fi
    rm -f "$src/$target"
    make -C "$src" -j"${JOBS:-4}" BASE="${CROSS_COMPILE:-arm-none-linux-gnueabihf}" _AF_XDP=$variant "$target"
    install -m755 "$src/$target" "$out/$target"
done
