#!/usr/bin/env bash
# Collect only explicitly named, complete d10 panels. The parent and bank
# stamps distinguish imported historical support from native checkpoints.
set -euo pipefail
export LC_ALL=C
(( $# >= 2 )) || { echo 'usage: benchmark-r16-repair-collect.sh DIRECTORY CASE...' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
expected=$(awk '$1=="d10"{print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")
[[ -n $expected ]] || exit 1
cd "$1"
shift
first=1
pins=()
for name in "$@"; do
    [[ $name =~ ^[A-Za-z0-9_-]+$ ]] || exit 2
    (cd "$name"; sha256sum --quiet -c result.sha256 files.sha256 inputs.sha256)
    pins+=("$name/result.sha256")
    if ((first)); then
        printf 'case\t' >results.tmp
        paste <(head -n1 "$name/panel.tsv"|tr '\t' '\n'|sed 's/^/panel_/'|paste -sd '\t') \
              <(head -n1 "$name/summary.tsv") >>results.tmp
        printf 'case\t' >rejections.tmp
        head -n1 "$name/events.tsv" | sed 's/$/\trandom_first_hit\trandom_tested_fraction/' >>rejections.tmp
        first=0
    fi
    # Uniformly permuting the omitted rows puts the first of v hits
    # at expected one-based position (omitted+1)/(v+1).
    awk -F'\t' -v name="$name" '
      NR>1{
        if(NF!=14 || $6<1 || $4+$6>$3) exit 1
        expected=($3-$4+1)/($6+1)
        printf "%s\t%s\t%.9f\t%.9f\n",name,$0,expected,($4+expected)/$3
      }' "$name/events.tsv" >>rejections.tmp
    leaves=$(awk '$1=="topology_certify_hybrid" && $4=="kind=leaf"{n++} END{print 0+n}' "$name/replay/proof.txt")
    awk -F'\t' -v name="$name" -v expected="$expected" -v leaves="$leaves" '
    NR==1 {for(i=1;i<=NF;i++)k[$i]=i; next}
    NR==FNR {
        if(NR!=2 || $k["verified"]!="true" || $k["upper_bound"]!=629 ||
           $k["observations_sha256"] " " $k["reference_sha256"] != expected) exit 1
        panel=$0; winner=$k["winner"]; next
    }
    FNR==1 {for(i=1;i<=NF;i++)a[$i]=i;next}
    {
        if (++seen[$1]!=1) exit 1
        if ($1==winner && (!leaves || leaves!=$a["proof_leaves"] || $a["verified"]!="true")) exit 1
        print name "\t" panel "\t" $0
    }
    END {if(FNR!=5 || (winner!="none" && !seen[winner])) exit 1}
    ' "$name/panel.tsv" "$name/summary.tsv" >>results.tmp
done
awk -F'\t' '
BEGIN {
    n=split("case arm panel_target panel_rows initial_rows rows final_fraction panel_startup_work panel_discarded_prefix_bytes panel_branch_limit work check_work solves tree_solves tree_nodes leaves pivots trials trial_work trial_fraction trial_limit retained_closed changed_splits excluded sampled violations admitted selection_work active_sum first_hit_sum events_recorded separation_work survived verified limited lower offered reused_splits reused_leaves revalidated_leaves discarded_leaves replayed_leaf_work checkpoint_write_work mapping_work proof_leaves panel_winner panel_total_work panel_copy_work panel_work panel_verify_work panel_replay_work panel_lower_bound panel_upper_bound panel_full_sha256 initial_sha256 proof_sha256 excluded_sha256 survivor_sha256 peak_bytes panel_prior_proof_sha256 panel_checkpoint_sha256 panel_proof_sha256",want," ")
}
NR==1{for(i=1;i<=NF;i++)k[$i]=i; width=NF}
{if(NF!=width || ++seen[$1,$k["arm"]]!=1)exit 1
 for(i=1;i<=n;i++){if(!(want[i] in k))exit 1; printf "%s%s",$k[want[i]],i==n?"\n":"\t"}}
' results.tmp >selected.tmp
if [[ ${R16_REPAIR_R15:-0} == 1 ]]; then
    # Compare identical replay + cumulative policies on the same banks.
    # Panel totals, winner and output may legitimately differ.
    awk -F'\t' '
      FNR==1 {delete k;for(i=1;i<=NF;i++)k[$i]=i; next}
      NR==FNR && $2=="cumulative_replay" {
        for(i in k)old[$1,i]=$k[i]
        next
      }
      NR>FNR && $2=="all" {
        for(i in k) {
          if(i~/^(arm|admitted|selection_work|panel_(winner|total_work|copy_work|work|verify_work|replay_work|lower_bound|proof_sha256))$/)continue
          if(!(($1,i) in old) || ("v" old[$1,i])!=("v" $k[i])){
            print "R15 control mismatch", $1, i, old[$1,i], $k[i] >"/dev/stderr"; fail=1
          }
          checks++
        }
      }
      END {if(!checks || fail)exit 1; print "R15 controls checked",checks >"/dev/stderr"}
    ' "$here/R15-branch.tsv" selected.tmp
fi
mv results.tmp results.tsv
mv selected.tmp selected.tsv
mv rejections.tmp rejections.tsv
sha256sum -- results.tsv selected.tsv rejections.tsv "${pins[@]}" >catalog.sha256
sha256sum --quiet -c catalog.sha256
