#!/usr/bin/env bash
# Expand all B27 states in memory and stream a common snapshot to three
# independent readers. Inputs have already been authenticated by the driver.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
out=$1
obs=$2
grammar=$3
total=$4

build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}

build b26_distance_check check
build b20_distance_pair pair
build b26_distance_adjacent grouped
build b20_distance_volume volume
full="$out/full"
mkdir "$full"
ln -s /dev/stdout "$full/cache.bin"
trap 'rm -f -- "$full/cache.bin" "$full/cache.zst"' EXIT
time "$out/check" "$obs" "$grammar" "$total" "$full" 2>"$full/envelope.log" | zstd -q --single-thread -1 -c >"$full/cache.zst"
ln -sfn /dev/stdin "$full/cache.bin"
volume() {
    zstd -q -dc "$full/cache.zst" | {
        "$out/volume" "$full" "$total" >"$full/volume.tsv"
        cat >/dev/null
    }
}
available=0
if [[ -r /proc/meminfo ]]; then
    available=$(awk '/^MemAvailable:/{print $2}' /proc/meminfo)
fi
volume_pid=
if [[ ${B28_SERIAL:-0} == 0 ]] && (( available > 30*1024*1024 )); then
    volume &
    volume_pid=$!
fi
time zstd -q -dc "$full/cache.zst" | "$out/pair" "$full" 2>"$full/pair.log"
if [[ $volume_pid ]]; then wait "$volume_pid"; else time volume; fi
time zstd -q -dc "$full/cache.zst" | {
    "$out/grouped" "$obs" "$full" >"$full/adjacent.tsv" 2>"$full/adjacent.log"
    cat >/dev/null
}
