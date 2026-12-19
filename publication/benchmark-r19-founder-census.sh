#!/usr/bin/env bash
# Exact named partitions on the two twelve-call endpoints and their parents.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 ARCHIVE_ROOT OUT CPU" >&2; exit 1; }
A=$(realpath -e -- "$1")
O=$(realpath -e -- "$2")
taskset -pc "$3" "$BASHPID" >/dev/null
P=$A/larch3-r17.beSc2vA4/founder/tools/incidence/private
target=$A/atg-ab.AcpRA1PF/proofs/Startmat/lower/witness.pb
[[ $(sha256sum < "$P"|cut -d' ' -f1) == 8b0a13425cd49ca0ba2b5bddfd93163598bdb6a5f3233eb28a3d27287bd87803 ]]
[[ $(sha256sum < "$target"|cut -d' ' -f1) == bf9eef054968992bd9b2b398eff964f016f0098786551d17295255cd19dd343b ]]
for name in calls-single calls-split; do
    (cd "$O/$name" && sha256sum --quiet -c SHA256SUMS)
    (cd "$O/$name-replay" && sha256sum --quiet -c SHA256SUMS && sha256sum --quiet -c inputs.sha256)
done
mkdir "$O/census"
cd "$O/census"
endpoints=("$O"/calls-{single,split}/run/witness.pb)
parents=("$O"/calls-split/run/founder-{5,9}.pb)
exchange=$O/calls-split/run/founder-10.pb
sha256sum -- "$P" "${parents[@]}" "$exchange" "${endpoints[@]}" "$target" > inputs.sha256
env -i PATH=/nonexistent LC_ALL=C "$P" 2 "${parents[@]}" "$target" "$exchange" "${endpoints[@]}" > parents.tsv 2> parents.log
env -i PATH=/nonexistent LC_ALL=C "$P" 2 "${endpoints[@]}" "$target" "$exchange" "${parents[@]}" > endpoints.tsv 2> endpoints.log
printf 'pair\tview\tmember\ttotal\tdifferent_shared_covers\tprivate_rules\talso_in_target\talso_in_exchange\twork\n' > R19-founder-partitions.tsv
for pair in parents endpoints; do
    awk -v pair="$pair" -F'\t' '
        NR==FNR {
            if ($1 ~ /^work=/) { work=substr($1,6); next }
            if ($1!=NR || $3!=1) exit 1
            score[$1]=$2
            next
        }
        FNR>1 {
            if (length($8)!=6 || substr($8,$2,1)!=1) exit 1
            key=$1 SUBSEP $2
            priv[key]++
            shared[key]+=$7
            target[key]+=substr($8,3,1)
            exchange[key]+=substr($8,4,1)
        }
        END {
            if (!work || score[3]!=59406 || score[4]!=59428) exit 1
            for (i=1;i<=2;++i) {
                view=(i==1?"raw":"contracted")
                if (shared[view,1]!=shared[view,2]) exit 1
                for (j=1;j<=2;++j) {
                    key=view SUBSEP j
                    print pair,view,j,score[j],0+shared[key],0+priv[key],0+target[key],0+exchange[key],work
                }
            }
        }
    ' OFS='\t' "$pair.log" "$pair.tsv" >> R19-founder-partitions.tsv
done
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 *.tsv *.log > SHA256SUMS
cat R19-founder-partitions.tsv
