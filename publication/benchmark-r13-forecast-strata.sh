#!/usr/bin/env bash
# Post hoc stratification. The frozen scorer never changes. Add a group
# and fixed label-free controls to a temporary copy, then require the
# same score hashes and every previously reported metric.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-forecast-strata: $*" >&2; exit 1; }
(( $# == 3 )) || die 'usage: benchmark-r13-forecast-strata.sh PANEL REPORT NEW_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
panel=$(realpath -e -- "$1")
report=$(realpath -e -- "$2")
(cd "$report" && sha256sum --quiet -c SHA256SUMS && sha256sum --quiet -c inputs.sha256)
mkdir -- "$3"
cd -- "$3"
sha256sum -- "$here/benchmark-r13-forecast-strata.sh" "$report/SHA256SUMS" > inputs.sha256
awk '
    /for \(auto [[:punct:]]model : models\(cohort\)\)/ {
        print "      auto slate = models(cohort);"
        print "      if (task == \"payment\") {"
        print "        for (string field : {\"degree\",\"own\",\"incoming\",\"spread\",\"energy\",\"leverage\",\"smoothed\"})"
        print "          slate.push_back({\"fixed_\"+field,{}});"
        print "        if (cohort == \"swap\") for (string field : {\"prior\",\"change\",\"diffused_change\"})"
        print "          slate.push_back({\"fixed_\"+field,{}});"
        print "      }"
        print "      for (auto &model : slate) {"
        a++;next
    }
    /if \(tag == "pressure"\)/ {
        print "              if (tag == \"fixed_degree\") v=t.features.degree[row];"
        print "              else if (tag == \"fixed_own\") v=x[33];"
        print "              else if (tag == \"fixed_incoming\") v=x[37];"
        print "              else if (tag == \"fixed_spread\") v=x[43];"
        print "              else if (tag == \"fixed_energy\") v=x[45];"
        print "              else if (tag == \"fixed_leverage\") v=x[47];"
        print "              else if (tag == \"fixed_smoothed\") v=x[49];"
        print "              else if (tag == \"fixed_prior\") v=t.solo[row]>0;"
        print "              else if (tag == \"fixed_change\") v=x[65];"
        print "              else if (tag == \"fixed_diffused_change\") v=x[69];"
        print "              else if (tag == \"pressure\")"
        b++;next
    }
    {print}
    /groups\[t.features.family\[row\]\].push_back\(row\);/ {
        print "            if (cohort == \"swap\" && task == \"payment\" && !t.solo[row]) groups[\"solo_dormant\"].push_back(row);"
        c++
    }
    END {if (a!=1 || b!=1 || c!=1)exit 1}
' "$here/benchmark-r13-forecast.cpp" > strata.cpp || die 'cannot find reporting hook'
"${CXX:-g++}" -std=c++20 -Wall -Wextra -Wpedantic -O3 -I"$here" strata.cpp -o strata
./strata - "$panel"
for file in scores.tsv forecasts.tsv; do
    awk '($1=="joint"||$1=="swap")' "$report/$file" | cmp - <(awk 'NR>1 && $6!="solo_dormant" && $5!~/^fixed_/' "$file")
done
awk 'NR==1 || ($5~/^fixed_/ && $6=="all")' scores.tsv > fixed.tsv
awk 'NR==1 || ($1=="swap" && $2=="payment" && ($6=="solo_dormant" || $6=="sidelined"))' scores.tsv > strata.tsv
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv strata.cpp strata inputs.sha256 > SHA256SUMS
