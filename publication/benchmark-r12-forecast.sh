#!/usr/bin/env bash
# Read-only audit of a frozen R11 archive. The wrapper exits before discovery.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
die() { echo "r12 forecast: $*" >&2; exit 1; }
(($#==2 || $#==3)) || die "usage: $0 R11 NEW_DIR [EXTRA_TSV]"
r=$(realpath -e -- "$1")
mkdir -- "$2"
d=$(realpath -e -- "$2")
b=$r/verified/build
targets=$here/../docs/atg/horizons_intervals.tsv
cache=${FORECAST_CACHE:-}
if [[ -n $cache ]]; then
    cache=$(realpath -e -- "$cache")
    (cd "$cache" && sha256sum --quiet -c panel.sha256)
fi
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
sha() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(sha "$r/SHA256SUMS") == 0fdb9511e5fa330bedb3ec03608a8ab58a92e39af4d3aad549053f6f7cb3f57a ]] || die 'wrong R11 manifest'
sha256sum -- "$r/SHA256SUMS" "$targets" "$here"/{benchmark-r12-forecast.sh,benchmark-r12-forecast-export.cpp,bench-json.awk,benchmark-banks.object.awk} > "$d/inputs.sha256"
tab name case parent child > "$d/plan.tsv"
for x in 1 3 4; do
    tab short$x d$x "$r/panel/base$x/seed" "$r/panel/base$x/none/run"
    tab long$x d$x "$r/completion/d$x/parent" "$r/completion/d$x/control/run"
done >> "$d/plan.tsv"
tab early7 d7 "$r/main/control7/seed" "$r/main/control7/none/run" >> "$d/plan.tsv"
for x in 7 7b 10; do
    for a in none same frozen refit integer; do
        tab held${x}_$a d${x%b} "$r/descendants/held$x/seed" "$r/descendants/held$x/$a/run"
    done
done >> "$d/plan.tsv"
if (($#==3)); then
    sha256sum -- "$3" >> "$d/inputs.sha256"
    cat -- "$3" >> "$d/plan.tsv"
fi
awk -F '\t' 'NF!=4 || $1!~/^[[:alnum:]_-]+$/ || seen[$1]++ {exit 1}
    NR==1 {next}
    $2!~/^d([1-9]|10)$/ || $3!~/^\// || $4!~/^\// {exit 1}' "$d/plan.tsv" || die "bad plan"
cd "$b"
obj=CMakeFiles/larch3.dir/tools/larch3_production.cpp.o
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_{io,memory}.a ckit/libckit_{grammar,core}.a)
symbol=$(nm -u CMakeFiles/larch3_runtime.dir/src/topology_certify_wide.cpp.o | awk '/14load_discovery/{print $2}')
[[ $symbol =~ ^_Z[A-Za-z0-9_]+$ ]] || die 'missing load_discovery'
read -ra flags < <(ninja -t commands larch3 | awk '/ -c .*topology_certify_discovery_state.cpp$/ {sub(/ -MD .*/,"");print}')
"${flags[@]}" -I"$r/native/src" "-DREADER=\"$symbol\"" -o "$d/reader.o" -c "$here/benchmark-r12-forecast-export.cpp"
"${flags[0]}" -Wl,--gc-sections -nodefaultlibs "-Wl,--wrap=$symbol" "$obj" "$d/reader.o" "${libs[@]}" -lgcc -lc -o "$d/reader"
sha256sum -- "$d"/{reader,plan.tsv} "$b/$obj" "${libs[@]/#/"$b/"}" >> "$d/inputs.sha256"
mkdir "$d/banks"
cd "$d"
if [[ -n $cache ]]; then
    cmp -- reader "$cache/reader"
    sha256sum -- "$cache/panel.sha256" >> inputs.sha256
fi
tab state rows_path state_work rss_kib user_us sys_us elapsed_ns > extraction.tsv
tab name case parent child work verify_work > panel.tsv
capture() {
    local dir=$1 closure=$2 key t0 t1 actual file receipt=$1
    for file in "$dir"/{proof.txt,source.pb,discovery.bin}; do
        actual=$(sha "$file")
        if [[ $file == "$r/"* ]]; then
            [[ $(awk -v path="./${file#"$r"/}" '$2==path{print $1}' "$r/SHA256SUMS") == "$actual" ]] || die "changed $file"
        fi
        printf '%s  %s\n' "$actual" "$file" >> inputs.sha256
    done
    key=$actual
    captured=$key
    if [[ -s banks/$key ]]; then return; fi
    if [[ -n $cache && -s $cache/banks/$key ]]; then
        awk -v k="$key" '$1==k {print; ++n} END{if(n!=1)exit 1}' "$cache/extraction.tsv" >> extraction.tsv
        cp -- "$cache/banks/$key" "banks/$key"
        [[ $(sha "banks/$key") == "$(awk -v k="banks/$key" '$2==k{print $1}' "$cache/panel.sha256")" ]] || die 'cache changed'
        return
    fi
    echo "checking $dir" >&2
    t0=$(date +%s%N)
    # A closed receipt returns before loading discovery state. Reconstruct
    # that child on its open parent's verified premise catalog instead.
    # The native digest checks every resulting coefficient and paid row.
    if [[ $closure == true ]]; then
        receipt=$d/parent-$key
        mkdir "$receipt"
        cp -- "$parent"/{proof.txt,source.pb} "$dir/discovery.bin" "$receipt/"
    fi
    FORECAST_BANK="$d/banks/$key" PATH=/nonexistent "$d/reader" certify --resume "$receipt" --restore rows \
        --out "$d/stage-$key" --seconds 600 --work 120000000000 --verify-work 120000000000 --memory-mib 8192 \
        > "$key.out" 2> "$key.cost" || die "could not restore $dir"
    t1=$(date +%s%N)
    [[ -s banks/$key ]] && awk 'NF!=4{exit 1}END{if(NR!=1)exit 1}' "$key.cost" || die "bad capture $dir"
    tab "$key" "$dir" "$(cat "$key.cost")" "$((t1-t0))" >> extraction.tsv
}
while IFS=$'\t' read -r name id parent child; do
    [[ $name != name ]] || continue
    file=$child/RESULT.json
    if [[ $file == "$r/"* ]]; then
        [[ $(awk -v path="./${file#"$r"/}" '$2==path{print $1}' "$r/SHA256SUMS") == "$(sha "$file")" ]] || die "changed $file"
    fi
    sha256sum -- "$file" >> inputs.sha256
    read -r ok raw prior proof work verify closed obs ref < <(awk -v keys='verified source_sha256 prior_proof_sha256 proof_sha256 work verify_work globally_optimal observations_sha256 reference_sha256' -f "$here/bench-json.awk" "$file")
    [[ $(awk -v x="$id" '$1==x{print $7,$8}' "$targets") == "$obs $ref" ]] || die "wrong dataset $name"
    read -r restored saved < <(awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$file" |
        awk -v keys='restored checkpointed' -f "$here/bench-json.awk")
    [[ $ok == true && $restored == true && $saved == true && $(sha "$parent/source.pb") == "$raw" &&
       $(sha "$child/source.pb") == "$raw" && $(sha "$parent/proof.txt") == "$prior" &&
       $(sha "$child/proof.txt") == "$proof" ]] || die "broken ancestry $name"
    capture "$parent" false
    seed=$captured
    capture "$child" "$closed"
    tab "$name" "$id" "$seed" "$captured" "$work" "$verify" >> panel.tsv
done < plan.tsv
sha256sum --quiet -c inputs.sha256
sha256sum -- reader banks/* extraction.tsv panel.tsv inputs.sha256 > panel.sha256
