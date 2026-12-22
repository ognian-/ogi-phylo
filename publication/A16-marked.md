# A16 · Exact mark frequencies and regional prices on d6

[A15 premises](A15-marked.md) · [Native recurrence](../src/topology_family_exact_marks.hpp) · [Composition](../src/topology_family_marked.cpp) · [Rerooted totals](A16-B16/d6-mark-summary-reroot.tsv) · [Palette totals](A16-B16/d6-mark-summary-palette.tsv)

**At most 4.21151612 × 10⁷² named binary trees attain 853 under the d6 tip convention.** The upper bound falls by 63.93% from A15. The score remains certified at 853. The exact count and a grammar containing precisely the optimal topologies remain open.

| Method | Rerooted upper | Fraction of rerooted A15 | Palette upper | Fraction of palette A15 |
|---|---:|---:|---:|---:|
| A15 including the overlap forest | 1.16749422 × 10⁷³ | 1 | 5.45734395 × 10⁷⁴ | 1 |
| Disjoint siblings, through degree nine | 8.28718111 × 10⁷² | 0.709826 | 4.59544840 × 10⁷⁴ | 0.842067 |
| Full polynomial and exact mark frequencies | 6.51802125 × 10⁷² | 0.558292 | 3.55328049 × 10⁷⁴ | 0.651101 |
| Plus the distribution of regional costs | **4.21151612 × 10⁷²** | **0.360731** | **3.81965936 × 10⁷³** | **0.069991** |

Each comparison keeps the best previous upper on each box and exterior class, multiplies by the named exterior multiplicity and sums across the disjoint pieces. The last row is 1.668247 × 10⁻²² of the original A12 ledger in the rerooted arm. The [rerooted](A16-B16/d6-marks-reroot.tsv) and [palette](A16-B16/d6-marks-palette.tsv) breakdowns show all 157 live boxes.

## What is exact

Use the [A15 marks and two-change exceptions](A15-marked.md#bounding-the-tail-by-a-small-polynomial). Each candidate edge receives one mark per possible explanation of a one-change column. Retain the required hierarchy, the same regional mask unions and the same marks. As in A15, drop the remaining bans when counting skeleton resolutions. Keep the A15 exclusions on the list of explanations. If a legal completion uses one change, the charged column must have one of those explanations.

For a skeleton $T$, let $W(T)$ be the sum of weights of its displayed marked edges. Count the polynomial

$$
P(z)=\sum_T (1+z)^{W(T)}.
$$

The population here is **all resolutions of the required skeleton**. It includes trees failing a ban and can give several marks for one column. The recovered frequencies are exact on this population. The resulting bound on the number of legal optimal trees remains an upper bound.

## Nested choices and disjoint siblings

At one junction orient each marked edge toward its smaller side, breaking ties away from the stem. Two compatible sides are disjoint or nested. When both sides have equal size, a covering pair would have to be complementary and hence the same edge. Aggregate all copies of that edge first.

For a marked side $X$ compute a polynomial $Q_X$ counting selections with at least one mark chosen at $X$. Process sides from small to large. The maximal selected proper children of $X$ must be disjoint. Let $D(A)$ count their possible families over a list $A$ of candidate children, with $t$ recording slots consumed. Start at $D(\varnothing)=1$. Choose a pivot $Y$ and set $N[Y]=\{Z\in A:Z\cap Y\ne\varnothing\}$. Then

$$
D(A)=D(A\setminus\{Y\})+t^{|Y|-1}Q_Y(z)\,D(A\setminus N[Y]).
$$

Choosing $Y$ removes intersecting siblings. Any selected descendants of $Y$ are already in $Q_Y$. Memoize $D$ by its set of candidates. For the proper marked subsides $A_X$ and $F(s)=(2s-3)!!$,

$$
Q_X(z)=\left((1+z)^{w_X}-1\right)
\sum_d F(|X|-d)\,[t^d]D(A_X).
$$

After contraction of its maximal selected children, every free resolution at this node is valid. Every tree with a chosen subset of its marks has exactly one such containment forest. At the top use the child count, one less than the number of incident ports, and omit the mark-selection factor. Multiply across junctions. For repeated junctions the cache key contains the number of ports and the complete ordered list of split masks and weights.

For $M_j=[z^j]P$ recover the histogram downwards from its actual highest degree $D$,

$$
H_k=M_k-\sum_{j=k+1}^D {j\choose k}H_j.
$$

Each entry must be nonnegative and their sum must equal the skeleton count. The first moment must equal A15 and the next eight coefficients must not exceed the corresponding relaxed bounds. Inversion requires a complete exact polynomial. The old coefficients allow incompatible siblings and cannot safely be subtracted.

## Keep the prices already paid inside each region

The A15 floor $B$ charges every region its cheapest retained price. Most named constructions can cost more. For each contracted region $r$ with minimum price $m_r$, use the stored raw internal price $c_u$ and named multiplicity $n_u$ of each retained root profile $u$. Compute

$$
L_d=[x^d]\prod_r\sum_{u\in r}n_u\,x^{c_u-m_r}.
$$

These are disjoint regional choices. Their counts sum to the original interior multiplicity. Accumulate excess above 64 into bucket 64 at each multiplication. This can only reduce the necessary number of marks. The maximum measured excess was four on the rerooted panel and 17 on the palette panel.

For example, the rerooted interior of box 3 has 218,813,450,625 retained combinations of regional choices. Only 28,417,331,250 pay the sum of the regional minima. An additional 110,827,591,875 pay one extra unit, 68,201,595,000 pay two and 11,366,932,500 pay three. Each extra unit has to be recovered on the skeleton.

Use the same relaxed mask union in every bucket, so the skeleton histogram and the A15 exceptional volumes cover every fixed regional choice. Write $q$ for the number of charged columns and $E_h$ for the sum of the first $h$ two-change exceptional volumes in increasing order. Outside these exceptions a score at most 853 now requires $W(T)\ge B+q+d+h-853$. Thus an upper bound for one exterior is

$$
\sum_d L_d\min\left\{M_0,\ \min_h\left(E_h+\sum_{k\ge B+q+d+h-853}H_k\right)\right\}.
$$

The order of minimization matters. Each price bucket may choose its own prefix because the buckets are disjoint. No independence of marks, sites or regional prices is assumed. The unstratified comparison uses $d=0$ for every construction. Charging the actual prices removes an additional 35.39% of that rerooted upper and 89.25% of the palette upper. This refinement reuses the same expensive junction polynomials.

## Limits, controls and next experiment

The local caps are 128 distinct marked sides per junction, 65,536 memoized subsets, 4,194,304 sparse coefficients and degree 64. Crossing any cap keeps the A15 bound for that class, labels the row as a fallback and omits the incomplete polynomial. Global work, memory and integer limits stop the computation. They never authorize a partial result. The junction cache retains at most 1,024 completed keys. Later misses are recomputed.

In the full replay both arms produced all 552 histograms with degrees 16–33. Each improved 538 class occurrences across all 157 live boxes. The largest rerooted row had 26,619 memoized subsets and the largest palette row had 35,108. The rerooted run reused 646 of 896 junction polynomials. All earlier A15 stages and comparison rows were unchanged.

| Filter | Producer work | Verifier work | Peak owned bytes, producer / verifier |
|---|---:|---:|---:|
| Rerooted | 11,843,009,211 | 11,902,837,480 | 173,146,454 / 212,573,460 |
| Palette | 11,460,483,177 | 11,519,405,666 | 171,732,566 / 211,349,966 |

These are complete runs including the A15 comparison and the overlap forest, with the separate stem witness search disabled. The rerooted producer took 17.4% more metered work than A15 on this scope.

The [native tiny controls](../tests/topology_family/a16_marked.cpp) use direct binary split recursion. The [independent Python replay](../tests/topology_family/a16_marked.py) checks 144 weighted panels on all 11,464 unrooted labelled trees with three through eight leaves, including opposite orientations of balanced splits. It rebuilds all rows from pinned A14 and A15 inputs, checks the entire coefficient and frequency vectors, reconstructs costs and recomposes the totals. A changed histogram fails verification. A work limit of six billion stops without publishing a result.

Box 125 still accounts for 43.98% of the rerooted upper. A useful next test would partition its most variable regional port by the joint pair of price and raw root mask vector. Retain a common union for the other ports. Compare the number of distinct new marked junctions and the reduction in the bound against using price alone. A union of masks can still credit marks impossible for a retained profile at its given price.

## Follow-up pilot · how many exceptions can one tree afford?

The [offline calculation](../tests/topology_family/a16_marked_pilot.py) uses the **same** verified mark frequencies and the same two-change exceptional volumes. It is separate from the native bound. Write $K=B+q+d-853$. Every surviving skeleton with $k$ marks needs $k\ge K$. If we select $h$ rare columns and only $X$ of them cost at most two, the other $h-X$ cost at least three. Therefore the tree needs at least

$$
\max(0,K+h-k)
$$

exception memberships in that prefix. For a fixed regional choice the sum of those memberships over surviving skeletons cannot exceed $E_h$, even when the exceptions overlap. To bound the number of survivors, fill the histogram from high to low mark counts. Take the zero-deficit entries for free. Each next entry costs its deficit, so selecting cheaper entries first maximizes cardinality under the capacity. Stop when the next entry would exceed the available total. Minimize over prefixes separately for every cost bucket. Charging just one membership whenever the deficit is positive recovers the earlier union bound as a relaxation.

[Pilot totals](A16-B16/d6-mark-pilot.tsv) fall to **3.13501250 × 10⁷²** on the rerooted panel, a further 25.56% across 83 boxes. The palette result falls to **3.32852806 × 10⁷³**, a further 12.86% across 88 boxes. This does not resolve compatibility among individual exception sets. The pilot also tests 128 small cases by enumerating every possible incidence assignment of three exceptional events on four objects.

## Reproduce

Use the research build and the pinned R21, A13, A14 and A15 archives under `../ogi-phylo-results`. The [driver](../tests/topology_family/a16_marked.sh) runs both native filters, verifies the saved results, compares the independent replay to the tables here and runs the negative controls.

```bash
set -eu
out=$(mktemp -d)
tests/topology_family/a16_marked.sh /path/to/larch3 "$out/run"
python3 -B tests/topology_family/a16_marked_pilot.py "$out/run" "$out/pilot"
cmp "$out/pilot/d6-mark-pilot.tsv" publication/A16-B16/d6-mark-pilot.tsv
```

For the rerooted native pass alone, use the same verified A13 continuation.

```bash
set -eu
out=$(mktemp -d)
for step in produce verify; do
  tests/topology_family/a14_case.sh /path/to/larch3 d6 "$step" "$out/run" \
    --regions --distinguish --overlaps --reroot --exact-marks
done
```

In `exact-marks.tsv`, the comma-separated series start at degree or excess zero. `degree9_upper` uses compatible moments up to degree nine, `tail_upper` inverts the complete polynomial at zero excess and `upper` sums across price buckets. `excess_bounds` supplies the optimum prefix bound for each bucket before multiplication by `excess`. The `exact-bounds.tsv` ledger takes the minimum with the earlier bound before applying the exterior multiplicity. The A15 rows remain available in `distinguish.tsv` and `refined.tsv`.
