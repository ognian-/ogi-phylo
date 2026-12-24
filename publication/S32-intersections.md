# S32 · Counting simultaneous site minima

[Color cores](S32-cores.md) · [Signed counter](../tests/topology_family/s32_intersect.py) · [Tests](../tests/topology_family/s32_intersect_check.py) · [Centroid fallback](U32.md)

The [first index](S32-cores.md#several-columns) leaves 432 cases with more than one informative multistate partition. The signed counter handled **all 432**. On 208 it counted all 1,042 winning trees summed over inputs. On 224 the intersection was empty, certifying that at least one change beyond the column floors is necessary. A zero is useful evidence for a lower bound. It gives no family at the higher price.

## A four-tip obstruction with the ancestor fixed

| Terminal | First | Second | Third |
|---|---|---|---|
| Ancestor | A | A | A |
| 0 | A | A | C |
| 1 | A | C | A |
| 2 | C | C | G |
| 3 | C | G | C |

The columns need one, two and two changes individually. **Every pair can attain its combined floor on exactly one named topology.** Yet all three together require six changes, attained on three trees. The pairwise witnesses disagree. A proof procedure that checks only pair compatibility would miss this extra unit. The [complete chart](../tests/topology_family/u32_blocks.py) reached the optimum and recovered the three distinct names.

This is minimal for pairwise attainability without joint attainability, by named tip count, number of sites and alphabet size. Two columns cannot fail the joint test while passing every pair. On at most three tips plus the ancestor, every column of three or more colors has at most one repeated color, hence imposes no condition. Binary constraints are individual splits, and pairwise compatible splits have a common refinement. The same binary argument holds at every size.

We used the first appearance of each state to normalize column symbols, fixing the ancestor as A. We retained named rows and ignored repeated copies, column order and universally optimal columns. At four tips there are ten informative binary and fifteen informative ternary columns. Of the 2,300 triples, [200 fail jointly despite all pairs passing](A32-B32/s32-triples.tsv). Sixty have a binary and two ternary columns, the other 140 have three ternary columns. Every one needs exactly one additional change. These counts retain permutations of the named tips. All returned families agree with exhaustive Sankoff scoring.

## Multiply indicators on the same physical tree

Write $I_R(T)$ for the indicator that the rooted tree $T$ displays every split in $R$, oriented away from the ancestor. Multiplication is set union, $I_R I_S=I_{R\cup S}$. A crossing union is identically zero. The sum of $I_R$ over all named trees is the ordinary free-refinement product of the laminar hierarchy.

For each skeleton $H$ of one column, take its edge splits $E_H$. At each color, consider every pair of incident ports. Form the global split separating their two entire components from the rest of the terminals. Collect these forbidden splits in $F_H$. The exact indicator of this skeleton is

$$
I_{E_H}(T)\prod_{b\in F_H}\big(1-I_{\{b\}}(T)\big).
$$

To see this, cut a tree along the skeleton edges. Each colored vertex has an arbitrary local binary resolution with its color terminals and the prescribed ports. Every uncolored skeleton vertex has degree three, so there is no choice there. The colored resolution is exactly a minimal core when it has no cherry of two ports. A larger branch of ports alone also contains such a cherry. A port cherry is precisely the forbidden global split because the two port components already have their boundary edges. Singleton colored vertices require no local resolution. This proves both directions, including cases with ports on the ancestral side.

Add these disjoint skeleton indicators for a column. Expand the products algebraically, combine equal requirements and delete zero coefficients. Coefficients **can be negative**. For four repeated colors the reduced indicator has 19 positive unit terms and twelve terms of weight $-2$. Their total on any single physical tree is zero or one.

Multiply the column indicators, processing shorter expansions first. Equivalent column partitions are idempotent while every copy still contributes to the price. Sum each remaining indicator over the entire universe by its laminar count. The result is a count of **named trees**, with no multiplicity from labels of internal vertices. Insert additional clade requirements, or both children and parent of a rule, to count those events. This is a linear combination of counts. Its terms cannot be sampled as disjoint positive alternatives.

There is no uniform size bound as the number of distinct partitions grows. The prototype stops before exceeding one million term products by default and raises `Limit`. A budget stop has no numerical meaning. A positive count is an exact optimum count because the summed floors are then attained. To recover the actual optimum when the count is zero, use a search or chart that can admit excess.

## Checks and boundaries

- On the [432 residual cases](A32-B32/s32-products.tsv) we evaluated the indicator separately on **every possible named tree** and tested 78,111 clade or rule frequencies. The largest product bill was 342. On every other S31 guard the count agrees with the positive conditioned index.
- [Five two-column patterns](A32-B32/s32-grids.tsv) were tested at seven sizes through 127 tips, with symbol recodings and copies. Each distinct observed pair is an edge of a bipartite graph on the two alphabets. A cycle prevents joint convexity. Restrict to the observations of the cycle. With $v$ vertices, one needs at least $v-1$ changes to connect the $v$ distinct pairs while the two floors sum to $v-2$. Conversely in a forest, join all edges incident to each color by a tree on those observations. The resulting union is a tree per connected component. Connect components, attach repeated observations, and resolve multifurcations preserving labels. Each color remains connected. This checks emptiness independently, including 21 positive and 14 empty cases. At 8, 10 and 12 tips both prices at the floor and 2,802 positive frequencies were checked against the chart. The large grid tests check existence and copy identities, with no second enumeration of the astronomical counts.
- The [driver](../tests/topology_family/s32_insert.sh) includes the signed checks under `--audit`. The following example illustrates how the floor changes after a failed intersection.

~~~bash
PYTHONPATH=tests/topology_family python3 -B - <<'PY'
from itertools import combinations
from s32_intersect import Intersection
columns = ["AAACC", "AACCG", "ACAGC"]
def solve(cols):
    ua, *tips = map("".join, zip(*cols, strict=True))
    return Intersection(ua, tips)
assert [solve(p).count for p in combinations(columns, 2)] == [1, 1, 1]
f = solve(columns)
assert (f.score, f.count) == (5, 0)
PY
~~~

The next experiment should make the zero result actionable beyond the extra unit. Use the failed group as a certificate, search only the possible allocations of excess, and recombine optimal physical families without counting a tree twice. Test signed counts against a positive representation before depending on sample or rank access.
