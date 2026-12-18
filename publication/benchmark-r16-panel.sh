#!/usr/bin/env bash
# Repeat the R16 release caps in series. A subset is a smoke test and
# deliberately returns 3 for incomplete coverage. Never pool endpoints.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r16-panel: $*" >&2; exit 1; }
(( $# >= 2 )) || die 'usage: benchmark-r16-panel.sh LARCH3 NEW_DIR [CASE ...]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$here/benchmark-r16-release.sh
bin=$(realpath -e -- "$1")
[[ -x $bin && -f $bin ]] || die 'expected an executable'
out=$(realpath -m -- "$2")
shift 2
if (( ! $# )); then set -- d{1..10} Startmat; fi
mkdir -- "$out"
sha=$(sha256sum < "$bin" | cut -d' ' -f1)
declare -a dirs=()
for id in "$@"; do
    [[ $id =~ ^(d([1-9]|10)|Startmat)$ ]] || die "bad case $id"
    dir=$out/$id
    caps=$(awk -F '\t' -v id="$id" '$1==id{print $4,$5,$6,$7,$8; ++n} END{if(n!=1)exit 1}' "$here/R16-repeat-runs.tsv")
    read -r seconds threads memory production checking <<< "$caps"
    "$tool" run "$bin" "$id" "$dir" "$seconds" "$threads" "$memory" "$production" "$checking" > "$out/$id.log"
    [[ $(tail -n1 "$dir/run.tsv" | cut -f3) == "$sha" ]] || die 'executable changed during panel'
    tail -n1 "$dir/run.tsv" | cut -f1,15-20
    dirs+=("$dir")
done
rc=0
"$tool" strict "$out/report" "${dirs[@]}" > "$out/launch.log" || rc=$?
(( rc == 0 || rc == 3 )) || die "collection error $rc"
"$here/benchmark-r16-latest.sh" "$here/R16.tsv" "$out/report" "$out/latest" > "$out/latest.log"
cat "$out/report/summary.tsv" "$out/latest/summary.tsv"
(( rc == 0 )) || exit 3
awk -F '\t' 'NR==2 && $1==11 && $8==11{ok=1} END{exit ok?0:3}' "$out/latest/summary.tsv"
