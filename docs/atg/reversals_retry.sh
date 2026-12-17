#!/usr/bin/env bash
# Authenticate and reconstruct the paired short cohort from the repository root.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
R=$(realpath "${1:-../ogi-phylo-results/atg-reversals.kWiz1OWq}")
runner=docs/atg/reversals_retry
python -B "${runner}_test.py"
python -B "${runner}.py" "$R" freeze --check
python -B "${runner}.py" "$R" regular --check
python -B "${runner}.py" "$R" compact --install "$R/release/candidate" --check
for check in replay grade audit mix; do
    python -B "${runner}_${check}.py" "$R" --check
done
