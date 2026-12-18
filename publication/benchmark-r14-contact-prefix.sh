#!/usr/bin/env bash
# Post hoc equal-size comparison of the two frozen triple menus.
set -euo pipefail
export LC_ALL=C
if (( $# != 3 )); then
    echo 'usage: benchmark-r14-contact-prefix.sh R12 STAGES_DIR NEW_DIR' >&2
    exit 1
fi
old=$(realpath -e -- "$1/portfolio/historical_q.tsv")
stages=$(realpath -e -- "$2")
(cd "$stages" && sha256sum --check frozen.sha256)
mkdir -- "$3"
dest=$(realpath -e -- "$3")
sha256sum -- "$old" "$stages"/{control,contacts}.menu.tsv > "$dest/inputs.sha256"
# Set the common quota solely from the original mixed menu.
quota=$(awk 'FNR>1 && split($4,t,",")==3 {n++} END{print n}' "$stages/control.menu.tsv")
(( quota > 0 ))
for label in control matched contacts; do
    size=$quota
    arm=contacts
    if [[ $label == control ]]; then arm=control; fi
    if [[ $label == contacts ]]; then size=2048; fi
    awk -v label="$label" -v limit="$size" -v matched="$dest/$label.matches.tsv" '
        BEGIN {OFS="\t"; print "label","position","ranks","terms" > matched}
        NR==FNR && FNR>1 && split($4,t,",")==3 && rows<limit {
            exact[$3,$4]=++rows
            positions[$4]=rows
            bare=""
            for (i=1;i<=3;i++) {
                split(t[i],v,":")
                sites[v[1]]=1
                bare=bare (i>1?",":"") v[1]
                for (j=1;j<i;j++) {
                    split(t[j],u,":")
                    edges[u[1],v[1]]=1
                }
            }
            sets[bare]=1
        }
        NR!=FNR && $1=="d1" && $3==1 && split($5,t,",")==3 {
            total++
            if (exact[$4,$5]) {
                hits++
                print label,exact[$4,$5],$4,$5 > matched
            }
            support+=positions[$5]!=0
            count=links=0
            bare=""
            for (i=1;i<=3;i++) {
                split(t[i],v,":")
                count+=sites[v[1]]
                bare=bare (i>1?",":"") v[1]
                for (j=1;j<i;j++) {
                    split(t[j],u,":")
                    links+=edges[u[1],v[1]]
                }
            }
            full+=sets[bare]
            all+=count==3
            linked+=links>0
            wedge+=links>1
        }
        END {
            if (total!=143 || rows!=limit) exit 1
            if (label=="control")
                print "label","quota","historical","all_sites","any_edge","wedge","site_set","weighted","exact"
            print label,rows,total,all+0,linked+0,wedge+0,full+0,support+0,hits+0
        }' "$stages/$arm.menu.tsv" "$old"
done > "$dest/results.tsv"
(cd "$dest" && sha256sum -- inputs.sha256 *.tsv > SHA256SUMS)
cat "$dest/results.tsv"
