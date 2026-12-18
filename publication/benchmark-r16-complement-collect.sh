#!/usr/bin/env bash
# Independent checks on the two frozen R16.4 arms. Give this script the R15
# checker, not a binary with new recipes enabled. It sees just proof inputs.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r16-complement-collect: $*" >&2; exit 1; }
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r16-complement-collect.sh R15_CHECKER RUNS NEW_DIR [PREFIT]'
here=$(cd "$(dirname "$0")" && pwd)
verify=$(realpath -e -- "$1")
root=$(realpath -e -- "$2")
mkdir -- "$3"
dest=$(realpath -e -- "$3")
hash() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
keys='prior lower_bound upper_bound numerator denominator target_rows final_rows added new_paid pricing_work work verify_work peak_bytes'
extra='portable_tested portable_offered portable_width portable_violations portable_paid portable_work portable_limited'
menu='hint_vectors hint_pairs hint_triples mixed_changed mixed_vectors mixed_cover_n mixed_cover_d generation_work round_pivots round_pricing_work'
rotate='rotated evaluated rejected_floor rejected_return rejected_loss left right lost_rows lost_cuts lost_n lost_d return_rows return_hits return_ties return_n return_d return_work return_limited rescue_attempts rescue_hits rescue_n rescue_d rescue_work rescue_limited opening_work'
tab id arm $keys > "$dest/summary.tsv"
tab id $extra > "$dest/portable.tsv"
tab arm $menu > "$dest/contacts.tsv"
tab arm $rotate > "$dest/rotation.tsv"
prefit=()
candidate=$root/d1-portable/run/HISTORY.tsv
sha256sum -- "$verify" "$here"/benchmark-{r16-complement-audit.cpp,r16-complement-augment.cpp,r15-forecast-cover.hpp,r14-forecast-reader.hpp,r13-forecast-data.hpp} > "$dest/inputs.sha256"
for id in d1 d4; do
    cmp "$root/$id-control/inputs.sha256" "$root/$id-portable/inputs.sha256"
    case $id in
      d1) parent=29f327a3750ab6203e487e4e184cb5a6ae408fe6f0ed8a2c45ee29f0edce2820 ;;
      d4) parent=8f90a7a42f05b43215bbb37868deccb29a34ae00e91f0138921c1e2fd3e8013e ;;
    esac
    for arm in control portable; do
        name=$id-$arm
        d=$root/$name
        r=$d/result.json
        run=$d/run
        audit=$dest/$name
        mkdir "$audit"
        sha256sum -c "$d/inputs.sha256"
        if [[ $name == d1-portable && ! -d $run && -n ${4:-} ]]; then
            [[ ! -s $r && $(cat "$d/stderr") == "larch3: refit or verification limit reached" ]] ||
                die "unexpected portable failure"
            candidate=$(realpath -e -- "$4/menu.tsv")
            prefit=(--prefit)
            sha256sum -- "$candidate" "$4/stats.tsv" "$d/stderr" "$d/producer.cmd" >> "$dest/inputs.sha256"
            awk -F '\t' 'NR==2 && NF==8 {print "d1-prefit",$1,$2,$3,$4,"-",$5,$6; ++ok}
                END{if(ok!=1)exit 1}' OFS='\t' "$4/stats.tsv" >> "$dest/portable.tsv"
            awk -F '\t' 'BEGIN{OFS=FS} $1=="F" && $2==0 {$3=0}
                ($1=="M" || $1=="D" || $1=="F") && $2==0 {print}' "$candidate" > "$audit/opening.tsv"
            printf 'd1\tportable\tlimit\n' > "$dest/limits.tsv"
            continue
        fi
        cmp "$r" "$run/RESULT.json"
        sha256sum -- "$d/producer.cmd" "$run"/* >> "$dest/inputs.sha256"
        [[ $(fields "$r" 'verified fast history converged history_sha256') == "$(tab true true true true "$(hash "$run/HISTORY.tsv")")" ]] || die "fit $name"
        (( $(fields "$r" work) <= 200000000000 && $(fields "$r" verify_work) <= 120000000000 &&
           $(fields "$r" peak_bytes) <= 4294967296 )) || die "cap $name"
        if [[ $arm == portable ]]; then
            [[ $(fields "$r" portable) == true ]] || die "missing portable arm"
            tab "$id" $(fields "$r" "$extra") >> "$dest/portable.tsv"
        elif grep -q '"portable"' "$r"; then die "portable control"; fi
        h=$run/HISTORY.tsv
        if [[ $id == d1 ]]; then
            [[ $(fields "$r" 'mode rounds incremental mixed complements') == "$(tab full 1 true true true)" ]] || die "policy $name"
            tab "$arm" $(fields "$r" "$menu") >> "$dest/contacts.tsv"
        else
            [[ $(fields "$r" 'mode rounds rotations selective directional') == "$(tab rotate 0 1 true true)" ]] || die "policy $name"
            tab "$arm" $(fields "$r" "$rotate") >> "$dest/rotation.tsv"
            if [[ $(fields "$r" rotated) == 1 ]]; then
                h=$run/PARENT.tsv
                [[ $(fields "$r" parent_history_sha256) == "$(hash "$h")" ]] || die "changed parent"
            fi
        fi
        awk -F '\t' -v hash="$parent" '
          BEGIN {OFS=FS}
          $1=="P" {if(++p!=1 || $2!=0 || $3!=hash) exit 1}
          $1=="F" && $2==0 {if(++f!=1 || !$6 || $7) exit 1; $3=0}
          ($1=="M" || $1=="D" || $1=="F") && $2==0 {print}
          END {if(f!=1 || p!=1)exit 1}
        ' "$h" > "$audit/opening.tsv" || die "opening $name"
        cp -- "$run"/{source.pb,proof.txt} "$audit/"
        for file in witness.pb plan.txt; do
            if [[ -f $run/$file ]]; then cp -- "$run/$file" "$audit/"; fi
        done
        PATH=/nonexistent "$verify" verify --certificate "$audit" --verify-work 120000000000 \
            --seconds 1800 --memory-mib 4096 > "$audit/replay.json"
        [[ $(fields "$audit/replay.json" 'verified lower_bound upper_bound') == "$(fields "$r" 'verified lower_bound upper_bound')" &&
           $(fields "$audit/replay.json" source_sha256) == "$(hash "$run/source.pb")" &&
           $(fields "$audit/replay.json" proof_sha256) == "$(hash "$run/proof.txt")" ]] || die "replay $name"
        tab "$id" "$arm" $(fields "$r" "$keys") >> "$dest/summary.tsv"
    done
    cmp "$dest/$id-control/opening.tsv" "$dest/$id-portable/opening.tsv"
done
g++ -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r16-complement-audit.cpp" -o "$dest/finite"
"$dest/finite" "$root/d1-control/run/HISTORY.tsv" "$candidate" "$dest/rows.tsv" "${prefit[@]}" > "$dest/finite.tsv"
g++ -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r16-complement-augment.cpp" -o "$dest/augment"
"$dest/augment" "$root/d1-control/run/HISTORY.tsv" > "$dest/augment.tsv"
(cd "$dest" && sha256sum -- *.tsv inputs.sha256 d?-*/* > SHA256SUMS)
cat "$dest"/{summary,portable,contacts,rotation,finite,augment}.tsv
