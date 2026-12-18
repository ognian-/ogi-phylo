#!/usr/bin/env bash
# Compare the best affordable complete literal in each recorded prefix.
# A stopped trajectory retains its last checked winner at larger budgets.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-startmat-compare: $*" >&2; exit 1; }
(( $# == 4 || $# == 5 )) || die 'usage: benchmark-r14-startmat-compare.sh ROOT COVERAGE_BINARY NEW_DIR CPU [single|diverse|live|private]'
root=$(realpath -e -- "$1")
coverage=$(realpath -e -- "$2")
taskset -pc "$4" "$BASHPID" >/dev/null
mkdir -- "$3"
out=$(realpath -e -- "$3")
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
sha256sum -- "$coverage" > "$out/inputs.sha256"
private_inputs() {
    local live=$root/live-replay run=$root/live/run id path exchange
    IFS=$'\t' read -r exchange selected < <(awk -F '\t' '$4=="exchange" && $7==1{print $25 "\t" $6;exit}' "$live/lineage.tsv")
    IFS=, read -ra ids <<< "$selected"
    paths=("$run/$exchange")
    for id in "${ids[@]}"; do
        path=$(awk -F '\t' -v id="$id" 'NR>1 && $2==id && $7==1{print $25}' "$live/lineage.tsv")
        [[ -n $path ]] || die 'unknown parent'
        paths+=("$run/$path")
    done
}
if [[ ${5-} == private ]]; then
    private_inputs
    sha256sum -- "$root/live-replay/lineage.tsv" "${paths[@]}" >> "$out/inputs.sha256"
    PATH=/nonexistent "$coverage" omit "${paths[@]}" > "$out/private.tsv"
    sha256sum --quiet -c "$out/inputs.sha256"
    (cd "$out" && sha256sum inputs.sha256 private.tsv > SHA256SUMS)
    cat "$out/private.tsv"
    exit
fi
if (( $# == 5 )); then
    # Optional precomputation while other arms are still running. A cached
    # result is valid only for this exact binary and these replayed files.
    case $5 in single|diverse|live) arm=$5 ;; *) die 'unknown arm' ;; esac
    replay=$root/$arm-replay
    args=()
    sha256sum -- "$replay/paths.tsv" >> "$out/inputs.sha256"
    while IFS=$'\t' read -r name path score _; do
        [[ $name == event-* ]] || continue
        args+=("$score" "$root/$arm/run/$path")
        sha256sum -- "$root/$arm/run/$path" >> "$out/inputs.sha256"
    done < "$replay/paths.tsv"
    PATH=/nonexistent "$coverage" arm "${args[@]}" > "$out/counts.tsv"
    sha256sum --quiet -c "$out/inputs.sha256"
    (cd "$out" && sha256sum inputs.sha256 counts.tsv > SHA256SUMS)
    cat "$out/counts.tsv"
    exit
fi
tab arm novel_clades productive_clades retained_clades novel_partitions productive_partitions retained_partitions work > "$out/coverage.tsv"
for arm in single diverse live; do
    run=$root/$arm/run
    replay=$root/$arm-replay
    (cd "$replay" && sha256sum --quiet -c SHA256SUMS)
    sha256sum --quiet -c "$replay/inputs.sha256"
    sha256sum -- "$replay/SHA256SUMS" >> "$out/inputs.sha256"
    [[ $(awk -F '\t' 'NR==2{print $1}' "$replay/summary.tsv") == "$arm" ]] || die 'wrong replay arm'
    if [[ $arm == single ]]; then
        cp -- "$replay/summary.tsv" "$out/summary.tsv"
        cp -- "$replay/lineage.tsv" "$out/lineage.tsv"
    else
        tail -n +2 "$replay/summary.tsv" >> "$out/summary.tsv"
        tail -n +2 "$replay/lineage.tsv" >> "$out/lineage.tsv"
    fi
    cache=$root/$arm-coverage
    if [[ ! -d $cache ]]; then
        "$0" "$root" "$coverage" "$cache" "$4" "$arm" >/dev/null
    fi
    (cd "$cache" && sha256sum --quiet -c SHA256SUMS)
    sha256sum --quiet -c "$cache/inputs.sha256"
    [[ $(cut -d' ' -f1 "$cache/inputs.sha256" | head -1) == "$(sha256sum < "$coverage" | cut -d' ' -f1)" ]] ||
        die 'coverage binary differs'
    grep -Fqx -- "$(sha256sum -- "$replay/paths.tsv")" "$cache/inputs.sha256" || die 'different census input'
    sha256sum -- "$cache/SHA256SUMS" >> "$out/inputs.sha256"
    census=$(cat "$cache/counts.tsv")
    tab "$arm" "$census" >> "$out/coverage.tsv"
    # Check that the independent census matches every available online counter.
    awk -F '\t' -v data="$census" 'NR==2{split(data,v);for(i=1;i<=6;++i)if($(13+i)!="-" && $(13+i)!=v[i]) exit 1}' \
        "$replay/summary.tsv" || die 'online and offline coverage disagree'
done
# Report the same grid on all histories plus each successful exchange time.
awk -F '\t' '
BEGIN {OFS="\t"; for(i=0;i<=12;++i) cap[2000000000*i]="grid"}
NR>1 {
    a=$1; n[a]=$2; paid[a,$2]=$12+0; score[a,$2]=$13; seen[a]=1
    if($4=="exchange" && $7) cap[$12]=$1 "-" $2
}
END {
    for(c in cap) {
        for(a in seen) {
            k=n[a]
            while(k>0 && paid[a,k]>c+0)--k
            best[a]=score[a,k]; event[a]=k
        }
        print sprintf("%.0f",c),cap[c],best["single"],best["diverse"],best["live"],event["single"],event["diverse"],event["live"]
    }
}' "$out/lineage.tsv" | sort -t $'\t' -k1,1n > "$out/grid"
tab work checkpoint single diverse live single_event diverse_event live_event > "$out/checkpoints.tsv"
cat "$out/grid" >> "$out/checkpoints.tsv"
# Compare calls on identical inputs, including the direct live prefix and
# frozen sibling repairs. Exact content equality is distinct from a tie.
awk -F '\t' '
BEGIN {OFS="\t"; print "control","id","live_id","kind","live_side","input_equal","same_outcome","same_work"}
FILENAME!=ARGV[4] {
    if($1 !~ /^event-/) next
    split($1,p,"-"); a=(FILENAME==ARGV[1]?"single":FILENAME==ARGV[2]?"diverse":"live")
    hash[a,p[2]]=$5; next
}
FNR>1 && $2 && $4!="exchange" {
    a=$1; input=hash[a,$6]; if(!input)exit 1
    output=($7?hash[a,$2]:"stop:"$24)
    if(a!="live") {
        id[a,input,$4]=$2; done[a,input,$4]=output; cost[a,input,$4]=$11; next
    }
    for(j=0;j<2;++j) {
        b=(j?"diverse":"single")
        if(!((b,input,$4) in id))continue
        print b,id[b,input,$4],$2,$4,$5,1,(done[b,input,$4]==output),(cost[b,input,$4]==$11)
    }
}' "$root"/{single,diverse,live}-replay/literals.tsv "$out/lineage.tsv" > "$out/matched-jobs.tsv"
# A private partition at a shared parent is lost on omission while its
# parent set is still available from a different selected tree.
live=$root/live-replay
private_inputs
cache=$root/private-coverage
if [[ ! -d $cache ]]; then
    "$0" "$root" "$coverage" "$cache" "$4" private >/dev/null
fi
(cd "$cache" && sha256sum --quiet -c SHA256SUMS)
cmp -- "$cache/inputs.sha256" <(sha256sum -- "$coverage" "$live/lineage.tsv" "${paths[@]}")
sha256sum -- "$cache/SHA256SUMS" >> "$out/inputs.sha256"
cp -- "$cache/private.tsv" "$out/private.tsv"
awk -F '\t' -v ids="$selected" '
BEGIN {OFS="\t";n=split(ids,id,",")}
FILENAME==ARGV[1] {if($1!=FNR-1 || $1>=n)exit 1; extra[id[FNR]]=substr($0,index($0,OFS)+1); next}
FILENAME==ARGV[2] {if(FNR>1)kind[$2]=$4 OFS $5;next}
FNR==1 {print $0,"kind","side","private_clades","private_rules","private_shared_rules","used_clades","used_rules","used_shared_rules","coverage_work";next}
{if(!($1 in extra) || $1!=id[FNR-1]) exit 1;print $0,kind[$1],extra[$1]}
' "$out/private.tsv" "$live/lineage.tsv" "$live/omissions.tsv" > "$out/omissions.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
cat "$out"/{summary,checkpoints,coverage,omissions}.tsv
