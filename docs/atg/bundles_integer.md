# Exact split certificates for d10

The previous strongest verified interval was **622–629**. Two short exclusion trees now give 623 using the old foundry rows alone and **624–629** using the W4 expansion. These are global lower bounds. No new tree was constructed by this experiment. Integer assignments in the table are witnesses for a finite system of necessary inequalities. They need not be realizable on any tree.

## What changed

| Bank | Rows | Numerical root LP | Search at cost at most | Nodes visited | Exact outcome |
|---|---:|---:|---:|---:|---|
| Foundry join | 251,741 | 621.726226 | 622 | 11 | Excluded, archived 623 assignment checked |
| A-r0 | 257,318 | 622.024039 | 623 | 16 | Survives |
| W0 | 276,455 | 622.447951 | 623 | 27 | Survives |
| W2 | 295,648 | 622.702135 | 623 | 52 | Survives |
| W4 | 308,180 | 622.833077 | 623 | 11 | Excluded |
| Z | 319,925 | 623.048169 | 623 | 1 | Excluded without splitting |
| Z | 319,925 | 623.048169 | 624 | 14 | Survives |

The foundry bank therefore has integer optimum exactly 623. No new rows, upper-bound information or solver infeasibility claims were required for that step. The three 623 assignments in this table were checked against every row in their respective banks with integer dot products. The connector experiments used these assignments to price further supports. These stages are dependent, with different discovery budgets. They do not measure held-out accuracy. The W4 and Z receipts reach the same global bound via two different routes. A-r0 also obtained a 623 via ordinary packing in the complementary connector study.

The W4 and Z integer optima are both exactly 624. Substituting the four 623 witnesses from the foundry join, A-r0, W0 and W2 into W4 gave respectively 8,532, 22,117, 2,813 and 1,440 missed inequalities. The 624 witness from Z satisfied all 308,180 W4 inequalities. This distinction matters for steering. Excluding one witness is a cheap discovery signal, while proving a new integer lower bound requires ruling out every admissible replacement.

## Proof

Write the cleared signed inequalities as \(Ax\ge b\) with \(x\) nonnegative integer. The objective is \(375+c^T x\), where \(c\) is one on the 667 site excesses and zero on the 774 block occurrence columns. Under a challenger of total cost at most \(T\), every site coordinate is at most \(T-375\). Each structural bridge bounds a sum of occurrence coordinates by that block's site excess less a nonnegative block surplus. Thus the same upper bound applies to each occurrence, including one whose bridge carries no positive dual mass. This avoids silently fixing free columns to zero.

At a node split on \(x_j\le k\) and \(x_j\ge k+1\). Both children inherit all other bounds. For a leaf box \([l,u]\), take nonnegative integer row masses \(n\) and positive denominator \(D\), and set \(r=Dc-A^T n\). The challenger must satisfy

\[
DT\ \ge\ 375D+n^T b+\sum_j\min(r_j l_j,r_j u_j).
\]

Every reported leaf gives a strict contradiction using integers. This works even if a rounded dual overloads a coordinate. The proof pays the worst signed residual over the entire box. For the foundry tree the weakest leaf gives 622.00044300627, and for W4 it gives 623.00247619092. Both use \(D=10^{11}\).

The numerical search only proposes masses and splits. It starts with the saved active rows and adds up to 96 violated rows per refit. It branches on the fractional coordinate closest to a half-integer, left child first. The same LP accumulates constraints across siblings. A numerical lower estimate above the target can trigger a candidate leaf before all rows have been separated, since a subset suffices for exclusion. A surviving point always requires full substitution. Failed numerical solves, budget exhaustion and insufficient exact margins provide no conclusion.

## Verification

The v6 receipt carries ordinary weights, selected primitive and rounded recipes, and a preorder tree with positive row masses at each leaf. Split indices are zero-based. The first foundry split uses column 327 at zero. W4 starts at column 545 at four. Extraction follows all rounded-row dependencies, checks equality against the selected full-bank rows, and turns selected long projections into ordinary source-verifiable weights. The original source and the receipt are sufficient for native replay.

| Directory under `integer/` | Lower | Primitive rows | Rounded rows | Leaves | Native replay work |
|---|---:|---:|---:|---:|---:|
| `compact` | 623 | 455 | 8 | 6 | 1,729,808,031 |
| `w4` | 624 | 495 | 1 | 6 | 1,766,983,724 |
| `z` | 624 | 143 | 0 | 1 | 1,674,231,332 |

The independent Python arithmetic check reconstructs the columns, primitive coefficients, signed rounding, boxes and every leaf from the source and receipt, relying on native verification for the ordinary premises. It uses exact fractions and reads no generated LP or support map. All three native replays and arithmetic checks passed. The native verifier rejected each of three separate mutations of `compact`, covering a changed root split, a shorter node count, and a reduced leaf multiplier. Rebuilding the foundry proof from a fresh search produced the same bytes.

The separate consistency test compared all 1,102 compact rows, including zero-mass dependencies, to the independently reconstructed coefficients and debits. All 13 leaf values matched the integer arithmetic in the search tool. Removing a child, appending an extra node, reducing the effective masses of an entire leaf or placing a split at the domain boundary all failed the independent check.

## Follow-up at 624

The Q and Q1 expansions each exclude the Z assignment on four rows. Q1 has 378,213 inequalities and a numerical LP of 623.5. We also tested two ways to recover a replacement vector. The first minimizes site units removed from the previous vector on a restricted set of rows, adding all violated omitted rows. The first Q1 proposal moved only one site unit but violated 146 omitted rows. The next refit hit the 60-second cumulative search budget. The second method restricts changes to coordinates where the earlier vector and LP solution differ. It searches overlapping integer boxes around them, eliminating rows that are valid throughout the box and deduplicating equal residual constraints. Both methods check each final proposal against the complete bank. Local infeasibility cannot exclude unrestricted integer assignments.

On the 378,573-row cap-r0 extension, this second method freed 78 coordinates and reduced 359,026 nontrivial residual rows to 36,571 distinct ones. The first box alone used the 65-second budget. The depth-first Q and Q1 searches hit their LP limits after 51 and 139 completed node solves, respectively, and remain unresolved. The numerical estimates around 623.5 do not imply a stronger integer certificate. A useful next experiment is to test several candidate columns on both sides before committing to a split, and prioritize columns with strong worst-child gains. A large number of cuts in a single child can otherwise consume the whole search budget.

## Reproduction

Use the archived environment with the pinned SciPy HiGHS interface used by `active_parity.py`. The output directory must be a direct child of the experiment directory so the script can find the earlier banks. From the repository root run

```bash
R=$(realpath ../ogi-phylo-results/atg-bundles.I7Sm4FPE)
X="$R/integer"
O="$R/reproduce-integer"
mkdir -p "$O"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
PY=/tmp/larch-atg/env/bin/python
S=docs/atg/bundles_integer.py
A=docs/atg/bundles_integer_audit.py
"$PY" -B "$S" "$O" --name compact
cmp "$O/compact/proof.txt" "$X/compact/proof.txt"
"$PY" -B "$A" "$O/compact" --binary "$R/release/v6" --mutations
for label in a-r0 w0 w2 w4 z
do
  "$PY" -B "$S" "$O" --name "$label" --goal 623 --label "$R/connect/$label"
done
for label in w4 z
do
  "$PY" -B "$A" "$O/$label" --binary "$R/release/v6"
done
"$PY" -B "$S" "$O" --name z-624 --goal 624 --label "$R/connect/z"
"$PY" -B "$S" "$O" --name w4 --label "$R/connect/w4" --points \
  "$R/../atg-foundry.uqqJNBeF/parity/join-623.point" \
  "$O/a-r0.point" "$O/w0.point" "$O/w2.point" "$O/z-624.point"
"$PY" -B docs/atg/bundles_integer_checks.py "$O"
```

For LP-independent receipt reconstruction add `--tree "$X/w4.json"` to the W4 search command, or use `compact.json` or `z.json` with the corresponding bank and target. For point-only checks add `--points "$X/challenge.point" "$X/w0.point" "$X/w2.point"` to a search command. This writes all costs, negative-slack counts and minimum slacks. The archived A-r0 point is named `challenge.point`. In each published directory, `mapping.json` lists the full-bank row ordinals, `audit.json` stores the exact leaf bounds, and `replay.json` records the binary and receipt digests.

The additional 624 experiments are time limited. Point or proof generation can depend on the machine and solver version. A solver time-limit error carries no mathematical implication.

```bash
N=docs/atg/bundles_integer_near.py
"$PY" -B "$N" "$R/connect/q1" "$O/z-624.point" "$O/q1-near.point" --seconds 60
"$PY" -B "$N" "$R/connect/cap-r0" "$O/z-624.point" "$O/cap-r0-local.point" --seconds 65 --local
"$PY" -B "$S" "$O" --name q-624 --goal 624 --label "$R/connect/q" --seconds 45
"$PY" -B "$S" "$O" --name q1-624 --goal 624 --label "$R/connect/q1" --seconds 240
```
