#!/usr/bin/env bash
# Hash the planner and the filtered inputs before creating any outcome table.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo 'usage: plan PLANNER GROWTH_DIR FRAME NEW_DIR' >&2; exit 1; }
program=$(realpath -e -- "$1")
source_dir=$(realpath -e -- "$2")
f=$3
[[ $f =~ ^[1-9][0-9]*$ ]]
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$4"
cd -- "$4"
h=$source_dir/HISTORY.tsv
awk -F '\t' -v f="$f" '
    $1=="F"&&$2==f{print "E\t" f; done=1; exit}
    {print}
    END{if(!done)exit 1}' "$h" >OLD.tsv
awk -F '\t' -v f="$f" '$1=="R"&&$2==f' "$h" >BATCH.tsv
sha256sum -- "$program" OLD.tsv BATCH.tsv "$here"/benchmark-r15-forecast{.cpp,-cover.hpp,-plan.md,-plan.sh} \
    "$here"/benchmark-r14-forecast-reader.hpp "$here"/benchmark-r13-forecast-data.hpp >inputs.sha256
TIMEFORMAT=%R
{ time "$program" OLD.tsv BATCH.tsv 2>planner.log; } 2>cost.tsv || { cat planner.log >&2; exit 1; }
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 *.txt *.tsv >PLAN.sha256
printf '%s\t%s\n' "$source_dir" "$f" >source.tsv
