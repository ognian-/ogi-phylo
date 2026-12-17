# d10 path claims in the unrestricted relaxation

The historical global interval remains **628–629**. Path claims exclude many integer assignments, while the improvement in the root relaxation is small and strictly positive. A surviving assignment is an integer allocation of excess changes to sites. It need not describe any tree. Likewise, excluding a finite sample does not certify optimum 629.

## How to reduce the charge for a failed premise

Let \(x_j\) be site excess, \(f_j\) the singleton minimum and \(d\) the number of proposed heterochromatic paths for site \(j\). A projection premise has slack \(z_k=a_kx-b_k\ge0\), and a singleton has slack \(x_k\). In a real tree each slack is an integer. When a premise is tight, terminals with the same projected word must be connected by a constant path in that projection. Otherwise identifying disconnected copies of the observed word after contracting constant edges permits deletion of a cycle edge of positive cost. This would beat the unconditional bound used as the premise. The projected state and the ancestral reference have to be preserved in this argument.

For each site, a union forest records the tight premises sufficient to connect terminals by constant paths. A second forest for path \(i\) joins terminals connected by paths known to avoid \(i\). A sufficient proof is a site where \(i\) is constant and the second path is constant in a different state. Chaining avoiding paths is valid because the unique tree path between the endpoints lies in their union. For each unordered pair of paths we retain the shorter of the two available directional proofs, counting distinct premise labels. These traces can contain redundant labels.

For premise \(k\), form a graph on the \(d\) paths whose edges are pairs using that premise. Let \(M_k\) be a minimum vertex cover of this graph, found by branching on an edge. This is optimal for the chosen traces only. A packed pair can be checked using just those premises whose masks touch at least one of the two paths. The actual verifier repeats the separation reasoning with precisely this restriction.

If any premise has positive slack, discard the paths in its cover. Every remaining pair then has a justification using tight premises only. The remaining disjoint paths each require a different change at \(j\). With \(D=d-f_j>0\), the valid linear row is

\[
 x_j +\sum_k \min(D,|M_k|)z_k\ \ge D.
\]

The cap is valid because a failed premise with coefficient \(D\) alone pays the entire right side. Empty masks drop out. The 47 inherited witnesses have 381 retained premise incidences, of which 149 now cost one. The total charge across those incidences is 1,068. Numbers here refer to tracing. The alternative optimized mask search is reported separately by the path producer.

## Matched controls

Each 47-row variant used the same paths and the same 467 historical split boxes. The two subset variants are offline coefficient experiments. Repricing restored the union of charged and selected prior rows together with 4,541 distinct projection and debit combinations, yielding 9,451 rows before the path menu. Dropping nonpositive occurrence terms weakens equations safely. Each box retains the integral site bounds and the cap of 253 excess units. We changed only the path menu, warm-starting each solve, retaining the best scaled nonnegative dual lower value and charging any overused column at its box maximum. Numerical hit and improvement tests used a threshold of 0.000001. Integer panel hits use exact dot products.

| Path menu | E4 hits / 58 | Higher hits / 3,576 | Previously resistant / 2,335 | Boxes improved / 467 |
|---|---:|---:|---:|---:|
| Unmasked | 44 | 1,053 | 260 | 3 |
| Traced masks | 44 | 1,069 | 270 | 3 |
| Subset count | 44 | 1,124 | 263 | 5 |
| Subset price | 44 | 1,080 | 273 | 5 |

All four variants remove the three inherited E3 cases. Maximum box gain was 0.02917788. None moves another leaf above 628. The weakest scaled box value stays 627.06996535077. The 313,585 simplex pivots measure the whole matched run. Historical split points by themselves may violate unpaid ingredient projections. The table therefore uses freshly optimized boxes.

## Real root progress and integer limits

The expanded search bank starts from the 1,213,974-row prior. The initial 47 claims have zero benefit at its root. We then repriced from the new root, search trajectory and refreshed root. Deduplication left 507 rows. Five receive positive mass in an exact feasible packing. Their charged sites are 87, 594 and 431 in one-based numbering. An 18-row supplement keeps these five and adds rows covering independently generated challengers or touching sites 543 and 612. The last two roster panels were omitted from the greedy integer-cover step. Generators and later selections accessed related historical assignments, so these results measure observed coverage and do not estimate generalization to unseen datasets.

| Finite linear program | Feasible dual floor | Feasible primal ceiling |
|---|---:|---:|
| Prior with projection operands restored | 626.502090001 | 626.5020904969 |
| With published path claims | 626.5024243638 | 626.5024247706 |

The separation of the two intervals is at least 0.0003338669. We round primal coordinates upward at scale \(10^{10}\), repair rows affected by negative occurrence coefficients and check all integer dot products. The dual uses floored nonnegative masses, a denominator covering the largest site load and no positive occurrence loads. Every added row carrying mass occurs in the publication. The archived upper point for the larger search also passes every restored operand and all 92 published rows. This brackets the finite relaxation only. The integer global bound still depends on the earlier branch proof.

The first 68 rows comprise the 47 historical masks, the supplement and three dedicated 612 claims. The latter have no extra integer hits. Further path searches add 13 then 11 claims. Cumulative higher-layer hits are 1,069, 1,247, 1,507 and 2,081 respectively. With 92, E4 survivors are IDs 12, 13, 34, 48, 52 and 53. The separate conditional closure proof handles them. Rows with positive coefficients on **both 543 and 612** hit 43/58 E4, 13 uniquely, and 1,079/3,576 higher, 246 uniquely. These are counts of rows that use both coordinates within the same inequality. They cannot isolate the contribution of either site. The three dedicated 612 targets were slack at the root.

Eight higher assignments underpaid an operand. Restoring those operands leaves 1,494 after the path screen. The first conditional closure transfer reduces that to 805. Further frozen late and alternate profiles leave 736. These are indexed historical points, so the counts do not measure a radius-wide exclusion.

The search for a full 628 assignment reused a paid working set, retained the occurrence rectangle sums and rechecked every successful lift against all full rows. Branch ordering used a prior near assignment, rounded LP values, randomized historical seeds and reflections about the 629 anchor. No distance cutoff was imposed. With the original masks, 647 nodes in 240 seconds yielded five distinct assignments at positive-deviation distances 9, 6, 7, 7, 7, one absent from the inherited 58+3,576 collection. The 92 claims remove four, including the new distance-nine assignment. A separate seed from E4 ID 57 reached an old E5 assignment in 31 nodes. The closure verifier independently excludes this target. After all restorations the finite search bank comprises 1,218,607 rows. Wall-clock-limited retries are incomplete and do not provide a new bound.

The final 33 E5 closure recipes hit 505 of the historical 3,576, adding 62 new eliminations after all earlier filters, leaving **674**. Within the harder historical subset, 526 remain. For each of the seven score-629 physical anchor vectors in the ten-anchor panel, we measured \(E'=\sum_i\max(0,x_i-a_i)\), with both candidate and anchor expressed as excesses. The closest pairing over the 674 is unique at three units, ID 235 with `48-menu`. All other 629 anchors have minima of four. This suggests targeted trials from alternative 629 anchors. No global exclusion follows from these sample minima.

The three final retries visited 106, 100 and 48 nodes, including a dedicated run for ID 57. None returned a full assignment before the wall cap. The archival 628 candidates left in the relaxation still prevent a proof from these inequalities alone. A next test is to apply closure discovery directly to the fractional optima of the weakest branch boxes, then generate smaller subsets conditional on their actual split prices. Separate integer-transfer coverage from weakest-leaf improvements.

## Replay

All evidence is in `atg-horizons.MyeWrJQf/branch`. The 92 path rows match the accepted native file `paths/all92/proof.txt` byte for byte in order, with concatenated row SHA-256 `744390ddf7613cbee8dd2597c2af163d5337b95364396da3ebb807bfe5955595`. The full receipt digest is `539914e43e72a452cc2f20daebf0fed2e4be9e848f45f0aafc196c87244d06c0`. These supplementary rows have zero price in that proof. The separate LP experiment uses them as priced rows.

Run from the checkout with the archived study dependencies and a fresh output directory. Set process affinity with taskset where appropriate. The checked certificate and assignment checks do not require repeating timed search. For reproducible coverage selection below, use the archived five-vector panel. Solver times and tie choices can change the exploratory search.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
F=$A/atg-futures.nXwQj86H
N=$A/atg-reversals.kWiz1OWq/branch
H=$A/atg-horizons.MyeWrJQf
Z=$H/paths
G=$H/growth
T=$A/atg-repairs.F9LZ0XcE/signal/site629
P=docs/atg
J=$(mktemp -d)
python -B $P/horizons_branch_test.py
python -B $P/horizons_branch_roster.py "$N" "$J" "$T.txt"
python -B $P/horizons_branch_mask.py "$N/issued" "$Z/main.json" "$J/masked"
python -B $P/horizons_branch_price.py "$N" "$F" "$J/main" "$Z/main.json" "$J/masked.json" --refit "$J/masked.json"
cp "$H/branch/hot.point" "$H/branch/search.points" "$J/"
python -B $P/horizons_branch_price.py "$N" "$F" "$J/comparison" "$Z/main.json" "$J/masked.json" "$Z/count.json" "$Z/price.json" --trajectory "$H/branch/hot.npz"
python -B $P/horizons_branch_fit.py "$N" "$F/split/joined.tree" "$J/refit" "$Z/main.json" "$J/masked.json" "$Z/count.json" "$Z/price.json"
python -B $P/horizons_branch_join.py "$N" "$J/again" "$J/masked.json" "$Z/root.json" "$Z/search.json"
python -B $P/horizons_branch_join.py "$N" "$J/strong" "$J/again.json" "$Z/hotlp.json" "$Z/again.json"
python -B $P/horizons_branch_publish.py "$N" "$J" "$J/repriced"
python -B $P/horizons_branch_mask.py "$N/issued" "$Z/strong612.json" "$J/marked" --ordinal 5015
python -B $P/horizons_branch_exact.py "$N/more" "$J/strong" "$J/repriced.json" "$J/exact.json"
python -B $P/horizons_branch_exact.py "$N/more" "$H/branch/strong" "$H/branch/repriced.json" "$H/branch/exact.json" --check
python -B $P/horizons_branch_grade.py "$N" "$J" "$J/grade.json"
python -B $P/horizons_branch_final.py "$N" "$J" "$Z" "$G/all.json" --refit
cat "$J/masked.txt" "$J/repriced.txt" "$J/marked.txt" "$Z/bonus.txt" "$Z/bonus5.txt" | cmp - <(grep 'kind=p ' "$Z/all92/proof.txt")
python -B $P/horizons_growth_transfer.py "$N/issued" "$N/remaining" "$J/extra.json" "$G/late-left-check.json" "$G/other-left-check.json"
python -B $P/horizons_growth_transfer.py "$N/issued" "$N/remaining" "$J/extra5.json" "$G/e5-left-check.json"
python -B $P/horizons_branch_proximity.py "$N" "$J" "$T.tsv" "$H/signal/anchors.json" "$J/nearest5.json" "$Z/bonus.json" "$Z/bonus5.json" --final "$J/final.info" --transfer "$J/extra.json" "$J/extra5.json"
```

Optional unrestricted runs with the original budgets follow. The bounds and seed are hints for candidate ordering. Every successful assignment must pass a full integer bank check.

```bash
python -B $P/reversals_branch_search.py "$F" "$J" "$J/main" "$J/exception.points" near --seconds 180 --near
python -B $P/horizons_branch_search.py "$N" "$F" "$J/main" "$T.txt" "$J/independent"
python -B $P/horizons_branch_search.py "$N" "$F" "$J/final" "$T.txt" "$J/refresh" --seconds 140 --trial 13 --count 14
python -B $P/horizons_branch_search.py "$N" "$F" "$J/final" "$T.txt" "$J/last" --seconds 34 --trial 34 --count 1
python -B $P/reversals_branch_search.py "$F" "$J" "$J/final" "$J/exception.points" renew --seconds 65 --near
```

## Physical menu cross-check

Reading the first field of `signal/all.gate` in the same 3,576-vector order leaves 101 of the 674 and 99 of the 526 harder cases unflagged. This count is conditional on that separate screen. ID 235 is still present. A fresh exact integer replay of **all 101** rows of the two residual POINTS2 panels passed all 1,218,607 inequalities at total 628. The full vectors and their domain indices are in `branch/tail.points`, `branch/tail.1.points` and `branch/tail.json`. This is a fixed checkpoint for further exclusion tests, prior to wider mutation menus.

```bash
python -B $P/horizons_branch_tail.py "$N" "$J" "$H/signal/all.gate" "$J/tail"
```
