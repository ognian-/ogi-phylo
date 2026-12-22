# A17 · How many cheap sites can a d6 tree afford?

[Native count bound](../src/topology_family_marked.cpp) · [Integer capacity calculation](../src/topology_family_exact_marks.hpp) · [Rerooted totals](A17-B17/d6-capacity-reroot.tsv) · [Palette totals](A17-B17/d6-capacity-palette.tsv)

**At most 1.56936156 × 10⁷² named binary trees attain 853 under the d6 tip convention.** The verified upper on the size of the optimum family falls 62.74% from [A16](A16-marked.md). The certified score remains 853. The exact count and a grammar containing precisely the optimal trees remain open.

| Method | Rerooted upper | Boxes improved at this step | Palette upper | Boxes improved at this step |
|---|---:|---:|---:|---:|
| A16 including regional price buckets | 4.21151612 × 10⁷² | — | 3.81965936 × 10⁷³ | — |
| Charge every required membership in an exception | 3.13501250 × 10⁷² | 83 | 3.32852806 × 10⁷³ | 88 |
| Also improve binary restrictions of each site | **1.56936156 × 10⁷²** | 53 | **7.28918759 × 10⁷²** | 53 |

The scientific notation is rounded. The linked tables retain the integers. The middle row reproduces the [A16 pilot](A16-B16/d6-mark-pilot.tsv) exactly. The last row improves 93 distinct boxes over A16 in the [rerooted panel](A17-B17/d6-capacity-boxes-reroot.tsv) and 95 in the [palette panel](A17-B17/d6-capacity-boxes-palette.tsv). In particular rerooted box 125 falls to 5.23% of its former upper. Boxes 3, 4, 6 and 7 now account for 86.43% of the total.

## Preserve every required membership

Use the A16 histogram $H_w$ over the unrestricted resolutions of the required skeleton. There are $w$ marks for displayed one-change explanations, possibly several per site. Keep the A16 price floor $B$, count $q$ of charged sites and regional price excess $d$. For a fixed interior and exterior, set $K=B+q+d-853$. Every surviving skeleton needs $w\ge K$.

For a set of $h$ charged sites, suppose $X$ of them cost at most two on the skeleton. Each of the remaining $h-X$ sites costs at least three. A cost of one requires a mark. Thus the score is at least $B+q+d-w+h-X$, and the tree needs at least

$$
\max(0,K+h-w)
$$

memberships among these $h$ exceptions. For each site take an upper bound on the number of unrestricted skeletons meeting its exception. Sort these volumes increasingly and let $E_h$ be their prefix sum. On a given prefix the total number of required memberships cannot exceed $E_h$. Take the highest mark counts first, charging each tree its deficit. If the remaining budget cannot buy a whole bucket, divide by the positive deficit and round down. This maximizes cardinality for that prefix.

Minimize over prefixes, including the zero prefix. The scan stops if $E_h$ already covers $h$ times the best count so far. The mean volume is nondecreasing and an eligible tree never needs more than $h$ memberships. As in A16, optimize separately per price bucket, multiply by that bucket's interior multiplicity, then sum. Compare with the prior upper for this box and exterior class before multiplying by the exterior multiplicity. The disjoint pieces can now be added.

### Why prefixes suffice for these data

If all we know is the histogram and the individual upper volumes, this calculation is sharp for the resulting incidence problem. Fix the $N$ highest eligible mark counts $w_i$. Any other selection of $N$ objects can only increase the sorted demands. For $m$ events, object $i$ needs $d_i=\max(0,K+m-w_i)$ memberships. Connect a source to each object with capacity $d_i$, each object to every event with capacity one and each event to the sink with its upper volume $U_j$.

For a cut placing events $S$ on the source side, each object can contribute either $d_i$ or $m-|S|$ to the cut. The least capacity reaches the total demand exactly when the following inequalities hold for all $S$.

$$
\sum_i\max(0,K+|S|-w_i)\ \le\ \sum_{j\in S} U_j.
$$

At each size the smallest right side is the sorted prefix. Integral flow then gives a feasible incidence assignment precisely when $N$ passes every prefix. Assignment to actual trees has additional geometric constraints. A stronger bound needs more information about volumes or about simultaneous realizability.

## Improve the volumes

For each charged site with two distinct singleton colors, take two necessary tests. Both use the same unrestricted skeleton as A16. Write $F(n)=(2n-3)!!$ for the number of rooted binary trees on $n$ named leaves.

1. **One representative per incident branch.** At each unresolved junction include the exterior branch. Select a singleton terminal from each branch where possible. When a branch supports both colors choose assignments making the counts $a,b$ as balanced as possible. On $m=a+b$ representatives with both counts at least three, the fraction of unrooted resolutions with at most two changes is
   $$(2m-5)F(a)F(b)/F(m-1).$$
   This is the [A15 restriction count](A15-marked.md#exploit-the-cost-of-a-third-change). Smaller minority counts give no restriction. All induced resolutions have equally many lifts by reinserting the deleted labels one at a time. At fixed $m$ the ratio $F(n+1)/F(n)=2n-1$ makes the balanced choice strongest. Minimize across junctions.
2. **Directly attached terminals.** Retain only incident branches containing a single port in total and require that port to have a singleton color. Connecting paths for these terminals at different junctions use disjoint edges. Each junction supporting both colors consumes at least one change. Three such junctions exclude the event. With two such junctions we require exactly one change in each. For each use the fraction $F(a)F(b)/F(m-1)$. Multiply these two fractions because the unrestricted resolutions of distinct junctions are separate choices.

Use the smaller count for each site. A second projection of the same two-change event never earns a second unit of capacity. The native implementation computes integral lifted counts throughout.

## Verification and cost

Both filters completed all 552 rows across 157 live boxes. No polynomial fallback was needed. A local polynomial limit retains the A15 result for the class as in A16. Exhausting the work or memory budget stops the run.

| Filter | Producer work | Verifier work | Peak owned bytes, producer / verifier |
|---|---:|---:|---:|
| Rerooted | 11,863,602,469 | 11,924,997,671 | 173,146,454 / 214,140,393 |
| Palette | 11,489,455,457 | 11,550,202,718 | 171,732,566 / 213,174,740 |

These runs include the overlap forest and omit the separate stem witness search. The rerooted producer took 0.17% more metered work than A16 with the same options. The additional runs including conditioned stem probes passed both independent audits and reproduced the same mark and upper ledgers byte for byte.

The [native controls](../tests/topology_family/a17_marked.cpp) enumerate all incidence patterns on four objects and three events over 9,800 parameter choices. They also test multiword counts, rejection of unordered volumes and a work stop. The [independent audit](../tests/topology_family/a17_marked.py) checks 3,200 three-object cases, takes the verified A16 histograms as pinned premises, enumerates representative choices and reproduces all prefix decisions by integer dual prices. For price $r=1,\ldots,h$ the number of survivors is at most

$$
\left\lfloor
\frac{E_h+\sum_{w\ge K}H_w\max(0,r-\max(0,K+h-w))}{r}
\right\rfloor .
$$

Indeed a survivor's deficit plus the positive part of the price minus its deficit is at least $r$. Taking the first unaffordable deficit as the price recovers the greedy count. Native replay rejected a changed projected count. A six-billion work limit stopped production without publishing a result.

## Offline experiments · when are cheap sites compatible with many marks?

These calculations start from the replayed A17 inputs. They are separate from the native command and its verified upper.

### All binary thresholds

The [first pilot](../tests/topology_family/a17_marked_pilot.py) replaces a single projection by exact binary score histograms across the entire unrestricted skeleton. Each of the seven bipartitions of the four states gives a two-color quotient. Map every allowed set to its image. Every original labeling induces a projected labeling at no greater cost. For each threshold $j$ the least of the seven cumulative counts at $j$ therefore bounds how many trees can pay at most $j$.

A table indexed by the numbers of red and blue children counts rooted binary resolutions by Fitch mask and score. Split at the root and put one distinguished red terminal on the left. For $a,b$ red and blue labels and $x,y$ of them on the left, the multiplicity is $\binom{a-1}{x-1}\binom{b}{y}$. Combine the two Fitch messages and add one when they are disjoint. Monochrome groups have score zero. At each junction of the required hierarchy, convolve the child messages by their two singleton counts and score. Drop unconstrained messages locally and restore the constant number of lifts. Their subtrees still contribute their internal scores. Combine the top message with the exterior. Literal Sankoff evaluation checks 2,187 small panels.

For a site of cost $s$, at most $\max(0,s-2)$ distinct thresholds $j\ge2$ can fail $s\le j$. We may put every such threshold into the capacity calculation, counting each pair of site and threshold only once. The result remains valid even when these events are nested. The [totals](A17-B17/d6-capacity-pilot.tsv) fall to **1.47078753 × 10⁷²** rerooted and **6.11228853 × 10⁷²** with the palette. Most of the extra gain comes from admitting the threshold three. Rerooted box 125 now contributes 0.19%.

### Mixed moments on the four dominant boxes

A rare site can be cheap on many trees having too few marks to survive. On boxes 3, 4, 6 and 7 the [second pilot](../tests/topology_family/a17_marked_joint.py) conditions each cheap-event volume on the necessary mark count. For a binary restriction of site $i$ with cost $s_i$ and for $r=1,2$ compute

$$
M_{i,j,r}=\sum_T 1[s_i(T)\le j]\binom{W(T)}r.
$$

Every surviving tree has at least $K$ marks. When $K\ge r$, the volume available to survivors is therefore at most $\lfloor M_{i,j,r}/\binom Kr\rfloor$. Minimize with the previous bounds for this event, separately in each regional price bucket.

These six rows have one unresolved junction each. For every site with at least eight terminals of each of two forced colors, leave the remaining terminals unconstrained. For the first moment select one marked split with its multiplicity. For the second moment either select twice on the same split with multiplicity $\binom{w_e}{2}$ or select two compatible splits with multiplicity $w_e w_f$. Orient distinct selected sides to be disjoint, complementing the containing side when nested. Count rooted resolutions on each chosen side, then insert their messages in the central component rooted at any remaining terminal. Tabulate the cumulative binary scores as above. Sum each selection with its multiplicity. At maximum threshold both mass totals must equal the corresponding A16 coefficients. Four literal character panels on all 945 seven-terminal trees check every threshold, including repeated marks, ambiguous terminals and crossing splits.

| Volume bound | Rerooted | Palette |
|---|---:|---:|
| Four boxes, native or binary thresholds | 1.35637354 × 10⁷² | 5.85296401 × 10⁷² |
| Four boxes including the first moment | 8.98546951 × 10⁷⁰ | 3.89112070 × 10⁷¹ |
| Four boxes also including the second moment | 1.10897494 × 10⁷⁰ | 4.62572984 × 10⁷⁰ |
| Whole family, native A17 elsewhere | 2.24077770 × 10⁷¹ | 1.48248087 × 10⁷² |
| Whole family, first pilot elsewhere | **1.25503747 × 10⁷¹** | **3.05581818 × 10⁷¹** |

The [combined offline calculation](A17-B17/d6-capacity-joint.tsv) gives 8.00% of the native rerooted upper and 4.19% of the native palette upper. On these four boxes alone the full binary thresholds made no difference. Relating the same site's cost to the mark count on the **same tree** made the large difference.

A promising next experiment would generalize the restricted moments to every box. Carry each selected subtree's binary root mask and cost in the A16 recursion. After contracting selected children, count the resulting red, blue and ambiguous slots. Combine at the next junction with the rooted table above. Start with degree two and test degree three only on classes still dominating the upper. The key measurements are how many distinct color-count states survive, how often they can be reused across columns and how much the upper falls per additional degree.

## Reproduce

Use the research build and the pinned R21, A13 and A16 archives in `../ogi-phylo-results`. The [driver](../tests/topology_family/a17_marked.sh) produces both native panels, replays them, checks independent totals and runs the negative controls. The optional pilots follow those checks.

```bash
set -eu
out=$(mktemp -d)
tests/topology_family/a17_marked.sh /path/to/larch3 "$out/run"
python3 -B tests/topology_family/a17_marked_pilot.py "$out/run" "$out/offline"
python3 -B tests/topology_family/a17_marked_joint.py "$out/run" "$out/offline"
for arm in pilot joint; do
  cmp "$out/offline/d6-capacity-$arm.tsv" "publication/A17-B17/d6-capacity-$arm.tsv"
done
```

For the rerooted native calculation alone, use the same verified A13 continuation.

```bash
set -eu
out=$(mktemp -d)
for step in produce verify; do
  tests/topology_family/a14_case.sh /path/to/larch3 d6 "$step" "$out/run" \
    --regions --distinguish --overlaps --reroot --exact-marks --capacity
done
```

The `--capacity` option requires `--exact-marks`. In `exact-marks.tsv`, `a16_upper` retains the preceding result and `capacity_upper` reproduces the first capacity calculation. The `capacity_counts` and `capacity_prefix` arrays give each excess bucket's optimum count and earliest minimizing prefix. The corresponding `projected_counts` and `projected_prefix` use the stronger restrictions. The `projections` column lists one-based sites and volumes in increasing order of volume, omitting unrestricted sites. The final `upper` includes the stronger projections. As in A16 the `exact-bounds.tsv` ledger compares this count with the earlier bound before exterior multiplication.
