#!/usr/bin/env bash
# U38/S38/A38/B38/T38 from the research checkout.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
site=$(dirname "$(realpath "$0")")
project=$(dirname "$site")
p=$site/A38-B38
t=$project/tests/topology_family
export PYTHON=${PYTHON:-python3}
if [[ $PYTHON == */* ]];then
    [[ $PYTHON == /* ]] || PYTHON=$PWD/$PYTHON
    export PATH="${PYTHON%/*}:$PATH"
fi
usage() {
    echo "usage: $0 --small | --check [RESULTS_ROOT] | --audit [RESULTS_ROOT]" >&2
    echo "       $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    exit 2
}
case ${1:-} in
    --small) (( $#==1 )) || usage; mode=small; data=.; tool=- ;;
    --check|--audit)
        (( $#<=2 )) || usage
        mode=${1#--}
        data=$(realpath -e "${2:-$project/../ogi-phylo-results}")
        tool=$data/larch3-A23-B23.7YViPMG3/integration/larch3 ;;
    --*) usage ;;
    *)
        (( $#>=2 && $#<=3 )) || usage
        mode=all
        data=$(realpath -e "${3:-$project/../ogi-phylo-results}")
        tool=$(realpath -e "$1")
        A38_D2_BUILD=$(realpath -e "${A38_D2_BUILD:-$(dirname "$tool")}")
        export A38_D2_BUILD
        [[ -s $A38_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
        cmp "$tool" "$data/larch3-A23-B23.7YViPMG3/integration/larch3"
        "$PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
        mkdir -- "$2"
        out=$(realpath -e "$2") ;;
esac
cd "$project"
sha256sum --quiet -c "$p/methods.sha256"
sha256sum --quiet -c "$site/A37-B37/methods.sha256"
sha256sum --quiet -c "$site/A36-B36/methods.sha256"
(cd "$site/A36-B36" && sha256sum --quiet -c tables.sha256)
(cd "$site/A37-B37" && sha256sum --quiet -c tables.sha256)
(cd "$p" && sha256sum --quiet -c tables.sha256)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
[[ $mode == all ]] || out=$work
mkdir "$out/build" "$out/raw" "$out/large"
raw=$out/raw
large=$out/large
component() {
    bash "$t/c38_run.sh" "$1" "$data" "$raw" "$large" "$out/build" "$tool"
}
if [[ $mode == small ]];then
    component small
    (cd "$raw" && sha256sum --quiet -c "$p/small.sha256")
    echo "U38, S38, A38 and B38 small controls reproduced"
    exit
fi
archive=$data
"$PYTHON" -B "$t/c38_sources.py" "$archive" "$out/build/results"
data=$out/build/results
if [[ $mode == all ]];then
    component all
else
    source=$archive/larch3-A38-B38.XgXx0aFq
    (cd "$source" && sha256sum --quiet -c "$p/receipts.sha256")
    cp -a "$source"/{proof,d6,d2,unified,symbolic,distance,replies,scores,obstructions} "$raw"
    bash "$t/c36_store.sh" extract 38 "$source/packs" "$large"
    component check
    if [[ $mode == audit ]];then
        "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$data"
        cmp "$work/scores/scores.tsv" "$raw/scores/scores.tsv"
        component audit
    fi
fi
"$PYTHON" -B "$t/c38_debits.py" check "$data" "$raw" "$large"
"$PYTHON" -B "$t/c38_tables.py" "$raw" "$large" "$out/tables"
if [[ $mode == all ]];then
    cmp "$out/tables/frontier.tsv" "$p/frontier.tsv"
    cmp "$out/tables/scores.tsv" "$p/scores.tsv"
else
    (cd "$out/tables" && sha256sum --quiet -c "$p/outputs.sha256")
fi
echo "U38/S38/A38/B38/T38 complete ($mode)"
