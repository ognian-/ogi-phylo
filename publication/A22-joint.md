# A22 d2 · Complementary pairs of scores

The supplemental upper bound on the number of named rooted binary optima falls from **1.089886 × 10¹⁴⁹** to **1.409630 × 10¹⁴⁵** over the same 97 boxes, including box 99. The improvement is a factor of **7,732**. The certified parsimony score stays at **493**. The constructive lower count is unchanged. This calculation combines the [native histograms](A22-d2.md) and offline Python integer proofs.

| Change to the A21 upper bound | Upper over all 97 |
|---|---:|
| Replace boxes 53, 52 and 91 | 2.680093 × 10¹⁴⁸ |
| Add separate score histograms for 97, 43 and 111 | 2.631528 × 10¹⁴⁸ |
| Also extend the leading score pair in box 3 | 3.605811 × 10¹⁴⁶ |
| Also use a second score pair in box 3 | **1.409630 × 10¹⁴⁵** |

The [integer totals](A22-B22/joint-upper.tsv) take the better whole-box bound at every substitution. The intermediate column `first_pair` shows the ordinary pair comparison before projecting box 91. For every other box we retain the A21 comparison unchanged. The five largest remaining contributions are boxes 89, 18, 5, 107 and 96, together about 99% of the bound.

## How to choose the next chart

The [A21 argument](A21-joint.md) charges only distinct credited sites. In one box, let $C$ denote that credit, $T$ the threshold, $s_g$ the induced binary Fitch score on marked group $g$, and $m_g$ its site count. Every surviving named resolution satisfies

$$
\sum_g m_g\max(0,s_g-2) \le C-T.
$$

All groups use disjoint sites. The [input checks](../tests/topology_family/a22_joint_run.py) verify anchor representatives and cut incidence as in A21. The relaxation keeps the original hierarchy, with its multiplicity factor, and can still count resolutions excluded by other constraints.

Box 3 has $T=13$. Its first two groups track sites 121 and 23. The first pair's dual prices pointed to an expensive fallback at site 574. The next chart joins 574 with the two-site group 274 and 469, tracking at most three and two changes respectively. This is cheaper than enumerating all four scores on one junction. At credit 17 the budget is four. If the third or fourth score exceeds this rectangle, their combined charge is at least two. The first two marks must then spend at most two between them. Conversely, if the first pair spends more than two, the second pair must land in the small rectangle. The exact prices can use still finer partitions of the same alternatives.

| Box 3 credit | Extended first pair | Both pairs |
|---|---:|---:|
| 16 | 2.963702 × 10¹⁴² | 4.590956 × 10¹⁴⁰ |
| 17 | 2.415384 × 10¹⁴⁶ | 3.884917 × 10¹³⁹ |
| 18 | 1.021483 × 10¹⁴⁶ | 1.044822 × 10¹³⁹ |
| 19 | 2.641998 × 10¹⁴⁴ | 2.982804 × 10¹⁴² |

The [credit table](A22-B22/joint-credits.tsv) includes every eligible credit. For box 3 we merge the A21 unpooled cells and fresh first-pair rectangles 5×2, 2×5 and 3×4. Credits 13–22 also use 6×2, 4×4 and 5×3, plus the 3×2 chart on groups three and four. Higher credits retain the smaller calculation. The chart merges check equality on overlaps, including zeros.

### A controlled loss of information in box 91

Boxes 53 and 52 use rectangles 4×3 and 2×4 on sites 23 and 121. Their new contributions are 2.066535 × 10¹³⁴ and 2.494783 × 10¹³⁴. In box 91, groups two and three support 4×3 and 5×2 directly, yet their joint upper count improves only from 7.423904 × 10¹³⁹ to 7.361150 × 10¹³⁹.

The more useful groups one and three fail the six-state input condition. The [projection](../tests/topology_family/a22_joint_trim.py) releases exactly one incident branch at group three, preserving group one. Making that terminal indifferent gives $s'_3 \le s_3 \le s'_3+1$ by restoring its original color on the pendant edge. We recheck the anchor and cut conditions. The third group has four sites, so at $0\le C-T\le3$ we must have $s'_3\le2$ and $s_1\le2+C-T$. Summing those cells of the projected 5×2 chart gives a separate upper bound. Taking the smaller bound per credit cuts the box contribution to **6.975364 × 10¹³⁴**. We never subtract projected cells from the original margins.

## Exact receipts

At each credit, assign nonnegative mass to affordable score tuples. A measured pair cell supplies a capacity, even when its count is zero. For any unmeasured cell, its mass uses both residual row and column capacity after subtracting known cells. An unpaired mark consumes its own marginal bin. Every resolution uses capacity on every relevant pair, which permits a common packing without any independence assumption. Scalar bins pool scores at five and above. For each axis the tuple enumeration distinguishes every exact measured score and collapses larger scores to the first tail value beyond them, with a minimum tail threshold of five. This can only decrease the charge.

The [fraction-free simplex](../tests/topology_family/a22_joint_prices.py) maximizes packed mass. The [208 receipts](A22-B22/joint-prices.tsv) use integer numerators and a common positive denominator $D$. A dual key `a,b,i,j` gives zero-based groups and exact scores. A zero score denotes the unused coordinate in a residual margin, and equal group indices denote an unpaired mark. Primal keys are the original score tuples. The verifier checks a total price of at least $D$ on every affordable tuple, primal usage at most $D$ times every capacity, and equality of the two objectives. It floors the resulting rational value. Optimality applies to this fractional relaxation alone.

The [controls](../tests/topology_family/a22_joint_small.py) enumerate 10,395 named trees, reproducing the exact 1,549 eligible trees versus a scalar upper of 1,591. They test 98 bounds on full score grids, a half-integral optimum and three rejected corruptions. The [report](../tests/topology_family/a22_joint_report.py) verifies the credit-free histograms, scalar totals, margins, overlapping charts and all receipts. Independent Python and native runs produced byte-identical histograms for 53-1243 and 3-1252.

## Replay

The first command verifies the pinned input hashes and rechecks every receipt against the frozen histograms. The second regenerates the charts and prices using the native CMake target for pairs. Omitting the environment variable selects the slower Python recurrence.

```sh
R=../ogi-phylo-results
tests/topology_family/a22_joint.sh "$R" /tmp/a22-joint-check "$R/larch3-A22-B22.UlN4aieW/joint"
A22_JOINT_TOOL=build/test_topology_family_joint_scores \
  tests/topology_family/a22_joint.sh "$R" /tmp/a22-joint-rebuild
```
