# B34 · Crossing orders and ambiguous d10 ports

[Previous audit](B33-distance.md) · [Starting population](B33-enrichment.md) · [Driver](../tests/topology_family/b34_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/distance/)

**No sequence of up to three rooted NNIs improves any of $9.4383243673\times10^{120}$ named starts at score 629.** The [union](A34-B34/d10-distance-union.tsv) grew by 9.620%. All $2.1877281069\times10^{129}$ [B33 starts](A34-B34/d10-distance-coverage.tsv) passed the two-move test, up 9.762%. The three-move fraction is $4.31421\times10^{-9}$. Unrestricted 628 remains open.

The trees have 297 named tips, unordered children and a charged reference edge. We count each starting tree once. The three-move test allows up to three original proper clades to disappear and considers all binary refinements. A rooted NNI removes at most one original clade, so the test covers paths through worse intermediates.

## Two moves throughout B33

[Expanding](A34-B34/d10-distance-expanded.tsv) 415,975 compact states and 33,999,737 productions gave 3,488,267 exact Fitch states and 902,961,580 products. Of these states, 3,473,522 admit multiple exterior responses, with 32,995,133 varying cells.

All 3,513,173,626,354 [single orientations](A34-B34/d10-distance-separated.tsv) passed in their original exterior. Relaxing the exterior to allow a second move left 13,007,964 possible improvements in 1,489 groups over 108 sites. Propagating the changes took 13,678,858 lifts and left 1,500 messages. Of 14,910,938,682 [separated queries](A34-B34/d10-distance-bounds.tsv), 17,422,899 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [adjacent pass](A34-B34/d10-distance-adjacent.tsv) found 1,488 complete interior profiles, 115,707 ordered profile pairs and 140,090 exterior domains. Arcs with the same sibling profile and parent exterior domain can reuse prices. At [state 326135](A34-B34/d10-distance-heavy.tsv) this reduced 1,127,891 incoming arcs to 474,318 representatives. Across 12,412,261,599,766,056 adjacent orientations, [balanced and chain windows](A34-B34/d10-distance-shapes.tsv) needed 17,624,970 fresh prices. The 188,398,063 fully evaluated windows yielded no negative bound.

The compact and expanded grammars give identical physical counts. For $n$ trees and $b$ occurrences of internal degree-three vertices, these are $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. A repeated rotation on the same edge restores the start or reduces to one rotation.

Controls include all 759,375 five-mask identities, [64 weighted six-tip cases](A34-B34/d10-distance-sankoff.tsv) and the [five-tip contraction test](A34-B34/d10-distance-domain-checks.tsv) on 64 patterns with 105 sources and 105 targets each.

## Test both orders, then all eight rights

Start with $V$, the [B33 prefix](B33-distance.md#a-two-state-comparison-for-the-next-run) just before the anchors at 20, 33 and 70 tips. We replace a marked state's whole interior, retaining every accepting context. The new population gives a larger donor at 29645 and all three anchors. The eight right interiors have unchanged volumes. In this section state numbers name positions in $V$, even after earlier interventions.

* In the pair branch we first priced right state 33903 at 78 tips, then left state 29645 at 31 tips in the new exterior. With the three refreshed anchors at 1739, 9469 and 34608, this gives $A$.
* For the batch we ran 29645 first and 33903 second, again using each actual exterior. The two orders give [byte-identical combined grammars](../tests/topology_family/b34_distance.sh). We then installed seven more right states at 15124, 15440, 15491, 15519, 33952, 34005 and 34143. Call this new prefix $T$. Repricing the anchors gives $G$.

The [eight right spans](A34-B34/d10-distance-stages.tsv) cross pairwise. Two crossing spans cannot both occur as clades of a rooted tree. Each right state therefore sees the enlarged left interior and none of the other seven right changes. The [builder](../tests/topology_family/b34_distance_batch.cpp) also checks this directly. All eight right states together require 40,251 donor productions, counting shared descendants once.

The [comparison of the first changes](A34-B34/d10-distance-first.tsv) shows that the two one-step languages intersect exactly in $V$. Their union omits $1.68826\times10^{107}$ starts that use both enlarged interiors. We verified each [parent arc](A34-B34/d10-distance-parents.tsv) on the changed stem by pairing parent and sibling states in the two active charts. This checks the accepting exteriors separately for every parent state. There are 138 incoming products at 29645 and nine at 33903. On installation only the inside count may change. Comparing either second position against the same change in first position, the exterior grows by 0.01524% at 29645 and 0.14196% at 33903. Comparing the anchors against B33 changes both sides when the donor is refreshed.

With the [new anchors fixed](A34-B34/d10-distance-crossing.tsv), the baseline is $9.406425294\times10^{120}$. Left alone adds $1.98922\times10^{118}$ and the eight rights alone add $1.19698\times10^{118}$. Their joint contribution includes a further $3.02990\times10^{115}$ from changes on both sides. Of this, $3.03210\times10^{114}$ combines the left with 33903. We checked these [increments](A34-B34/d10-distance-increments.tsv) on the [joint visits](A34-B34/d10-distance-visits.tsv) and in the full [comparison](A34-B34/d10-distance-predicted.tsv) against the measured intersections.

## Order and exterior work

The [cost model](../tests/topology_family/b34_distance_growth.py) counts raw productions in the accepting exterior before collapsing equivalent languages. It counts a surviving original production once, and each required imported production once even if multiple donors use it. As in [B33](B33-distance.md#ordering-thirteen-steps), we recompute which installed changes remove every path to an old production and which imports are visible at the chosen stem. The [charge checks](A34-B34/d10-distance-charges.tsv) compare every measured step and additional direct traversals. A subset recurrence then gives the [optima and multiplicities](A34-B34/d10-distance-schedule.tsv).

With refreshed donors the [tested pair order](A34-B34/d10-distance-order.tsv) costs 4,580,356 products. Two of 120 orders attain this minimum with peak 1,271,553. Starting with 29645 then 33903 instead costs 4,596,206. Putting all three anchors first costs 10,526,493.

We deliberately held 29645 fixed for the eight rights, costing 10,544,400 products over twelve steps. Computing the 24,576 transition costs underlying 479,001,600 orders gives a minimum of 10,143,473. One solution puts the eight rights first, then 29645, then the anchors. This saves 55,120 products on each right, at a cost of 40,033 more on the left. The difference is 400,927. All 131,040 minimum-total orders attain the minimum peak of 1,272,316. These comparisons concern the size of the raw exterior, before evaluating its forests.

## Price each replacement in its current context

If the stem remains, an unedited donor interior can be covered by an old interior whose price is no higher throughout the admissible exterior domains. Interior changes can also leave forests to resolve. If the stem disappears, its contraction leaves at most two other contractions to distribute across the sides.

On [33903 first](A34-B34/d10-distance-literal.tsv), the initial bound of 594 misses on all 96 unedited exteriors. Resolving each exterior lifts it to 595. The interior test takes 15,833,155 trials. After removing every response covered by the old interior, we have 8 exposed responses at budget zero, 83 at budget one and 826 at budget two. The 456,582 combinations with exterior responses leave 5,977 trials for exact pricing.

On **29645 second**, all 217 unedited exteriors miss at 625 and resolving each lifts that floor to 626. This donor takes 688,343,595 interior trials. Yet just one exposed response remains, with two interior contractions. All 217 combinations with an exterior pass the initial column bound.

Reversing the pair gives [identical sparse profile files](A34-B34/d10-distance-repeated.tsv) for both steps. At 33903 the exterior computation grows from 494,540,084 to 500,045,469 products while the same 5,977 trials survive. At 29645 there is still just one new exposed response. This equality is an observed outcome of recomputing the two orders.

For each additional right state, **every** unedited exterior initially misses. All seven pass after pricing the remaining cases.

| State | Tips | Misses | Initial floor | After resolving exterior | Interior trials | Mixed trials | Weak-bound survivors |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 15124 | 56 | 3 | 613 | 614 | 3,602,656 | 57,524 | 2,566 |
| 15440 | 67 | 31 | 607 | 608 | 8,628,930 | 70,204 | 1,188 |
| 15491 | 35 | 2 | 626 | 626 | 161,121 | 200 | 0 |
| 15519 | 66 | 3 | 607 | 608 | 8,986,490 | 207,077 | 26,070 |
| 33952 | 47 | 18 | 622 | 622 | 11,260,717 | 40,029 | 192 |
| 34005 | 77 | 3 | 595 | 596 | 14,756,274 | 60,816 | 2,594 |
| 34143 | 88 | 31 | 588 | 589 | 19,301,969 | 64,792 | 1,238 |

All 156 unedited closed responses have [physical donors](A34-B34/d10-distance-donors.tsv) across the seventeen installations. Of these, 144 transfer literally. At each 33-tip anchor four responses use donor 0 at equal cost 61. The disputed sites are 70 with exterior mask 4, and 176 and 183 with mask 1. Candidate 9 needs both 70 and 176 simultaneously. At each 70-tip anchor two responses use donor 0 at equal cost 92, with site 52 at mask 4 and 71 at mask 2. We reconstructed the [domains](A34-B34/d10-distance-domains.tsv) through three contractions on the uncollapsed exteriors.

## Recheck all three anchors

Relative to the B32 donors used by the prior audit, the new interior counts grew by 1.002%, 3.329% and 6.142% at 20, 33 and 70 tips respectively. Every [anchor gate](A34-B34/d10-distance-gates.tsv) passed for both branches. The following [exterior forests](A34-B34/d10-distance-frontier.tsv) are computed on the active grammars, with every earlier substitution in place.

| Tips | Prior products | Pair products | Batch products | Unedited forests | One edit | Two edits |
|---:|---:|---:|---:|---:|---:|---:|
| 20 | 746,530 | 785,800 | 786,161 | 83 | 2,599 | 47,618 |
| 33 | 1,073,534 | 1,168,584 | 1,169,347 | 2 | 34 | 838 |
| 70 | 1,169,656 | 1,271,553 | 1,272,316 | 9 | 713 | 41,491 |

The [terminal dictionaries](A34-B34/d10-distance-retained.tsv) have the same 93,387 complete exterior responses, at the same minimum prices, throughout all three audits. The [retained-stem checks](A34-B34/d10-distance-proof.tsv) and [lost-stem trials](A34-B34/d10-distance-mixed.tsv) both used the refreshed donors. The sparse profiles at all three anchors agree byte for byte between the pair and batch branches.

## What the mixed trials test

Losing the chosen stem consumes one of the three allowed contractions. The other two can occur on either side. Each exposed branch presents one mask of minimum-cost bases per column. Joining onto another base costs exactly one additional change, attained by changing the connecting edge. Thus each surviving mixed calculation has at most six ports and **one common binary resolution across all columns**.

The original calculation first charges one for each column with no common base across the ports. We ran the complete [direct price calculation](../tests/topology_family/b34_distance_price.cpp) as a control, recording every survivor of that bound. Columns with a common base can be omitted from this local problem. We sort the others, preserving duplicates and their masks at every port. Each distinct pattern, base price and exterior/interior arity needs a single classification within a step.

1. At each column the least number of distinct letters meeting all masks, minus one, is a lower bound. This accounts for forced multistate costs.
2. A binary column with singleton masks costs one only on a tree displaying its split. Each conflict between two such splits requires an extra change. First pair disjoint occurrences greedily. Then combine repeated splits by weight and solve minimum weighted vertex cover on their conflict graph. Each branch pays a chosen split or all its neighbors.
3. Ambiguous masks may permit several splits. The [joint test](../tests/topology_family/b34_distance_ports.cpp) lists every edge bipartition with a common letter on each side. For a fixed tree, every column capable of one change but lacking such an edge costs at least two. Minimize the number of these misses over all tree shapes. This bound already includes the strict binary conflicts. We never add the two bounds.
4. If the joint bound still falls short, compute the exact sparse price with the Fitch recursion. Independently, [four-state Sankoff calculations](../tests/topology_family/b34_distance_profiles.py) check every sparse profile on every resolution, including those discharged earlier. The native joint test fixes the last port and the independent solver fixes the first.

The [controls](A34-B34/d10-distance-port-controls.tsv) include the previous six-port case, the ambiguous example below and all ten distinct three-against-three splits on six ports together. In the last case the conflict and joint bounds reach only 625, while full resolution reaches 629. Forcing the recorded answer down to 628 is rejected.

### How much the shortcut covers

The [seventeen direct runs](A34-B34/d10-distance-conflicts.tsv) made 108,062,386 mixed trials. The initial bound left 537,376 of them for 5,445,148 price calculations. Grouping by response within each step gives 1,881 profiles. These totals count actual work in both orders.

| First sufficient bound | Profiles | Trials | Direct prices |
|---|---:|---:|---:|
| Minimum letters | 2 | 288 | 2,016 |
| Disjoint binary conflicts | 1,861 | 535,882 | 5,420,560 |
| Minimum weighted cover | 0 | 0 | 0 |
| Joint one-change splits | 18 | 1,206 | 22,572 |
| Exact sparse fallback | 0 | 0 | 0 |

All 18 [joint witnesses](A34-B34/d10-distance-witnesses.tsv) come from the two 20-tip checks. By [port count](A34-B34/d10-distance-arity.tsv), only six-port cases need this stronger bound.

[Work charges](A34-B34/d10-distance-work.tsv) include 1,003,170,480 masks rescanned across 312 columns for weak-bound survivors, reduced to 16,795,948 variable masks before grouping. After grouping, 11,552 columns needed 11,460 letter subset tests, 3,843 binary split comparisons and 5,639 recursive cover calls. The joint phase built 450 template nodes, took 3,906 subset intersections and 1,922 split support tests, and reused 36 support entries. It made 4,152 column tests across 1,890 tree visits, with no fallback Fitch joins.

A direct price here combines a resolved response with the remaining port. It can cover several tree resolutions. We measured the full baseline even when a shortcut passed. Avoiding those 5,445,148 price calculations would still require paying for the new work above. We have no measured end-to-end speedup.

### Why the ambiguous masks matter

On the first 20-tip anchor the strict conflict bound leaves 603 trials in nine distinct profiles. All nine close under the joint test. In [profile 265](A34-B34/d10-distance-example.tsv), losing the stem and contracting two exterior edges into the same vertex leaves four exterior ports followed by two interior ports. The branch and private charges total 621. The table shows singleton masks as hexadecimal digits and uses $\mathrm{a}=2\mathbin{\vert}8$ for one ambiguous port. Port positions start at zero.

| Column in this local ordering | Masks | One-change condition |
|---:|:---:|---|
| 1 | 441111 | Split off ports 0 and 1 |
| 2 | 228222 | Isolate port 2 |
| 3 | 441144 | Split off ports 2 and 3 |
| 4 | 82a228 | Split off either 0 and 5, or 0, 2 and 5 |
| 5 | 282888 | Split off ports 0 and 2 |
| 6 | 288888 | Isolate port 0 |

All six columns need at least one change, giving 627. Column 5 conflicts with both 1 and 3. Paying only one extra change would require paying it on column 5 and displaying both other splits. Neither option at column 4 can coexist with column 1. Thus two extra changes are necessary, reaching 629.

Of the 105 refinements, nine cost 629, 48 cost 630 and 48 cost 631. At optimum the two extra changes fall on columns 4 and 5, 1 and 5, or 1 and 3, with three refinements for each allocation. This profile covers 27 trials. These are local response counts and add no starting trees to the union.

A direct [pairwise check](A34-B34/d10-distance-ambiguous.tsv) also suffices here. Columns 1 and 4 conflict for every allowed assignment, as do columns 3 and 5. The two pairs use disjoint columns. We tested this by comparing all allowed edge splits, then pairing remaining conflicting columns in order of least degree. Independently, the four-letter solver checked that each conflicting pair has no shared one-change refinement.

The nine profiles at this anchor fall into two [equivalence classes](A34-B34/d10-distance-port-types.tsv). Charge a constant one for each column admitting a pendant split, then rename ports consistently across columns. Columns and the four letters within each column can be permuted independently, preserving the allowed subsets. Profile 265 and three equivalents cover 288 trials. The other five cover 315 trials. For example, profile 538 has base 623 and masks `411111,288222,411144,a82228,a22888`. Column 2 requires ports 1 and 2 together. Every one-change split of column 4 separates them and crosses that split. One extra change reaches 629 and three resolutions attain it.

Both branches give the same residual profiles at this anchor. The disjoint check closes all 18 remaining profiles, with 108 comparisons of column pairs and 174 comparisons of candidate split pairs. The experiments favor trying these pairs before either weighted cover or the joint enumeration. Keep exact resolution for any surviving case. The ten-split control shows why even the joint bound can fail.

## Count each start once

We [intersected the actual grammars](A34-B34/d10-distance-overlap.tsv) on the 297 names. At each step the old active language is exactly the intersection of the preceding full language with the proposed active replacement. The measured new full language contains both, with exactly their union's size. Self-intersections check unambiguity. A [negative control](A34-B34/d10-distance-product-control.tsv) adds a repeated derivation and separates the derivation count from the count of distinct trees.

Write $D$ for the final priced B33 batch. Let $E$ and $L$ be the pair and eight-right projections from that campaign, using B32 donors. The [historical comparisons](A34-B34/d10-distance-history.tsv) establish $D\subset E\subset L\subset G$, $A\subset G$, and
$A\cap\mathrm{B32}=E,\quad G\cap\mathrm{B32}=L$.
Each earlier contribution outside $D$ remains outside $G$. Thus the union grows by $|G|-|D|$ and retains $6.80960\times10^{114}$ starts outside $G$.

| Newly certified at three | Already in B32 | First present in B33 |
|---|---:|---:|
| Pair and anchors | $1.57668\times10^{118}$ | $8.04368\times10^{119}$ |
| Seven more rights | $7.43991\times10^{117}$ | $6.92776\times10^{116}$ |

The [partition](A34-B34/d10-distance-partition.tsv) separates the $8.28268\times10^{119}$ additional starts from the $8.05061\times10^{119}$ that are also new relative to B32.

## Reopen the batch prefix

We repeated the [screen](A34-B34/d10-distance-screen.tsv) on the two prefixes. The objective counts starts after installing all anchors. On each side we admit aliases of one span and collections of pairwise crossing spans. At most one selected state per side can occur in a tree. The count is therefore the anchor total plus the [single gains](A34-B34/d10-distance-costs.tsv) and all cross-side interactions. The interaction of two states equals the number of contexts reaching both times the product of their increases in interior count.

The [optimizer](../tests/topology_family/b34_distance_screen.py) enumerates legal right sets and groups left aliases by span. Forgetting the requirement that selected incomparable left spans intersect gives a weighted antichain upper bound. Sending a feasible flow from smaller to larger spans with incoming and outgoing amounts separately bounded by each span's weight proves the bound. Indeed each unit sent can join two weighted copies into a chain, reducing the number of chains by one. Every antichain meets each chain at most once.

We verified the [capacities and attained bounds](A34-B34/d10-distance-duals.tsv), first for left marginals and separately for each right interaction. Only one right set on each menu survives the sum of those upper bounds. A fresh conditional solve proves the optimum and the chosen spans all satisfy the original crossing restriction. For one left state, even granting every interaction leaves just one left candidate in each [search](A34-B34/d10-distance-optimization.tsv).

| Source | Left offers | Right offers | Right choices | Pair | One left | Whole crossing menu |
|---|---:|---:|---:|---:|---:|---:|
| $V$ | 2,021 | 19 | 2,102 | 9.43018487 | 9.43831756 | 9.55167430 |
| $T$ | 922 | 11 | 66 | 9.44640995 | 9.44775812 | 9.56759751 |

Sizes are in units of $10^{120}$ named trees. The first two $V$ columns of sizes recover $A$ and $G$. All remaining maxima are unpriced. We [built all fourteen alternatives](A34-B34/d10-distance-projection.tsv), measured [pairwise intersections among the eight proposals including the two single changes on T](A34-B34/d10-distance-comparison.tsv) and recorded the [chosen states](A34-B34/d10-distance-selected.tsv).

The full optimum on $V$ uses 171 left states at 167 spans and the same eight rights. It omits $1.07934\times10^{118}$ starts of $G$. On $T$, 172 left states at 164 spans and three rights preserve all of $G$ while adding $1.29280\times10^{119}$ projected starts. The larger optimum still omits $7.22900\times10^{115}$ starts from the $V$ optimum.

Even the smaller proposal with one left and three rights at $T$ supplies $4.10592\times10^{117}$ starts outside the full $T$ optimum. The union of these two projections reaches $9.57170343\times10^{120}$. Pricing the small case therefore has independent value.

## Next test on $T$

The [new pair](A34-B34/d10-distance-next.tsv) at $T$ adds $8.09239\times10^{117}$ projected starts. Left state 32415 maps to image 99937 and has 30 tips inside the earlier 31 at 29645. Right state 37765 maps to 113395 and has 87 inside 88 at 34143. Extending to the best single left with three rights would add $9.44056\times10^{117}$ above $G$. This brings in 16454, with 66 tips inside 67 at 15440, and 37653, whose 83-tip span **contains four** of the eight installed right spans. Check [these nested relations](A34-B34/d10-distance-nested.tsv) on the actual prefix before repricing.

The initial gates miss on all 854 unedited exteriors at 32415 with floor 626, and on all three at 37765 with floor 588. Among the [120 orders](A34-B34/d10-distance-next-order.tsv), 32415 then 37765 then anchors 1810, 10142 and 38233 costs 4,900,375 exterior products. Reversing the first two costs 4,910,391.

Price that pair on its active exteriors. Then hold 32415 fixed for all three rights, rebuild the three anchors and measure overlaps with $G$. Try the disjoint ambiguity test before enumerating resolutions, with a timed direct control. Repeat the two-move pass on the B34 population.

## Replay

The first command verifies [archive hashes](A34-B34/d10-distance-pins.sha256), independently reconstructs physical donors, disputed exterior domains, marked counts, production costs and every sparse profile, checks the optimization witnesses and compares the derived tables. The second runs the full acquisition into a fresh output directory with Bash, Python 3.11 or newer, C++20 g++, GMP and zstd. Reserve 26 GiB available memory and 4 GiB disk.

~~~bash
tests/topology_family/b34_distance.sh --check \
  ../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/distance ../ogi-phylo-results
tests/topology_family/b34_distance.sh /scratch/distance ../ogi-phylo-results
~~~

We acquired this archive in stages, reusing existing B28, B29, B32 and B33 helper executables while the two-move sweep ran. The driver compiles the helpers from source and runs the parts sequentially. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.
