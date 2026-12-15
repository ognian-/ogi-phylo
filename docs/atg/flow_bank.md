# Extending paid projections on d1, d3 and d4

**All three unrestricted lower endpoints increased in fresh version 5 replay.** Using the same original observations and primitive proof receipts, the largest gain came from extending groups of structural blocks that already earned positive LP weight. The [earlier signed witnesses](geo_residue.md) rule out this kind of improvement by changing the residual modulus alone at the old fixed masses.

| Case | [Previous](NATIVE-AB.md) | Verified | Gain | Exact packing | Upper in receipt | Verification work |
|---|---:|---:|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-flow.32u9r9gL/banks/wide/check1/) | 10,996 | 10,999 | 3 | 10,999 | 11,870 | 522,723,398 |
| [d3](../../../ogi-phylo-results/atg-flow.32u9r9gL/banks/deep/check3/) | 7,858 | 7,931 | 73 | 546,689,246 / 68,937 | 9,364 | 544,641,389 |
| [d4](../../../ogi-phylo-results/atg-flow.32u9r9gL/banks/deep/check4/) | 11,004 | 11,039 | 35 | 198,689 / 18 | 14,229 | 810,242,261 |

Each row rounds the corresponding rational packing up once. UA is zero on each preserved witness. No search for better trees was done. The [other d4 replay](../../../ogi-phylo-results/atg-flow.32u9r9gL/banks/wide/check4/) is useful for isolating arithmetic. Its packing 1,721,879 / 156 rounds to 11,038. A further 1/3 proved modulo three crosses the next integer. Both d4 routes give 11,039. Their credits cannot be added.

## What changed

[Discovery](flow_bank.py) reloads the [mixed ledger](hybrid.md) on the historical d1 and d3 panels and the separately pinned d4 two-seed premise. It checks the signed arithmetic witnesses in their original coordinates. Negative free coordinates nominate their block owners after the first 40 high-conflict blocks. Only d4 has any such nominations, 13 blocks. The data do not establish an independent benefit from this ordering.

1. Reprice the historical rows. Alternate bounded triple and quartet scans with rounded cuts. For a scaled primitive combination whose right side is one modulo prime p, the potential gain in units of 1/p is p−1. Subtract the weighted primitive slacks and the cost of rounding every active coefficient upward. Use this estimate during elimination to consider combinations through 48 ingredients, including slightly slack rows. Rebuild the full rounded inequalities before reoptimizing. No nested cuts are used.
2. Keep the projections of paid incidence rows, including ingredients of paid cuts. Extend each by another block, take unions of overlapping projections, and try two extra high-conflict blocks together. Recompute the tuple dependencies on the entire proposed group with [binary elimination](hybrid_separator.cpp). A dependency on the old projection can disappear after adding a coordinate. Neither nullity nor the old row debit is inherited.
3. Repack and repeat, restarting each wider pass from the historical bank and the preceding pass's selected supports. The cap rises from four to six to ten blocks on d3 and d4. The d3 follow-up allowed sixteen. One selected projection uses fourteen. Six of its eleven rounded cuts mix different primitive kinds, including bridges and occurrence rows. The simpler d1 winner needs only two quartets besides pairs and triples. A wider all-block scan on d1 found no further gain.

## Matched finite-bank controls

[Exact controls](flow_bank_control.py) pool historical rows, checkpoint selections and their ingredients through the width-ten pass, plus the d1 all-block scan. For each column, reoptimize on this same retrospective pool restricted as indicated. Both a packing and a nonnegative vector satisfying every retained inequality verify the rational optimum. These are **ceilings of LP optima**, before any final residual charge.

| Case | At most 4 blocks | At most 6 | At most 10 | At most 10 with cuts |
|---|---:|---:|---:|---:|
| d1 | 10,999 | 10,999 | 10,999 | 10,999 |
| d3 | 7,878 | 7,908 | 7,929 | 7,930 |
| d4 | 11,024 | 11,035 | 11,037 | 11,038 |

The d1 upper witness for this LP has integral coordinates. It limits any valid integer cutting plane derived solely from those 11,810 rows. It need not describe any realizable topology. These retrospective controls isolate representational capacity within selected supports. They give no estimate of discovery speed or held-out gains. Other unselected supports could be stronger.

A second control includes the follow-up projections and five more rounds of cut discovery. Reoptimizing first without cuts, then with cuts restricted to a single ingredient type per cut, then with all cuts gives rational optima of **7,929.287 → 7,930.137 → 7,930.385** on d3 and **11,037.433 → 11,038.278 → 11,038.305** on d4, shown to three decimals. The single-type cuts already raise each rounded endpoint by one. Mixing types buys additional fractional margin in both cases. It does not raise either integer endpoint further on these pools.

## Replay

From the checkout root with the sibling results archive available, use fresh output directories. Python checks the proposals against pinned observations, primitive rows and exact rational ledgers. The unchanged public Larch3 verifier separately opens the original Source and checks the full certificate. The archived directories include scripts, receipts, hashes and logs.

```sh
q=../ogi-phylo-results/atg-flow.32u9r9gL/banks
out=$(mktemp -d)
for pair in wide/check1 deep/check3 deep/check4 wide/check4; do
  python3 -B docs/atg/flow_bank_replay.py "$q/$pair/proposal.json" "$out/$pair"
  cmp "$out/$pair/proof.txt" "$q/$pair/proof.txt"
done
```

Discovery and control scripts use NumPy and SciPy. The stored run used Python 3.14.10, NumPy 2.5.5 and SciPy 1.18.1. The [serial driver](../../../ogi-phylo-results/atg-flow.32u9r9gL/banks/run.sh) changes only the compile-time maximum group size of the untrusted helper. LP ties can change later proposals. Discovery CPU times in the logs include loading and repeated solving within each stage. Native verification work in the table excludes discovery.

```sh
export OPENBLAS_NUM_THREADS=1
for n in d1 d3 d4; do
  python3 -B docs/atg/flow_bank_control.py --verify-only "$q/control" "$n" "$q" "$q/beam" "$q/wide" "$q/all"
done
for n in d3 d4; do
  python3 -B docs/atg/flow_bank_control.py --verify-only --cut-control "$q/cuts" "$n" "$q" "$q/beam" "$q/wide" "$q/deep" "$q/final"
done
# Optional full regeneration from scratch into a new directory.
bash "$q/run.sh" python3 "$out/new"
```
