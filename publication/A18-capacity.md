# A18 · When can a d6 tree be cheap at many sites?

[Mixed moments](../src/topology_family_mixed.hpp) · [Native composition](../src/topology_family_marked.cpp) · [Rerooted totals](A18-B18/d6-mixed-reroot.tsv) · [Palette totals](A18-B18/d6-mixed-palette.tsv)

**At most 5.62304763 × 10⁶⁹ named binary trees attain 853 under the d6 tip convention.** The count upper drops by a factor of **279.09** against [native A17](A17-capacity.md) and **22.32** against its stronger offline pilot. The certified score remains 853. The exact count and a grammar containing precisely the optimal trees remain open.

| Bound on the same d6 family | Rerooted | Palette |
|---|---:|---:|
| A17 native | 1.56936156 × 10⁷² | 7.28918759 × 10⁷² |
| A17 offline pilot, conditioned in four boxes | 1.25503747 × 10⁷¹ | 3.05581818 × 10⁷¹ |
| A18 binary thresholds through four | 1.47078837 × 10⁷² | 6.11229215 × 10⁷² |
| Also divide first moments by required marks | 9.83897674 × 10⁷⁰ | 4.21413105 × 10⁷¹ |
| Also divide second moments by required mark pairs | 1.26397635 × 10⁷⁰ | 5.72216648 × 10⁷⁰ |
| Also charge each actual mark count its own price | **5.62304762 × 10⁶⁹** | **2.76337782 × 10⁷⁰** |

The table displays rounded values. The linked ledgers retain the integers. The [rerooted breakdown](A18-B18/d6-mixed-boxes-reroot.tsv) improves 404 class occurrences across 117 boxes compared with native A17. The [palette comparison](A18-B18/d6-mixed-boxes-palette.tsv) improves 412 across 119 boxes. The last step alone removes 55.51% of the preceding rerooted count. The A17 pilot included every binary threshold but restricted its measurements of mixed moments to boxes 3, 4, 6 and 7. A18 restricts the threshold range to 2 through 4 and measures mixed moments across every eligible class.

## One set of trees for the site and the marks

Use the [A17 price buckets and histogram](A17-capacity.md). Fix a box, an exterior class and an interior price excess $d$. Every surviving skeleton has $W(T)\ge K=B+q+d-853$ marks. The histogram $H_w$ counts every unrestricted skeleton with $w$ marks. Bans still restrict the list of one-change explanations, while the histogram and the moment calculations both allow all resolutions of the required hierarchy.

For each charged site $i$ and threshold $j\in\{2,3,4\}$ use the event $s_i(T)\le j$ on the skeleton. Each failed threshold costs a distinct extra change above the two already budgeted at this site. A survivor with $w$ marks therefore needs at least

$$
d_h(w)=\max(0,K+h-w)
$$

memberships among **any** $h$ distinct events. This remains true when several thresholds refer to one site. Every threshold can appear only once.

A binary projection maps the four states to two colors and maps each mask to its image. The resulting parsimony score $s_i'$ cannot exceed the original score, since the image of every labeling is admissible and a projection can only merge states. For $r=0,1,2$ compute

$$
M_{i,j,r}=\sum_T 1[s_i'(T)\le j]\binom{W(T)}{r}.
$$

Minimize each entry over the applicable projections. All seven state bipartitions are available. Projections with fewer than $j+1$ forced terminals of either color give a vacuous score test. Drop a projection if another forces a superset of both colors up to exchange. At orders one and two, use projections with at least eight forced terminals of each color. This restriction controls work. The original order-zero volume remains available for every included threshold.

### Exact binary score counts through four

Compute rooted binary resolutions on $a$ red and $b$ blue named terminals by Fitch mask and score. Fix one distinguished red terminal on the left of the root split. A split with $x,y$ red and blue leaves on the left has multiplicity $\binom{a-1}{x-1}\binom{b}{y}$. Combine left and right messages by intersection if possible and otherwise by union plus one change. The monochrome count on $n$ terminals is $F(n)=(2n-3)!!$ with $F(0)=1$. Omit scores above four since future merges cannot decrease accumulated costs.

At a required junction, combine the child distributions. Each child contributes its internal cost and one labelled terminal with its resulting mask. An ambiguous terminal can be deleted without changing either the parent's optimal mask or its additional score. For $m$ children of which $a+b$ are forced, all induced rooted resolutions have the same number $F(m)/F(a+b)$ of lifts. Restore this factor and combine the top distribution with the exterior terminal.

### Restricting the moments

At order zero use just the required hierarchy. At order one add each marked split with multiplicity $w_e$. At order two either add the same split with multiplicity $\binom{w_e}{2}$ or add two distinct compatible splits with multiplicity $w_e w_f$. Distinct splits expand back to clades on the **original labelled ports**, oriented away from the stem. They can come from different junctions. Nested or disjoint clades are allowed. A crossing pair contributes zero. The augmented hierarchy has an unrestricted binary resolution exactly for each original resolution displaying the selected splits. Summing over choices counts each eligible tree with the required binomial weight.

The code caches histograms on a colored hierarchy using the direct counts of red, blue and total terminals, the parent index for each junction and the exterior mask. The full key is checked on every hit. Hash collisions only replace entries. The working tables use checked fixed storage for up to eight 64-bit words. They also enforce the job's limb limit. All final capacities and ledger products use the ordinary arbitrary-precision count arena. The four-junction and 128-distinct-split limits on the new step preserve the A17 upper on a larger class. An incomplete A16 polynomial retains the older A15 fallback. Global resource failures abort the computation. Every d6 class fit the chosen limits.

## Two bounds from the mixed moments

First, a surviving tree belongs to each of its events with weight at least $\binom{K}{r}$ for $1\le r\le K$. Replace the order-zero volume by the smaller of itself and $\lfloor M_{i,j,r}/\binom{K}{r}\rfloor$ at every available order. Apply the A17 sorted-prefix calculation separately in each price bucket. This is the method of the [A17 pilot](A17-capacity.md#mixed-moments-on-the-four-dominant-boxes) extended to all live boxes.

A second bound preserves the actual mark count. For fixed $r=1,2$ sort the restricted events by their raw $M_{i,j,r}$ and sum the $h$ smallest to obtain $E_{h,r}$. For any surviving set $S$,

$$
\sum_{T\in S}\binom{W(T)}{r}d_h(W(T))\le E_{h,r}.
$$

To maximize cardinality under this inequality, charge every eligible tree of mark count $w$ the price $\binom{w}{r}d_h(w)$. These prices need not increase or decrease with $w$. Sort the histogram buckets by price and take the cheapest first, rounding down the partial final bucket. Trees with fewer than $r$ marks have zero price here. Minimize over orders, prefixes and the preceding bound. No incidence budget is subtracted twice.

Finally, multiply by disjoint interior bucket sizes, compare with earlier bounds **on each exterior class** and apply that class's exterior multiplicity. Sum only across disjoint pieces.

## Controls and receipts

The [native tiny tests](../tests/topology_family/a18_marked.cpp) compare all three orders with literal Sankoff scores on every seven-tip tree for all 2,187 binary mask assignments and on all eight-tip trees for 505 sampled assignments. They include repeated marks, nested splits, crossing alternatives and required clades. The budget test enumerates every subset of four objects for 9,376 choices of event incidence, threshold and order. The tests also check multiword carries, a limb failure and a work stop.

The [independent volume audit](../tests/topology_family/a18_marked.py) starts from pinned A17 records and the original port observations, reconstructs all splits and uses all applicable alphabet projections including dominated ones. It checks every emitted volume and both restricted moments. The [arithmetic audit](../tests/topology_family/a18_marked_check.py) checks every bucket and each minimizing order and prefix. For positive integer price $p$, budget $E$ and bucket costs $c_w$, it uses the dual bound

$$
|S|\le\left\lfloor\frac{E+\sum_{w\ge K}H_w\max(0,p-c_w)}p\right\rfloor.
$$

Trying every positive cost breakpoint and the previous upper recovers the greedy cardinality.

Both native panels passed verification. The independent calculations checked 59,100 rerooted and 59,038 palette events, including 28,464 with both restricted moments in each arm. The volume checks were run before adding the last allocation step. The final reruns reproduced all those event fields, moments and pre-allocation counts byte for byte. The dual checks used the final reruns. Changing a second moment failed canonical replay. A one-million-unit work stop left no result.

| Filter | Producer work | Verifier work | Peak owned bytes, producer / verifier |
|---|---:|---:|---:|
| Rerooted | 12,854,857,556 | 12,922,674,447 | 240,517,494 / 287,933,128 |
| Palette | 12,681,710,691 | 12,749,139,942 | 239,103,606 / 287,227,774 |

Both panels include the overlap forest and omit the separate stem witness search. The rerooted producer required 8.36% more metered work than A17.

## Next experiment

Boxes 3, 4, 6 and 7 still contribute 89.65% of the rerooted upper. They have only one unresolved junction per row. Try third moments there first. There are three multiplicity cases, selecting three marks on one split, two on one split plus one on another, or one on each of three pairwise compatible splits. The current six-vertex color signature already accommodates the resulting hierarchies. Compare the improvement from charging the raw third moment against a cheaper calculation using only existing rows.

For the cheaper control, give each order and prefix its own inequality on the same survivor counts $x_w$ between zero and $H_w$. Combine a few inequalities with nonnegative integer coefficients before the price sort. Each weighted sum remains valid. This tests whether different prefixes currently allocate the same scarce membership capacity to mutually incompatible hypothetical populations. A proposed multiplier vector needs only an exact integer replay of the combined bound.

## Reproduce

Use the research build and pinned R21, A13 and A17 archives under `../ogi-phylo-results`. The [driver](../tests/topology_family/a18_marked.sh) runs both filters, verifies the results, checks [stable hashes](A18-B18/d6-mixed.sha256), runs the independent audits and performs the negative controls.

```bash
out=$(mktemp -d)
tests/topology_family/a18_marked.sh /path/to/larch3 "$out/run"
```

For the stronger native arm alone, use the verified A13 continuation.

```bash
set -eu
out=$(mktemp -d)
for step in produce verify; do
  tests/topology_family/a14_case.sh /path/to/larch3 d6 "$step" "$out/run" \
    --regions --distinguish --overlaps --reroot --exact-marks --capacity --mixed
done
```

In `exact-marks.tsv` read `a17_upper`, `binary_upper`, `first_upper`, `mixed_upper` and `upper` for the successive counts before the per-class comparison. Each comma-separated `mixed_events` record gives the one-based site, threshold and order-zero volume, optionally followed by the two restricted moments, separated by slashes. The `mixed_counts` and `mixed_prefix` arrays retain the divided bounds. The `allocation_counts`, `allocation_order` and `allocation_prefix` arrays give the final weighted decision in each price bucket. Order zero with prefix zero retains the earlier result. A dash indicates a fallback or unavailable field.
