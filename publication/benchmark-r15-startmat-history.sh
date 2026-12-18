#!/usr/bin/env bash
# Freeze the parent set before inspecting the trajectory columns. Incidence
# masks retain the identity of each rule, including old rules rediscovered.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-startmat-history: $*" >&2; exit 1; }
(( $# == 6 )) || die 'usage: benchmark-r15-startmat-history.sh R14 ROOT PRIVATE_BINARY NEW_DIR CPU GROUP'
prior=$(realpath -e -- "$1")/founder
root=$(realpath -e -- "$2")
bin=$(realpath -e -- "$3")
taskset -pc "$5" "$BASHPID" >/dev/null
mkdir -- "$4"
out=$(realpath -e -- "$4")
group=$6
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum < "$1" | cut -d' ' -f1; }
deck=$prior/live-replay/literals.tsv
[[ $(digest "$deck") == f00659493afc8e12e07e4574d7613dc26ed3a97dd0e1d8cb25fd18a54d8f57c8 ]] || die 'wrong live deck'
sha256sum -- "$bin" "$deck" > "$out/inputs.sha256"
case $group in
    first) ids=(5 1 7 8); runs=(founder-5 founder-9 omit-7 omit-8) ;;
    literal) ids=(5 1 7 8); runs=(literal-5 literal-9) ;;
    second) ids=(12 14 15 16); runs=(founder-12 founder-18) ;;
    scouts) ids=(middle wide); runs=(scout-middle scout-wide) ;;
    other)
        # Restore the selected family *before* pruning, as for the R14 ties.
        deck=$root/control-protected-replay/literals.tsv
        sha256sum -- "$deck" "$root/control-protected/run/RESULT.json" >> "$out/inputs.sha256"
        selected=$(perl -MJSON::PP -0777 -ne '
            my $x=decode_json($_)->{founders}{events}[9];
            die "unexpected exchange" unless $x->{verified} && $x->{direct}==5 && $x->{tied_direct} && $x->{different_topology};
            print join(" ",@{$x->{parents}},@{$x->{pruned}});
        ' "$root/control-protected/run/RESULT.json")
        read -ra ids <<< "$selected"
        runs=(other-5 other-9) ;;
    *) die 'unknown group' ;;
esac
files=()
for id in "${ids[@]}"; do
    if [[ $group == scouts ]]; then
        path=$root/scout-$id/run/source.pb
    else
        path=$prior/live/run/founder-$id.pb
        if [[ $group == other ]]; then path=$root/control-protected/run/founder-$id.pb; fi
        [[ $(digest "$path") == "$(awk -v path="founder-$id.pb" '$2==path {print $5}' "$deck")" ]] || die 'wrong parent'
    fi
    files+=("$path")
done
index=0
for arm in "${runs[@]}"; do
    r=$root/$arm-replay
    (cd "$r" && sha256sum --quiet -c SHA256SUMS)
    sha256sum --quiet -c "$r/inputs.sha256"
    sha256sum -- "$r/SHA256SUMS" >> "$out/inputs.sha256"
    while IFS=$'\t' read -r name subpath total ua hash effort semantic topology; do
        [[ $name == event-1 ]] && continue
        [[ $name == winner ]] && continue
        index=$((index+1))
        file=$root/$arm/run/$subpath
        [[ $(digest "$file") == "$hash" ]] || die 'wrong history literal'
        files+=("$file")
        tab "$index" "$arm" "${name#event-}" "$total" "$ua" "$hash" "$topology" >> "$out/columns.tsv"
    done < "$r/checked.tsv"
done
sha256sum -- "${files[@]}" >> "$out/inputs.sha256"
PATH=/nonexistent "$bin" "${#ids[@]}" "${files[@]}" > "$out/rules.tsv" 2> "$out/work"
awk -F '\t' -v owners="${ids[*]}" -v group="$group" '
BEGIN {OFS="\t"; n=split(owners,owner," ")}
FILENAME==ARGV[1] {
    if($1!=FNR)exit 1
    arm[$1]=$2; event[$1]=$3; score[$1]=$4; m=$1
    if($3==0)start[$2]=$1
    next
}
FNR==1 {next}
{
    if(length($4)!=m || $2<0 || $2>=n)exit 1
    ++size[$2]; shared[$2]+=$3
    for(i=1;i<=m;++i) {
        if(substr($4,i,1)!="1")continue
        ++used[i,$2]; common[i,$2]+=$3
        if(substr($4,start[arm[i]],1)=="1"){++kept[i,$2];kept_shared[i,$2]+=$3}
    }
}
END {
    print "group","run","event","score","owner","private","at_shared","present","present_at_shared","retained","retained_at_shared","acquired"
    for(i=1;i<=m;++i)for(k=0;k<n;++k)
        print group,arm[i],event[i],score[i],owner[k+1],size[k]+0,shared[k]+0,used[i,k]+0,common[i,k]+0,kept[i,k]+0,kept_shared[i,k]+0,used[i,k]-kept[i,k]
}' "$out/columns.tsv" "$out/rules.tsv" > "$out/history.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && sha256sum columns.tsv inputs.sha256 rules.tsv history.tsv work > SHA256SUMS)
cat "$out/history.tsv"
