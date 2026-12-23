# B26 · Three compulsory cuts on d10

[B25 anchor and proofs](B25-distance.md) · [Named panel construction](../tests/topology_family/b26_distance_panels.py) · [Cut DP](../tests/topology_family/b26_distance_proof.cpp) · [Replay](../tests/topology_family/b26_distance.sh)

**No sequence of at most three rooted NNIs improves any of $6.7198460863 \times 10^{114}$ distinct starts at 629.** This [union](A26-B26/d10-distance-union.tsv) is 129.78 times the B25 result. The smallest graft added the most starts and required no new mixed prices. The 34-tip graft needed a fresh contraction test at the stem.

D10 has 297 named tips, unordered binary children and a charged reference edge. We count starting trees once across all panels, even when many starts lead to the same endpoint. The radius-three union comprises $5.17 \times 10^{-14}$ of B25 full. Neither local exclusion nor the number of tied starts closes the unrestricted **628–629** interval.

## Pay for additional coverage

Keep B25's certified anchor $X$ and its four companions $A,B,G_A,G_B$. Find every mandatory single-state span in $X$ of at most 34 tips having a unique state and a larger interior language in B25 full. The 34-tip limit includes the obstruction from B24. There are ten [eligible spans](A26-B26/d10-distance-cuts.tsv). The three maximal ones are disjoint.

At each step splice the B25 interior of one remaining cut into the last selected panel. Keep every exterior state and product. Recount named intersections against the prior five panels and verify inclusion of the predecessor. Rank by the size of the enlarged union minus the size already certified. The [six proposals](A26-B26/d10-distance-panels.tsv) give this selection sequence.

| New cut | Previous interior count | Full interior count | Selected panel size | Added distinct starts |
|---:|---:|---:|---:|---:|
| 34 | 43,640,021,014,364,160 | 525,553,561,136,212,875 | $6.1494935 \times 10^{113}$ | $5.6340510 \times 10^{113}$ |
| 26 | 684,057,150 | 2,790,808,830 | $2.5088636 \times 10^{114}$ | $1.8939142 \times 10^{114}$ |
| 10 | 756,819 | 2,027,025 | $6.7196109 \times 10^{114}$ | $4.2107473 \times 10^{114}$ |

Every winning panel $H$ contains $X,G_A,G_B$. The two remaining B24 panels $A$ and $B$ are disjoint. Thus each stage contributes a certified union of size

$$
 |H| + |A| + |B| - |H\cap A| - |H\cap B|.
$$

The first-round alternatives without the 34-tip replacement keep exactly the 34-tip interior of $X$. Neither $A$ nor $G_A$ can meet such an alternative $Y$. Its intersection with $G_B$ lies inside $X$, since $G_B$ has $X$'s exterior. Its marginal coverage is therefore $|Y|-|X|-|Y\cap B|+|X\cap B|$. The products preserve state identity on repeated spans. No coverage is credited for a match between Fitch masks.

An independent [full-language product](../tests/topology_family/b26_distance_overlap.cpp) checks that the final panel is entirely in B25 and counts its intersection with B24. All earlier certified starts lie in B24. Consequently the [new starts outside B24](A26-B26/d10-distance-overlap.tsv) total $8.0891154806 \times 10^{112}$, or 1.20% of the union. Most of the gain comes from certifying existing starts.

## Which mixed edits need an actual price?

Use [B23's contraction radius](B23-distance.md). Losing at most three old proper clades means contracting at most three internal edges and refining the resulting multifurcations arbitrarily. This includes every sequence of at most three rooted NNIs, even through uphill intermediates. Each successive proof uses the previous panel's exclusion as a premise. The named products and the exclusion DP have separate roles.

The [two-sided chart](../tests/topology_family/b26_distance_shell.hpp) treats the charged reference as a leaf. At the old root the outer branch is that leaf. Moving down one edge, the next outer branch joins the sibling and the preceding outer branch. The collapsed exterior grammars must agree product by product under the splice. Inside and exterior counts are checked independently at their common compulsory state.

The pricing chart subtracts the same 149 constant private changes as B23. Each side records every relevant multiset of complete Fitch vectors together with its minimum accumulated cost. The B23 absorption and dominance rules still apply. In particular a branch accepting a superset at every site can be reattached as sister to the narrower branch at no extra price. The chart keeps both exposed frontiers and the responses obtained by resolving them. A new interior record can use the preceding proof when the corresponding frontier has the same masks and a no-greater cost at an equal or smaller budget. The unchanged exterior can then realize the same completion. This implication transfers exclusion only.

Let $h$ and $d$ count contractions on the interior and exterior sides, excluding the stem.

* **Stem retained.** Here $h+d\le 3$. All unedited interior responses must transfer. This covers $d=3$. For $d=0$ test a site floor on the interior against each original exterior. If needed, replay the full B23 contraction DP through three just below the cut. For $h,d>0$ join each unmatched resolved interior against the actual changed outer responses.
* **Stem contracted.** Here $h+d\le 2$. Each side exposes up to two initial branches plus one per contraction. At most six ports meet. For each unmatched exposed interior use the actual outer frontiers through depth $2-h$. If bounds leave room for a gain, hold one port out as the root, resolve the other five or fewer coherently, and join the root port. The charged leaf is still present. Reorientation is legitimate because every edge has the same symmetric unit change cost.

The **site floor** adds the price already paid in the exterior forest. At a site let $M$ be the set of forced singleton bases among the interior tips. Connecting these bases costs at least $|M|-1$ when $M$ is nonempty. If an exterior port misses $M$, either its interior price must rise or a further base must be connected. With empty $M$ a common base is necessary for zero additional price. For disjoint pairs of biallelic sites witnessing all four gametes inside the cut, add another change whenever neither site has already paid an extra change. Two single changes on one tree would require compatible splits. Finally, for an actual pair of frontiers their combined branch price plus one per site with empty all-port intersection gives another lower bound.

| Cut | Site floor including offset | Exterior misses on unchanged stem | New exposed records at budgets 0 / 1 / 2 | Mixed open trials | Passed to refinement |
|---:|---:|---:|---:|---:|---:|
| 34 | 629 | 0 | 62 / 571 / 2,438 | 44,095,915 | 18,972 |
| 26 | 627 | 13 | 0 / 0 / 37 | 27,306 | 0 |
| 10 | 629 | 0 | 0 / 0 / 0 | 0 | 0 |

The [proof receipts](A26-B26/d10-distance-proof.tsv) show that every resolved response transferred through budget two. The 34-tip bound with unchanged exterior uses 30 forced changes and two pair bonuses. With the stem contracted, 275,094 resolved responses were priced explicitly. The 26-tip floor missed despite three pair bonuses. A local replay over 11,220,440 products closed that case. Its 37 new exposed records already use both available interior contractions. They only need the 738 unedited outer frontiers. The last graft reused the entire mixed proof despite multiplying the panel size by 2.68.

## Two moves on B25 full

**No sequence of at most two rooted NNIs improves any of the $1.2996303180 \times 10^{128}$ B25 starts at 629.** This includes uphill intermediates. The [starting count](A26-B26/d10-distance-coverage.tsv) is 2.1494 times the previous two-move coverage. The larger [B26 construction](B26-enrichment.md) awaits its own two-move audit.

The [raw lift](../tests/topology_family/b26_distance_check.cpp) refines 409,605 compact states and 22,346,256 products in memory into [3,300,714 exact states and 473,685,407 products](A26-B26/d10-distance-expanded.tsv). It verifies named counts at every compact state and the charged root score at every raw root. The separated and adjacent passes consume the same exterior and receiver snapshot. Compression affects only scratch storage.

The [first sweep](A26-B26/d10-distance-separated.tsv) covered 735,612,203,978 orientations. Allowing an exterior edit left 3,481,600 potential gains in 987 groups. Propagating the changed responses through the grammar produced 998 messages and 7,848,123,632 separated queries. Of these, 14,747,094 required full bounds. No negative bound remained in the [sibling, chain or fork cases](A26-B26/d10-distance-bounds.tsv).

**A repeated projection dominated the work.** State 279112 has 1,018,711 incoming arcs. Repeatedly expanding its exterior site menus exhausted the B25 cache, which clears after 12 million entries. Yet the entire [5,000-state interval](A26-B26/d10-distance-heavy.tsv) containing this state advanced the count of windows requiring full pricing by zero. The initial checker was stopped at this bottleneck.

The [replacement checker](../tests/topology_family/b26_distance_adjacent.cpp) groups incoming arcs by their sibling's entire Fitch vector and the parent's complete exterior domain. State 279112 has 509,361 such classes. For states above 4,096 incoming arcs it retains these classes and their site projections until the last chain centered at that state. It prices each distinct ordered four-vector tuple against the same full exterior domain, shape and first potential gain site. The original degree determines the number of windows, and multiplying the two branch multiplicities counts all represented hits. A site with four identical interior masks can be skipped during pricing. All eight endpoints have cost zero there if the fifth mask intersects the common mask, and one otherwise.

The [adjacent pass](A26-B26/d10-distance-adjacent.tsv) covered 1,660,342,449,313,128 orientations. Across [both shapes](A26-B26/d10-distance-shapes.tsv) only 19,762,175 fresh prices were needed. The 102,606,852 fully evaluated windows produced zero negative bounds. Repeating an edge either restores the start or reduces to one move. The independent physical choice counts agree on the compact and expanded grammars.

## Replay

Use Bash, g++ with C++20, GMP, Python 3.11 or later, and zstd. Reserve 2 GiB of scratch disk and 16 GiB of available memory for serial replay. The compressed temporary snapshot occupied 683 MiB here. The campaign overlapped stages on a thermally throttled host, so the work counts are preferable to wall times. The first command checks the archived receipts and recomputes the compact summaries without writing files. The second runs the full serial experiment into a new directory.

~~~sh
tests/topology_family/b26_distance.sh --check ../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/distance
tests/topology_family/b26_distance.sh /scratch/b26-distance ../ogi-phylo-results
~~~

Both modes validate the deterministic [pins](A26-B26/d10-distance-pins.sha256). The full driver verifies the source observations, both full grammars and historical distance receipts before rebuilding the checkers. It repeats all 759,375 five-mask cases. On panel A the in-memory lift matches B25's text-based run. Forcing the new grouping at every degree reproduces every shape counter over 533,117,144 orientations.

The [Sankoff controls](A26-B26/d10-distance-sankoff.tsv) enumerate all 945 rooted binary six-tip trees for each of 64 weighted instances. Each instance has one to four tied starts sharing a compulsory three-tip clade. The small test prices exposed and retained frontiers directly, including zero on either side. The minima agree in all 64 cases, including 59 with improvements and 34 with multiple starts.
