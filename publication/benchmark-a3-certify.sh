#!/usr/bin/env bash
# Compare certified branch closures at the same probe budget. The checked
# original packing fixes the domain. No clade comes from a witness shape.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
mkdir -- "$2"
cd -- "$2"
printf 'case\tpolicy\tcandidates\tdepth\tboxes\tclosed_boxes\tlower\ttarget\tclosed_fraction\tcertify_work\ttrees\tclosed_trees\n' > summary.tsv
for d in d10 d5 d7 d8; do
  panel=validation
  if [[ $d == d10 ]]; then panel=public; fi
  sol="$archive/candidate/panels/$panel/cold/$d/solution"
  args=(--source "$sol/witness.pb" --certificate "$sol/certificate" --probes 8
        --memory-mib 1024 --work 12000000000 --seconds 180)
  "$tool" plan-topologies "${args[@]}" --out "$d" > "$d-build.json"
  "$tool" verify-plan "${args[@]}" --result "$d" > "$d-verify.json"
  # Decimal counts can be hundreds of digits. Only the displayed fraction
  # uses floating point. The final two fields retain the exact integers.
  awk -F '\t' -v d="$d" '
    function fraction(a,b,  i,j) {
      if ("x" a == "x0") return 0
      i = length(a) < 14 ? length(a) : 14
      j = length(b) < 14 ? length(b) : 14
      return (substr(a,1,i) / substr(b,1,j)) * 10 ^ (length(a)-i-length(b)+j)
    }
    NR==1 {if ($13!="candidates") exit 1; next}
    NF!=13 {exit 1}
    $1=="box" {
      boxes[$2]++; spent[$2]+=$12
      if ($7>$8) {if ("x" $9 != "x" $6) exit 1; closed[$2]++}
      else if ("x" $9 != "x0") exit 1
      next
    }
    $1=="summary" {
      if (++runs[$2]!=1 || $5!=boxes[$2] || $12!=spent[$2]) exit 1
      if (++k==1) total="x" $6
      if (total!="x" $6) exit 1
      printf "%s\t%s\t%s\t%s\t%s\t%d\t%s\t%s\t%.12g\t%s\t%s\t%s\n",
          d, $2, $13, $3, $5, closed[$2], $7, $8, fraction($9,$6), $12, $6, $9
      next
    }
    {exit 1}
    END {if(k!=6) exit 1}
  ' "$d/branches.tsv" >> summary.tsv
done
cut -f1-10 summary.tsv
