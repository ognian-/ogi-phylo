# B32 · Crossing clades in the d10 neighborhood

[Previous audit](B31-distance.md) · [Starting population](B31-enrichment.md) · [Driver](../tests/topology_family/b32_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/distance/)

**No sequence of up to three rooted NNIs improves any of $7.9613852515\times10^{120}$ named starts at score 629.** The [union](A32-B32/d10-distance-union.tsv) grew by 12.473%. At two moves this holds on all $1.8305453814\times10^{129}$ [B31 starts](A32-B32/d10-distance-coverage.tsv), up 8.671%. Three-move coverage amounts to $4.34919\times10^{-9}$ of this population.

We count rooted binary trees on 297 named tips, with unordered children and a charged reference edge. Each start counts once. For three moves we allow the loss of up to three original proper clades and consider every binary refinement. This covers paths through worse intermediates because a rooted NNI removes at most one original clade. Unrestricted 628 remains open.

## Two moves throughout B31

[Expanding](A32-B32/d10-distance-expanded.tsv) 415,722 compact states and 31,813,929 productions produced 3,472,698 exact Fitch states and 815,446,190 products. Of these states, 3,456,679 admit multiple exterior responses, with 32,650,361 varying cells.

All 3,242,217,315,624 [single orientations](A32-B32/d10-distance-separated.tsv) passed in their original exterior. Relaxing the exterior to allow a second move left 12,560,902 possible improvements in 1,477 groups over 108 sites. Propagating the changes took 13,622,336 lifts and left 1,488 messages. Of 13,635,484,330 [separated queries](A32-B32/d10-distance-bounds.tsv), 17,314,541 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [adjacent pass](A32-B32/d10-distance-adjacent.tsv) found 1,488 complete interior profiles, 115,707 ordered profile pairs and 142,789 exterior domains. Arcs with the same sibling profile and parent exterior domain can reuse prices. At [state 326053](A32-B32/d10-distance-heavy.tsv) this reduced 1,122,736 incoming arcs to 483,178 representatives. Across 10,812,052,402,161,440 adjacent orientations, [balanced and chain windows](A32-B32/d10-distance-shapes.tsv) needed 17,729,806 fresh prices. The 184,599,567 fully evaluated windows yielded no negative bound.

The compact and expanded grammars give identical physical counts. For $n$ trees and $b$ occurrences of internal degree-three vertices, these are $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. A repeated rotation on the same edge restores the start or reduces to one rotation.

Controls include all 759,375 five-mask identities, [64 weighted six-tip cases](A32-B32/d10-distance-sankoff.tsv) and the [five-tip contraction test](A32-B32/d10-distance-domain-checks.tsv) on 64 patterns with 105 sources and 105 targets each.

## Price the two B31 proposals separately

Let $K$ be the [B31 prefix](B31-distance.md#a-further-round-to-test) before the 20-, 33- and 70-tip anchors, and $D$ its final priced family after those anchors. The first proposed change at state 18939 replaces a 20-tip interior within a previously enlarged 22-tip span. State 25818 enlarges a 97-tip span containing a previously changed 47-tip one. No tree visits both states, even though their tip sets are disjoint. The [joint visit counts](A32-B32/d10-distance-visits.tsv) therefore predict additive gains.

We ran the full three-move test separately on the B31 exports. In the [sequential construction](A32-B32/d10-distance-stages.tsv) the active old and new grammars match those exports byte for byte. Reversing the changes and using B31 instead of B30 donors produces the identical prefix $U$.

| State | Tips | Unedited exposed misses | Initial floor | After resolving the exterior | Three-edit interior trials | Mixed exposed trials | Retained prices |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 18939 | 20 | 111 of 111 | 627 | 628 | 2,538,598 | 2,305,434 | 0 |
| 25818 | 97 | 6 of 6 | 585 | 586 | 75,022,005 | 999,635 | 1,715 |
| 28502, later | 93 | 20 of 20 | 587 | 588 | 29,049,917 | 569,391 | 979 |

For the two largest cuts, resolving the [unchanged exteriors](A32-B32/d10-distance-gates.tsv) gains only one point. The [interior computations](A32-B32/d10-distance-literal.tsv) use the actual donor language for the remaining misses. All three rows passed at 629.

## Where the growth comes from

The [named products](A32-B32/d10-distance-history.tsv) establish the following inclusions. Each row contains the preceding family.

| Family | Anchors | Other changes after $K$ | Named starts | Growth |
|---|---|---|---:|---:|
| $D$ | B30 | None | $7.07848766\times10^{120}$ | |
| $E$ | B30 | First two | $7.18198522\times10^{120}$ | 1.462% |
| $F$ | B31 | First two | $7.73492269\times10^{120}$ | 7.699% |
| $G$ | B31 | First two, then ten more | $7.96137844\times10^{120}$ | 2.928% |

Rerunning the [disjoint search](A32-B32/d10-distance-joint.tsv) on $K$ with fresh donors still selects 18939 and 25818. On $U$ there are 1,783 positive offers across 1,498 spans disjoint from the anchors. In one round of pairwise disjoint substitutions the best gain over $F$ is $5.61785419\times10^{118}$. Six pairs tie. This accounts for singletons and triples as well as pairs, with one state per span or all eligible states of each chosen span. The [B30 recurrence](../tests/topology_family/b30_distance_joint.py) bounds joint growth for all choices. We evaluated all opposite-side pairs exactly and bounded the disjoint pairs on the same side separately.

### Why crossing helps

Two spans cross when their intersection and both differences are nonempty. They **cannot both be clades of one rooted tree**. Enlarging one such interior preserves all the accepting contexts of the other. The [batch builder](../tests/topology_family/b32_distance_batch.cpp) uses this fact for nine pairwise crossing spans. Their donor imports share 56,970 of 84,810 [productions](A32-B32/d10-distance-imports.tsv). All nine initial floors were 628. Resolving the exterior raised each to 629. Testing mixed contractions still required 3,301,969 exposed trials.

A tenth change, state 28502 on 93 tips, is disjoint from all nine. Its [exterior size](A32-B32/d10-distance-costs.tsv) rises from 787,309 to 814,929 productions. We priced it on that enlarged exterior, obtaining the pre-anchor family called 'batch' in the history. The [planner](A32-B32/d10-distance-order.tsv) places the 20-, 33- and 70-tip anchors in that order. Reversing the anchors reproduces $G$ byte for byte.

Every [offer](A32-B32/d10-distance-screen.tsv) on $U$ that avoids the anchors intersects exactly one of spans 17068 and 28502. Call the resulting groups left and right. Every left span is disjoint from every right span. Within each group we require pairwise crossing between distinct selected spans and allow multiple states at the same span. A derivation visits at most one selected state per side.

For each state $i$ let $d_i$ be the increase in interior volume and $c_i$ the number of exteriors under the fixed anchors. Let $c_{ij}$ count contexts with both interiors removed. For choices $L,R$ the [exact gain](A32-B32/d10-distance-crossing.tsv) is

$$
\sum_{i\in L\cup R} c_i d_i + \sum_{i\in L,j\in R} c_{ij}d_i d_j .
$$

[One calculation](../tests/topology_family/b32_distance_joint.cpp) changes the right interior and differences the left exterior counts. [A second](../tests/topology_family/b32_distance_cross.py) marks every right occurrence in the unchanged grammar, then propagates those marks down to the left exteriors. All 45,682 pairs agree. Only 38,320 have joint visits. At nine left states and one right, the mixed term adds $9.05030\times10^{116}$, bringing the gain over $F$ to $2.26456\times10^{119}$.

### How far the optimum extends

The [smallest chosen left marginal](A32-B32/d10-distance-optimization.tsv) is $1.30379\times10^{118}$. Even adding every right interaction to an omitted left state gives at most $5.98160\times10^{117}$. Thus the nine are optimal under a nine-state cap for every right selection. With at most one right state the winner is 28502.

For the uncapped calculation, group equal left spans and relax the crossing constraint to incomparability under inclusion. This permits disjoint spans too. We use a [weighted antichain bound](A32-B32/d10-distance-duals.tsv). With integer weight $w$ make $w$ copies of the span. Matching copies along strict inclusions makes chains. A flow of size $f$ therefore covers all copies by $\sum w-f$ chains, an upper bound on the antichain weight. The checker verifies the positive flows, capacities and a matching antichain for each of 28 objectives. If a rival had multiple derivations of the same tree, its derivation count would still bound its named count from above.

The best left marginal solution uses 232 states across 183 spans that actually cross pairwise. Enumerating all 8,548 right choices with this left selection gives six winning right states. Their gain including interactions is $4.37192\times10^{118}$. For each rival, add its right marginals to the sum of **independent maxima** of its interaction columns. Even this relaxation gives at most $4.25228\times10^{118}$ beyond the best left marginal. The final bound uses the six winning columns together with the left marginals and confirms that the left solution stays optimal.

These bounds concern one fixed menu on $U$. The [simultaneous builds](A32-B32/d10-distance-projection.tsv) check uniqueness and containment in B31. The nine-plus-six projection contains $G$ and has $7.97413994\times10^{120}$ starts. The 232-plus-six projection contains both and reaches $7.98630098\times10^{120}$. **Only $G$ contributes to certified coverage.**

## Recheck the prices and transfers

With three contractions inside a retained stem, we use each actual old exterior and optimize over the new interiors. With three exterior contractions, each unchanged new response must transfer to one physical old donor. If both sides change, each uses at most two contractions, with a combined budget of three. Losing the stem leaves two. Each unresolved exposed forest must have a single binary resolution across all sites.

All three anchors passed the original gate. We rebuilt their [exterior forests](A32-B32/d10-distance-frontier.tsv), verified that resolving every surviving forest covers all retained stems and [priced the lost-stem cases](A32-B32/d10-distance-proof.tsv). Across all fifteen changes we independently reconstructed a [physical donor](A32-B32/d10-distance-donors.tsv) for all 127 responses, including 120 literal matches. We recomputed all six [disputed exterior domains](A32-B32/d10-distance-domains.tsv) through three contractions on the uncollapsed grammar. At 33 tips, candidate 9 uses one donor for columns 70 and 176 together.

The 97-tip change has one new closed response at zero edits. Candidate 2 uses old donor 1 at equal price because column 247 can only present exterior mask 1, encoded by bitset 2. Thus the literal zero-edit premise of the [B31 update](B31-distance.md#why-the-updated-prices-can-be-reused) fails here.

At 18939 all seven closed responses transfer literally. We isolated this change with B30 donors and recomputed the first anchor two ways. [Incremental propagation](A32-B32/d10-distance-delta.tsv) from the five states of the changed span touched six terminal forests at budget one and 5,718 at budget two. Exactly 150 two-edit forests were new. None needed mixed pricing. The update took [51,313,105 product trials](A32-B32/d10-distance-isolated.tsv) against 167,630,590 in a direct rerun, with identical terminal keys and prices. These work counts use different implementations.

For the full sequence we used [direct mixed pricing](A32-B32/d10-distance-mixed.tsv) alongside [pair reuse](A32-B32/d10-distance-reuse.tsv). The comparison reinterns complete port vectors and requires each old half to have equal or lower price at the same budget. We reconstructed the [exterior dictionaries](A32-B32/d10-distance-retained.tsv) independently. At budget two, the three exterior menus grew by 470, 1 and 20 forests. All additional forests cleared the lower bound. Every old mixed trial transferred. At 33 tips, six new one-edit interiors meet 12 exteriors. At 70 tips, 135 meet 436. All 58,932 resulting trials passed the intersection bound. Rechecking only those trials after building the frontiers reproduced the result for all 53,209,357 pairs.

## Counting each named tree once

At every step, a synchronized [named product](../tests/topology_family/b32_distance_overlap.cpp) checks uniqueness, retention of the old slice, preservation of every exterior, the new slice's exact intersection with the current grammar and the enlarged union. We recovered all 31 [incoming productions](A32-B32/d10-distance-parents.tsv) by immediate parent and sibling in both active grammars and accounted for 593 marked vertices per common tree. A [deliberate ambiguity](A32-B32/d10-distance-product-control.tsv) changes the self-product count on four tips from two to five. Damaged batches with a nested span, swapped targets and a repeated state were rejected. The prior disjoint planner rejects the crossing pair.

For all fifteen prefixes the [marked predictions](A32-B32/d10-distance-predicted.tsv) match the [physical intersections](A32-B32/d10-distance-overlap.tsv) with $D,E,F$ and B30. The calculation uses separate marked counts on $K$ and $U$, substitutes the earlier interior sizes for each intersection and [separates joint contributions](A32-B32/d10-distance-increments.tsv). In particular $F\cap\mathrm{B30}=E$.

The old families $A,B$ remain disjoint from $G$. Its intersection with $H$ is still $R$, and it contains $X,W,Z,P,N,M,D$. Thus the [union increment](A32-B32/d10-distance-partition.tsv) is exactly $|G|-|D|=8.82891\times10^{119}$. Of these, $5.69587\times10^{119}$ are outside B30.

## A smaller next step beats the fixed menu

Reopen the menu on the batch prefix before the anchors. The [ten separate gates](A32-B32/d10-distance-next.tsv) all need further work. None of the following additional starts has a three-move certificate here.

1. Price states 14469, 31397, 31503, 31518 and 31522. Each has a single unedited exposed forest. Together they recover the nine-plus-six projection. Include 31491 at 92 tips in the same round. Its span is strictly inside the 93-tip change and crosses all five other proposed spans.
2. On the enlarged exterior, test 21930 through 21933, four states sharing a 21-tip span and donor 62087. That span contains the earlier 20-tip change at 19863. State 21930 has the highest individual gain per first exterior product, while 31491 has the highest individual gain. Preserve each state's accepting contexts and recheck all three anchors.
3. Compare with adding the other 223 left states on the earlier fixed menu. A separate [named construction](A32-B32/d10-distance-reopened.tsv) with the ten reopened changes gives $7.98793070\times10^{120}$ starts, beating the 232-plus-six optimum by $1.62971\times10^{117}$. The intersection is only $7.97448537\times10^{120}$. Together the projections contain $7.99974630\times10^{120}$ distinct starts, 0.482% above $G$.

Repeat the two-move sweep on the [new B32 population](B32-enrichment.md).

## Replay

The first command verifies [archive hashes](A32-B32/d10-distance-pins.sha256), reconstructs physical donors and exterior domains, checks the optimization witnesses and compares the derived tables. The second runs the full acquisition into a fresh output directory with Bash, Python 3.11 or newer, C++20 g++, GMP and zstd. Reserve 26 GiB available memory and 4 GiB disk.

~~~bash
tests/topology_family/b32_distance.sh --check \
  ../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/distance ../ogi-phylo-results
tests/topology_family/b32_distance.sh /scratch/distance ../ogi-phylo-results
~~~

We acquired this archive in stages, reusing existing B28, B29 and B31 helper executables while the two-move sweep ran. The acquisition session ended during the adjacent scan. We restarted that reader from state zero on the complete 1,012 MiB compressed snapshot. The driver compiles the helpers from source and runs the two parts sequentially. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.
