#!/usr/bin/env bash
# U36/S36/A36/B36/T36 from the research checkout.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
site=$(dirname "$(realpath "$0")")
project=$(dirname "$site")
p=$site/A36-B36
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
        A36_D2_BUILD=$(realpath -e "${A36_D2_BUILD:-$(dirname "$tool")}")
        export A36_D2_BUILD
        [[ -s $A36_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
        cmp "$tool" "$data/larch3-A23-B23.7YViPMG3/integration/larch3"
        "$PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
        mkdir -- "$2"
        out=$(realpath -e "$2") ;;
esac
cd "$project"
sha256sum --quiet -c "$p/methods.sha256"
sha256sum --quiet -c "$site/A35-B35/methods.sha256"
(cd "$site/A35-B35" && sha256sum --quiet -c tables.sha256)
(cd "$p" && sha256sum --quiet -c tables.sha256)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
[[ $mode == all ]] || out=$work
mkdir "$out/build" "$out/raw" "$out/large"
raw=$out/raw
large=$out/large
component() {
    bash "$t/c36_run.sh" "$1" "$data" "$raw" "$large" "$out/build" "$tool"
}
if [[ $mode == small ]];then
    component small
    (cd "$raw" && sha256sum --quiet -c "$p/small.sha256")
    echo "U36, S36 and B36 small controls reproduced"
    exit
fi
if [[ $mode == all ]];then
    component all
else
    source=$data/larch3-A36-B36.csBR6g6O
    (cd "$source" && sha256sum --quiet -c "$p/receipts.sha256")
    cp -a "$source"/{proof,d6,d2,unified,symbolic,distance,leaf,replies,scores,obstructions} "$raw"
    bash "$t/c36_store.sh" extract 36 "$source/packs" "$large"
    component check
    if [[ $mode == audit ]];then
        "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$data"
        cmp "$work/scores/scores.tsv" "$raw/scores/scores.tsv"
        "$PYTHON" -B "$t/c36_restore.py" "$large/enrichment" "$data/larch3-A35-B35.uaa3dHT0/enrichment"
        component audit
    fi
fi
"$PYTHON" -B "$t/c36_debits.py" "$data" "$raw"
"$PYTHON" -B "$t/c36_tables.py" "$raw" "$large" "$out/tables"
if [[ $mode == all ]];then
    cmp "$out/tables/frontier.tsv" "$p/frontier.tsv"
    cmp "$out/tables/scores.tsv" "$p/scores.tsv"
else
    (cd "$out/tables" && sha256sum --quiet -c "$p/outputs.sha256")
fi
echo "U36/S36/A36/B36/T36 complete ($mode)"
