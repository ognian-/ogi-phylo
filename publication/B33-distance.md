# B33 · Reopened d10 stems and shared donors

[Previous audit](B32-distance.md) · [Starting population](B32-enrichment.md) · [Driver](../tests/topology_family/b33_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/distance/)

**No sequence of up to three rooted NNIs improves any of $8.6100564654\times10^{120}$ named starts at score 629.** The [union](A33-B33/d10-distance-union.tsv) grew by 8.148%. At two moves this holds on all $1.9931507820\times10^{129}$ [B32 starts](A33-B33/d10-distance-coverage.tsv), up 8.883%. The three-move fraction is $4.31982\times10^{-9}$.

We count rooted binary trees on 297 named tips, with unordered children and a charged reference edge. A start counts once. The three-move test allows up to three original proper clades to disappear and considers all binary refinements. Each rooted NNI removes at most one original clade, so paths through worse intermediates are covered. Unrestricted 628 remains open.

## Two moves throughout B32

[Expanding](A33-B33/d10-distance-expanded.tsv) 415,859 compact states and 32,812,180 productions produced 3,479,845 exact Fitch states and 855,665,111 products. Of these states, 3,464,441 admit multiple exterior responses, with 32,816,367 varying cells.

All 3,383,009,584,146 [single orientations](A33-B33/d10-distance-separated.tsv) passed in their original exterior. Relaxing the exterior to allow a second move left 12,781,503 possible improvements in 1,483 groups over 108 sites. Propagating the changes took 13,649,196 lifts and left 1,494 messages. Of 14,224,182,842 [separated queries](A33-B33/d10-distance-bounds.tsv), 17,365,567 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [adjacent pass](A33-B33/d10-distance-adjacent.tsv) found 1,488 complete interior profiles, 115,707 ordered profile pairs and 141,246 exterior domains. Arcs with the same sibling profile and parent exterior domain can reuse prices. At [state 326094](A33-B33/d10-distance-heavy.tsv) this reduced 1,125,088 incoming arcs to 478,078 representatives. Across 11,591,088,890,125,280 adjacent orientations, [balanced and chain windows](A33-B33/d10-distance-shapes.tsv) needed 17,675,180 fresh prices. The 186,501,465 fully evaluated windows yielded no negative bound.

The compact and expanded grammars give identical physical counts. For $n$ trees and $b$ occurrences of internal degree-three vertices, these are $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. A repeated rotation on the same edge restores the start or reduces to one rotation.

Controls include all 759,375 five-mask identities, [64 weighted six-tip cases](A33-B33/d10-distance-sankoff.tsv) and the [five-tip contraction test](A33-B33/d10-distance-domain-checks.tsv) on 64 patterns with 105 sources and 105 targets each.

## Six crossing changes, four aliases and three anchors

We started from $K$, the [B32 batch prefix](B32-distance.md#a-smaller-next-step-beats-the-fixed-menu) after state 28502 and before the 20-, 33- and 70-tip anchors. The ten proposed changes replace one exact state's interior at a time, keeping all its accepting contexts. We use B32 donors throughout.

* The six right spans at 14469, 31397, 31503, 31518, 31522 and 31491 cross pairwise. Two crossing spans cannot both occur as clades of one rooted tree. These six [active slices](A33-B33/d10-distance-stages.tsv) matched the B32 exports byte for byte, including the 92-tip change inside the earlier 93-tip replacement.
* The four states 21930 through 21933 use one 21-tip span and a shared donor, image 62087. That span contains the earlier 20-tip change at 19863. This time both the licensed interior and [accepting exteriors](A33-B33/d10-distance-updated.tsv) grow. We recomputed all four active cases, including all six prior changes. Only 31491 co-occurs with 21930. Every other alias co-occurs with all six right states.
* The resulting prefix is $V$. We reinstalled all three anchors, with refreshed donors and exteriors, yielding $G$. No later exterior was priced on a stale grammar.

The [anchored counts](A33-B33/d10-distance-crossing.tsv) isolate each contribution. Holding the three B32 anchors fixed, the six right changes add $2.26619\times10^{118}$ starts. The four aliases contribute $5.93555\times10^{117}$ alone plus $7.38595\times10^{114}$ from simultaneous use with a right change. The latter term is positive despite the exclusive choices within each group.

## Ordering thirteen steps

We deliberately priced the six crossing changes before the aliases so we could compare the new alias exteriors to B32. It costs 9,553,676 raw exterior productions, 111,415 above the minimum.

Each subset of installed changes has a possible next step for every remaining state. [The builder](../tests/topology_family/b33_distance_batch.cpp) counts the raw productions needed to price that step by marking paths in the old grammar, conditional on visiting that state. It stops before counting the selected interior. Every path to an exterior production can meet at most one of the other selected states. If any path bypasses all of them the production survives. Otherwise it disappears only once every state on those paths has been replaced. A donor production enters as soon as any of its active owners is installed. A shared production counts once. Summing the old and new charges over subsets gives every transition cost.

[A separate traversal](../tests/topology_family/b33_distance_order.py) rebuilds the [conditional charges](A33-B33/d10-distance-charges.tsv) in Python from the original child lists, checking which states may co-occur from joint named visits. It verifies all 53,248 costs. A subset recurrence minimizes total exterior work, then counts all paths of minimum total respecting the optimal peak. This covers [6,227,020,800 orders](A33-B33/d10-distance-schedule.tsv).

[Putting the four aliases first](A33-B33/d10-distance-order.tsv), then the crossing changes and finally the anchors, gives a minimum of 9,442,261 products. In all, 85,680 orders attain it. The measured order and these minima all attain the least possible peak of 1,169,656. Reversing the measured order costs 44,829,914 products. This metric counts products before collapsing equivalent languages and before the priced forest calculations.

## Price all ten changes on their active exteriors

When the changed stem is retained, a replacement can use an old interior whose price is no higher on any admissible exterior. A contraction below it can also leave a forest to resolve. If the stem disappears, its contraction consumes one move, leaving at most two for the interior and exterior together. The test allows one binary resolution per exposed forest across all sites.

All ten [initial gates](A33-B33/d10-distance-gates.tsv) stop below 629. Resolving each unchanged exterior improves the floor for five of the six crossing changes by one. The [full computations](A33-B33/d10-distance-literal.tsv) then use the actual donor language for every remaining case. All passed.

| State | Tips | Unedited exposed misses | Initial floor | After resolving the exterior | Three-edit interior trials | Mixed exposed trials |
|---:|---:|---:|---:|---:|---:|---:|
| 14469 | 71 | 1 of 1 | 606 | 607 | 22,557,440 | 163,761 |
| 31397 | 82 | 1 of 1 | 593 | 594 | 18,029,582 | 188,132 |
| 31503 | 61 | 1 of 1 | 617 | 617 | 12,001,669 | 106,271 |
| 31518 | 92 | 1 of 1 | 587 | 588 | 31,714,248 | 181,983 |
| 31522 | 86 | 1 of 1 | 595 | 596 | 23,261,958 | 28,648 |
| 31491 | 92 | 18 of 18 | 588 | 589 | 21,532,794 | 625,410 |
| 21930 | 21 | 16 of 16 | 628 | 629 | 0 | 1,511,883 |
| 21931 | 21 | 17 of 17 | 628 | 629 | 0 | 0 |
| 21932 | 21 | 22 of 23 | 628 | 629 | 0 | 0 |
| 21933 | 21 | 5 of 6 | 628 | 629 | 0 | 0 |

For 21930 the exterior grows from 421,437 to 461,116 products. Five of eight unedited closed responses transfer only after accounting for the exterior. All five use donor 0 at equal cost. The [disputed columns](A33-B33/d10-distance-domains.tsv) are 20 and 221 with exterior mask 4, and 196, 202 and 278 with mask 8. The other three aliases transfer all eight responses literally. This shared image therefore requires a different calculation for the first alias.

Across the thirteen steps, all 114 responses have [physical donors](A33-B33/d10-distance-donors.tsv) and 101 transfer literally. At 14469 and 31503, the sole differing column 247 has exterior mask 1. At 8797, candidate 9 uses donor 0 for both columns 70 and 176. We rebuilt each disputed domain through three contractions on the uncollapsed grammar.

## The three anchors under changed exteriors

All three refreshed anchors passed the original gate. We rebuilt their [exterior forests](A33-B33/d10-distance-frontier.tsv), verified that resolving every surviving forest covers all retained stems and [priced the lost-stem cases](A33-B33/d10-distance-proof.tsv).

| Tips | Prior exterior products | New exterior products | Unedited forests | One edit | Two edits |
|---:|---:|---:|---:|---:|---:|
| 20 | 698,202 | 746,530 | 83 | 2,599 | 47,618 |
| 33 | 1,023,019 | 1,073,534 | 2 | 34 | 838 |
| 70 | 1,113,583 | 1,169,656 | 9 | 713 | 41,491 |

The larger grammars had **exactly the same 93,387 terminal exterior responses at the same prices**. We [verified this independently](A33-B33/d10-distance-retained.tsv) by reconstructing the dictionary of complete port vectors for each budget. This equality holds after taking minima. It does not imply equality of the physical exteriors.

The [interior changes](A33-B33/d10-distance-changes.tsv) matter even though no common key changed price. At budget one, one key disappears at each of the 33- and 70-tip anchors, while five and 172 keys enter. A net change in count would miss both losses. Comparing whole keys in a shared dictionary [transfers](A33-B33/d10-distance-reuse.tsv) 53,208,909 pairs. The refresh removes 448 old pairs and introduces 75,052 new ones. The total agrees with [direct mixed pricing](A33-B33/d10-distance-mixed.tsv) on all 53,283,961 pairs.

### A conflict visible only on the exposed ports

A separate [Python calculation](../tests/topology_family/b33_distance_residual.py) reconstructs the forced bases, incompatible pairs and the one-edit exterior screen. It tests each [removed and added interior](A33-B33/d10-distance-incremental.tsv) on those exteriors. All but nine additions pass the bound that charges one for each column with no common base across ports. These nine combine three new interiors with three exteriors on the 70-tip change.

At state 31926 the stem connects a 70-tip donor from image 326147 to an accepting exterior. The exterior includes the charged reference. Contracting the stem exposes two branches on each side. In each survivor a second contraction opens one of the exterior branches into two and a third does the same on the interior. This leaves **three exterior and three interior ports** at the same vertex. Each port describes an entire branch by its minimum-cost bases at the exposed end. Attaching that branch to a base in the set costs nothing extra. A base outside the set costs at least one, attained by changing the connecting edge. The branch costs are already in the base price of $384+90+149=623$ for exterior, interior and private changes respectively.

After omitting columns with a common base, each of the nine cases has exactly the following masks. Columns and port positions are zero-based. Each digit is one singleton mask.

| Column | Exterior ports 0–2 | Interior ports 3–5 |
|---:|:---:|:---:|
| 125 | 228 | 888 |
| 160 | 441 | 111 |
| 228 | 888 | 288 |
| 274 | 414 | 144 |
| 286 | 282 | 222 |

These five columns bring the initial bound to 628. Columns 125 and 274 exhibit all four combinations, so a single tree cannot realize each with just one change. The same holds for 160 and 274. Both conflicts use column 274, allowing **one** extra point and reaching 629. The repeated split at 125 and 160 forces ports 0 and 1 together at every tie. A tree missing this split costs at least two extra points above 628.

The C++ test evaluated 54 additional prices across these nine survivors. As a control, the [Sankoff replay](A33-B33/d10-distance-resolutions.tsv) enumerates all 105 binary refinements with one port fixed for each survivor. Each time, 15 refinements cost 629, 15 cost 630 and 75 cost 631. These are local response calculations. The refinements add no named starts to the union. The exterior and interior indices refer to zero-based data rows of the archived 31926 files [exterior.tsv](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/distance/batch/31926/exterior.tsv) and [changed.tsv](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/distance/batch/31926/changed.tsv).

## Count the new starts once

The [named products](../tests/topology_family/b33_distance_overlap.cpp) check the unique derivation of each tree, the preservation of every old active slice and the exact intersection of each new slice with the current grammar. At each step we recover every immediate parent and sibling from the synchronized product. The thirteen interventions exercise 26 [incoming productions](A33-B33/d10-distance-parents.tsv). Each common tree contributes 593 marked vertices. Deliberately allowing a second derivation of one of two four-tip trees increases the [self-product](A33-B33/d10-distance-product-control.tsv) from two to five. Batches with nested spans, swapped targets and repeated states were rejected. The prior disjoint planner rejects the crossing pair.

For the four aliases we checked old and new **B32 probe** slices against the updated active slices. All four exteriors strictly grew. The licensed image grew from 1,904,609,700 to 1,905,800,400 named interiors. All 24 [pairwise intersections](A33-B33/d10-distance-aliases.tsv) between distinct aliases are empty, including old versus new in either direction.

We also [marked joint visits](A33-B33/d10-distance-visits.tsv) on $K$ independently. Substituting B31 donor sizes at each updated mark predicts the intersection with B31. Substituting them only at the anchors, or at the anchors and first five right changes, predicts two additional historical intersections. The [predictions](A33-B33/d10-distance-predicted.tsv) agree with the [physical counts](A33-B33/d10-distance-overlap.tsv) throughout. The [increment table](A33-B33/d10-distance-increments.tsv) splits each gain by the set of interiors that actually changed.

Let $D$ be the final priced family in B32, $E$ its projected ten-state reopening, and $C$ its projected fixed-menu optimum with 232 left and six right states. Then $D\subset E\subset G$ and $G\cap\mathrm{B31}=E$. The [intersection](A33-B33/d10-distance-history.tsv) with $C$ is exactly $E\cap C$, or $7.97448537\times10^{120}$ starts. The old families $A,B$ are disjoint from $G$, which meets $H$ in $R$ and contains $X,W,Z,P,N,M$ and the B31 final family. The union therefore grows by $|G|-|D|=6.48671214\times10^{119}$.

Of these additions, $6.22118961\times10^{119}$ are outside B31. Refreshing only the anchors accounts for $6.20066406\times10^{119}$ of that amount. The rest require both the ten-state reopening and the new donor population. The [partition](A33-B33/d10-distance-partition.tsv) distinguishes the two old projections and the two sources of new starts.

## What reopening buys beyond the priced families

We compared the same [two-sided crossing model](B32-distance.md#how-far-the-optimum-extends) on $K$ and $V$ with B32 anchors. Each selected span must avoid the anchors. Within one side, distinct selected spans must cross, and equal-span states are exclusive. Every left span is disjoint from every right span. A derivation visits at most one selected state per side.

For a marked state $i$ let $d_i$ be the increase in interior volume. With the anchors installed let $c_i$ count exteriors and $c_{ij}$ count contexts with two specified holes. The gain for a selection is the sum of $c_i d_i$ plus $c_{ij}d_i d_j$ over selected left-right pairs. A [conditional derivative](../tests/topology_family/b33_distance_joint.cpp) and an [independent marker pass](../tests/topology_family/b33_distance_cross.py) agree on all pairs.

| [Menu](A33-B33/d10-distance-screen.tsv) | Left states | Right states | Pairs with joint visits | All right choices | Winning left + right | Projected starts |
|---|---:|---:|---:|---:|---:|---:|
| $K$ | 1,927 | 25 | 40,993 of 48,175 | 8,110 | 491 + 6 | $8.72343257\times10^{120}$ |
| $V$ | 1,923 | 19 | 31,363 of 36,537 | 2,102 | 491 + 8 | $8.74028209\times10^{120}$ |

On both menus the left optimum uses 380 spans. Grouping states at equal spans lets us upper-bound the marginal objective by the maximum weighted antichain under strict inclusion. That relaxation also allows disjoint spans. A set of pairwise crossing spans attains the upper bound. [Flow certificates](A33-B33/d10-distance-duals.tsv) give the bound for this marginal objective, each right interaction column and the final joint left objective conditional on the winning right selection.

For each rival right selection, add its marginals and the separate maxima of its interaction columns to the left marginal optimum. Across all [rivals](A33-B33/d10-distance-optimization.tsv), this bound stays strictly below the winning joint volume. Rechecking the left optimum with all winning columns together closes the last case. The results apply to the stated one-round menus. **Additional projected starts have no three-move certificate here.**

## A two-state comparison for the next run

On $K$, the best right set is exactly the six we used. The left optimum differs from the four aliases. The projected family on $K$ omits $5.74507\times10^{117}$ starts from $G$. On $V$, keeping all priced changes and reopening the menu admits a larger optimum. [Direct constructions](A33-B33/d10-distance-projection.tsv) check the named volume, uniqueness, inclusion in B32 and overlaps for each selection.

B32's remaining 223 left changes occupy 174 spans. Reopening those spans on $V$ gives 226 positive changes and $8.62640231\times10^{120}$ starts, containing both $C$ and $G$. The [pairwise intersections](A33-B33/d10-distance-comparison.tsv) show that the $V$ optimum contains the $K$ optimum. The 226 changes still supply $1.31644\times10^{118}$ starts outside the $V$ optimum. The union of these two projections reaches $8.75344646\times10^{120}$.

Compare that with two [individual changes](A33-B33/d10-distance-costs.tsv), 29645 at 31 tips and 33903 at 78 tips. Together they would reach $8.62581645\times10^{120}$.

State 29645 wins among individual left changes even if we credit each rival with all of its possible interactions. Holding 29645 fixed, state 33903 gives the best single right change. The best crossing family on the right has eight states, 15124, 15440, 15491, 15519, 33903, 33952, 34005 and 34143. The full optimum uses the same eight. Combining one left and eight right changes would give $8.63325637\times10^{120}$ starts.

Price 33903 and 29645 first. Their [initial gates](A33-B33/d10-distance-next.tsv) miss on all 96 and 217 unedited exposed forests, with floors 594 and 625 respectively. The [120 possible orders](A33-B33/d10-distance-next-order.tsv) favor 33903, 29645, then the 20-, 33- and 70-tip anchors at 1739, 9469 and 34608. Interchanging the 31- and 20-tip steps ties at 4,567,203 exterior products. Putting 29645 first, then 33903 and the anchors, costs 4,580,560.

Test both orders on their actual exteriors. Recheck the anchors against the [named intersections](A33-B33/d10-distance-comparison.tsv). Test the port conflict bound on all mixed survivors, measuring the avoided price calculations and its own cost. Repeat the two-move audit on the B33 population.

## Replay

The first command verifies [archive hashes](A33-B33/d10-distance-pins.sha256), independently reconstructs physical donors, disputed exterior domains, marked counts and production costs, checks the optimization witnesses and compares the derived tables. The second runs the full acquisition into a fresh output directory with Bash, Python 3.11 or newer, C++20 g++, GMP and zstd. Reserve 26 GiB available memory and 4 GiB disk.

~~~bash
tests/topology_family/b33_distance.sh --check \
  ../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/distance ../ogi-phylo-results
tests/topology_family/b33_distance.sh /scratch/distance ../ogi-phylo-results
~~~

We acquired this archive in stages, reusing existing B28, B29, B31 and B32 helper executables while the two-move sweep ran. The driver compiles the helpers from source and runs the parts sequentially. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.
