#!/usr/bin/env bash
# Collect only explicitly named, complete d10 panels. The parent and bank
# stamps distinguish imported historical support from native checkpoints.
set -euo pipefail
export LC_ALL=C
(( $# >= 2 )) || { echo 'usage: benchmark-r14-branch-collect.sh DIRECTORY CASE...' >&2; exit 2; }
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
        first=0
    fi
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
        if ($1==winner && (!leaves || leaves>$a["leaves"] || $a["verified"]!="true")) exit 1
        print name "\t" panel "\t" $0
    }
    END {if(FNR!=6 || (winner!="none" && !seen[winner])) exit 1}
    ' "$name/panel.tsv" "$name/summary.tsv" >>results.tmp
done
awk -F'\t' '
BEGIN {
    n=split("case arm panel_target panel_rows initial_rows panel_startup_work panel_discarded_prefix_bytes panel_branch_limit work check_work solves tree_solves tree_nodes leaves pivots root_column root_cut root_trials root_overrides trials trial_work retained_closed changed_splits excluded sampled survived verified limited lower panel_winner panel_total_work panel_copy_work panel_work panel_verify_work panel_replay_work panel_full_sha256 initial_sha256 proof_sha256 excluded_sha256 survivor_sha256 peak_bytes panel_lower_bound panel_upper_bound panel_prior_proof_sha256 panel_checkpoint_sha256 panel_proof_sha256",want," ")
}
NR==1{for(i=1;i<=NF;i++)k[$i]=i; width=NF}
{if(NF!=width || ++seen[$1,$k["arm"]]!=1)exit 1
 for(i=1;i<=n;i++){if(!(want[i] in k))exit 1; printf "%s%s",$k[want[i]],i==n?"\n":"\t"}}
' results.tmp >selected.tmp
mv results.tmp results.tsv
mv selected.tmp selected.tsv
sha256sum -- results.tsv selected.tsv "${pins[@]}" >catalog.sha256
sha256sum --quiet -c catalog.sha256
