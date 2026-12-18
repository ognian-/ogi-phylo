#!/usr/bin/env bash
# Score the frozen R10 predictions over complete benchmark-temporal campaigns.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
die() { echo "forecast: $*" >&2; exit 1; }
(($# >= 2)) || die "usage: $0 NEW_OUTPUT CAMPAIGN [CAMPAIGN ...]"
mkdir -- "$1"
out=$(realpath -- "$1")
shift
fields='pass work lower bonus stale full near restored paid prior_paid paid_added paid_removed binding prior_binding binding_added binding_removed columns charge_n charge_d prior_charge_n prior_charge_d prior_repair_work prior_repairs point_age prior_point_age point_live action'
printf 'name\tarm\tframe\t%s\n' "${fields// /$'\t'}" >"$out/frames.tsv"
sha256sum -- "$here"/{benchmark-forecast.sh,benchmark-forecast.awk,bench-json.awk} >"$out/inputs.sha256"
first=true
for arg in "$@"; do
    run=$(realpath -- "$arg")
    sha256sum --quiet -c "$run/pins.sha256"
    sha256sum -- "$run"/{results.tsv,pins.sha256} >>"$out/inputs.sha256"
    if $first; then
        head -1 "$run/results.tsv" >"$out/arms.tsv"
        first=false
    else
        cmp <(head -1 "$run/results.tsv") <(head -1 "$out/arms.tsv")
    fi
    while IFS= read -r line; do
        IFS=$'\t' read -r name id mode arm _ cap lb ub _ _ source _ _ _ proof _ <<<"$line"
        [[ $name =~ ^[a-zA-Z0-9_-]+$ && $arm =~ ^(plain|guards|early|refit|temporal|deferred)$ ]] ||
            die "invalid arm"
        d="$run/$name/$arm"
        sha256sum --quiet -c "$d/trial.sha256"
        [[ $(cat "$d/result.tsv") == "$line" ]] || die "$name/$arm table disagrees with trial"
        verified=$(awk -v keys='verified lower_bound upper_bound source_sha256 proof_sha256' \
            -f "$here/bench-json.awk" "$d/checked.json")
        [[ $verified == "$(printf 'true\t%s\t%s\t%s\t%s' "$lb" "$ub" "$source" "$proof")" ]] ||
            die "$name/$arm replay mismatch"
        printf '%s\n' "$line" >>"$out/arms.tsv"
        # The producer emits an array of flat scalar records. Validate the
        # exact ordered schema to avoid silently using a later action field.
        awk -v name="$name" -v arm="$arm" -v fields="$fields" '
            BEGIN {OFS="\t"; n=split(fields,k," ")}
            {s=s $0}
            END {
                if (!sub(/^.*"frames":\[/,"",s) || !sub(/\]}$/,"",s)) exit 2
                if (s=="") exit 0
                if (!sub(/^{/,"",s) || !sub(/}$/,"",s)) exit 2
                nf=split(s,frame,/},{/)
                for (i=1; i<=nf; i++) {
                    if (split(frame[i],pair,",")!=n) exit 2
                    printf "%s\t%s\t%d",name,arm,i
                    for (j=1; j<=n; j++) {
                        if (split(pair[j],entry,":")!=2 || entry[1]!="\"" k[j] "\"") exit 2
                        v=entry[2]
                        if (j==n) {
                            if (v !~ /^"(ordinary|guard|probe|refit|stop)"$/) exit 2
                            gsub(/"/,"",v)
                        } else if (v !~ /^(true|false|[0-9]+)$/) exit 2
                        printf "\t%s",v
                    }
                    print ""
                }
            }' "$d/temporal.json" >>"$out/frames.tsv" || die "$name/$arm invalid frames"
    done < <(tail -n +2 "$run/results.tsv")
done
cd "$out"
awk -f "$here/benchmark-forecast.awk" arms.tsv frames.tsv
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv inputs.sha256 >outputs.sha256
cat summary.tsv
