# B35 · More d10 starts and timed local prices

[Previous audit](B34-distance.md) · [Starting population](B34-enrichment.md) · [Driver](../tests/topology_family/b35_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/distance/)

**No sequence of up to three rooted NNIs improves any of $1.0282974829\times10^{121}$ named starts at score 629.** The [union](A35-B35/d10-distance-union.tsv) grew by 8.949%. All $2.3821498491\times10^{129}$ [B34 starts](A35-B35/d10-distance-coverage.tsv) passed the two-move test, up 8.887%. The three-move fraction is $4.31668\times10^{-9}$.

We count distinct starting trees on 297 named tips, with unordered children and a charged reference edge. The three-move test takes every set of up to three original proper clades and checks all binary refinements after contracting them. Each rooted NNI removes at most one original clade, so this covers paths through costlier intermediates too. The result does not settle whether a score of 628 is possible at unrestricted distance.

## Two moves throughout B34

[Expanding](A35-B35/d10-distance-expanded.tsv) 416,104 compact states and 35,239,690 productions gave 3,496,816 exact Fitch states and 952,862,555 products. Of those states, 3,482,558 admit multiple exteriors, varying at 33,173,861 cells.

All 3,645,274,091,052 [single orientations](A35-B35/d10-distance-separated.tsv) passed in their original exterior. Relaxing the exterior to allow a second move left 13,220,128 potential improvements, grouped into 1,490 receiver classes over 108 sites. Propagating the changes took 13,703,892 lifts and left 1,501 messages. Of 15,616,393,254 [separated queries](A35-B35/d10-distance-bounds.tsv), 17,474,167 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [adjacent pass](A35-B35/d10-distance-adjacent.tsv) found 1,488 complete interior profiles, 115,707 ordered profile pairs and 139,008 exterior domains. Arcs sharing a sibling profile and parent exterior domain can reuse prices. At [state 326189](A35-B35/d10-distance-heavy.tsv) this reduced 1,130,809 incoming arcs to 470,952 representatives. Across 13,250,851,569,637,752 adjacent orientations, [balanced and chain windows](A35-B35/d10-distance-shapes.tsv) needed 17,584,358 fresh prices. The 190,226,734 fully evaluated windows yielded no negative bound.

The [compact and expanded counts](A35-B35/d10-distance-coverage.tsv) agree. For $n$ trees and $b$ occurrences of internal degree-three vertices, they give $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. Rotating the same edge twice returns to the start or to a one-move neighbor.

Controls include all 759,375 five-mask identities, [64 weighted six-tip cases](A35-B35/d10-distance-sankoff.tsv) and the [five-tip contraction test](A35-B35/d10-distance-domain-checks.tsv) on 64 patterns, each with 105 sources and 105 targets.

## Reprice two changes, then four

Start from $T$, the [B34 prefix](B34-distance.md#next-test-on-t) immediately before the 20-, 33- and 70-tip anchors. Each intervention replaces the interior at one marked state while keeping all accepting parent contexts. State identifiers in this section refer to $T$. The B34 donor population has grown since the proposals in B34 used B33 donors.

| Role | State in $T$ | Tips | B33 image | B34 image | Interior growth |
|---|---:|---:|---:|---:|---:|
| Left | 32415 | 30 | 99937 | 100027 | 0.0110% |
| First right | 37765 | 87 | 113395 | 113485 | 0 |
| Extra right | 16454 | 66 | 59162 | 59162 | 0 |
| Extra right | 37653 | 83 | 113349 | 113439 | 0 |
| Anchor | 1810 | 20 | 4301 | 4301 | 0.7578% |
| Anchor | 10142 | 33 | 32389 | 32389 | 2.9932% |
| Anchor | 38233 | 70 | 326243 | 326348 | 6.0837% |

We installed 32415 first, then 37765. The [first intersection](A35-B35/d10-distance-first.tsv) compares each isolated change with their joint grammar. Before anchors, 32415 alone adds $2.96960010\times10^{110}$ starts and 37765 alone adds $2.84832280\times10^{109}$. Their joint intervention has another $2.84017541\times10^{106}$ starts requiring both changes.

* The two-change branch adds all three anchors, in table order, to get $A$.
* The four-change branch retains both changes and installs 16454 then 37653. Call this new prefix $U$. Repricing the anchors there gives $G$.

The [batch builder](../tests/topology_family/b35_distance_batch.cpp) and disjoint planner independently reproduced the first two changes, with byte-identical old, new and combined grammars. The [ten distinct interventions](A35-B35/d10-distance-stages.tsv) each received a fresh price. The three right spans cross pairwise. No two can occur as clades of one rooted tree, so each right state sees the enlarged left interior and neither of the other right changes. The batch builder checks this directly.

## Why the transfers hold

The [initial exterior gate](A35-B35/d10-distance-gates.tsv) misses every unedited exterior at all four non-anchor interventions. Replacing the complete interior still works if each unchanged response can borrow the old proof, every new local price passes, and the remaining cross-boundary cases all reach 629.

| State | Unedited exposures | Gate floor | Local floor | Open mixed trials | Survivors | Closed trials |
|---|---:|---:|---:|---:|---:|---:|
| 32415 | 854 | 626 | 627 | 0 | 0 | 0 |
| 37765 | 3 | 588 | 589 | 99,286 | 273 | 142 |
| 16454 | 3 | 609 | 610 | 81,571 | 273 | 145 |
| 37653 | 1 | 592 | 593 | 73,630 | 1,552 | 213 |

At 32415 the [literal proof](A35-B35/d10-distance-literal.tsv) transferred all eight unedited profiles. The projected old frontier covered every new open and closed response at budgets zero through two, so no mixed trial remained. At the other three states both open and closed prices were necessary. All four active slices reached 629.

The anchor gate passed the unedited test on both branches. The 20-tip anchor used ten literal [donors](A35-B35/d10-distance-donors.tsv). Of 13 profiles at 33 tips, nine had literal donors and four required [domain checks](A35-B35/d10-distance-domains.tsv). At 70 tips, 11 of 13 were literal. The [anchor proofs](A35-B35/d10-distance-proof.tsv) also tested every mixed survivor from the actual [exterior frontiers](A35-B35/d10-distance-frontier.tsv) and the [budget partitions](A35-B35/d10-distance-mixed.tsv).

All 93,387 [terminal profile and price entries](A35-B35/d10-distance-retained.tsv) agree between the final B34 branch and the two-change branch, and again between the two fresh branches. The live grammars did change. All 36 [donor witness records](A35-B35/d10-distance-repeated.tsv) changed between the two fresh branches, while their non-tree fields, aggregate proof counts and sparse keys agreed. A change to a recorded grammar path alone need not mean a different named tree. This repeated equality suggests testing incremental frontier maintenance against the complete reconstruction.

## Timing the mixed cases

A contracted stem exposes at most six ports. After paying all interior and exterior charges, each column with empty intersection across the ports needs at least one change. We gathered every trial surviving this first bound. A sparse key stores the two port counts, base cost and sorted multiset of failing columns, preserving the port order and all ambiguity masks. Columns with a common allowed letter cost zero on every resolution.

The [native harness](../tests/topology_family/b35_distance_price.cpp) runs four methods over the same surviving trials.

* **Direct** resolves each trial through the original response dictionary, with its normal internal caches.
* **Memo** extracts the sparse key and resolves one representative per key.
* **Strict** also lower-bounds each column by the minimum number of letters meeting all allowed sets minus one. When this falls short, it greedily pairs incompatible fully specified binary splits. A matched pair forces one extra change. Unresolved keys receive an exact price.
* **Ambiguous** follows the strict test. When that fails, it starts a new matching on **all** columns admitting a one-change assignment. It keeps all possible splits for each column, skipping columns that admit a pendant split. An edge requires every pair of candidate splits to cross. We repeatedly pair a minimum-degree nonisolated vertex with its lowest-degree neighbor, breaking ties by column order. Each column pays at most once in this matching, which replaces the strict pairing. Any remaining case receives an exact price.

For each nonempty trial stream the first cold pass used the ambiguity test, before the direct control. Each pass copied only its dictionary of input responses and began with empty memo and resolution caches. The clocks include this copy, sparse extraction where applicable, key lookup, every price or bound and cache destruction. The measurements exclude frontier construction, gathering survivors and preparing the common input dictionary. The [untimed check](A35-B35/d10-distance-work.tsv) then ran the original full calculation on every survivor and [independently priced each sparse profile](../tests/topology_family/b35_distance_benchmark.py) by enumeration.

[Eight rounds](A35-B35/d10-distance-timing.tsv) at each step place every method in each slot twice and balance which runs immediately before which. For $m>0$ trials the driver makes $\min(16,\lceil 10000/m\rceil)$ cold passes per slot. Each [round total](A35-B35/d10-distance-timing-summary.tsv) sums the means per pass across all steps. Empty streams contribute zero.

Across [107,048,233 mixed trials](A35-B35/d10-distance-conflicts.tsv), 493,672 survived in 1,497 sparse keys across the ten steps, counting a repeated key once per step. The letter test closed 288 cases, strict pairing another 492,178, and ambiguity pairing the final 1,206. Every surviving case had exact price 629. The [full baseline](A35-B35/d10-distance-methods.tsv) used 4,747,071 resolution prices. A resolution price combines a resolved response with the remaining external port and can cover several tree resolutions.

| Method | Exact calls | Resolution prices | Joins | Median wall ms | Median CPU ms |
|---|---:|---:|---:|---:|---:|
| Direct | 493,672 | 4,747,071 | 9,247,927 | 2,297.6 | 2,296.9 |
| Memo | 1,497 | 17,051 | 182,022 | 315.9 | 315.9 |
| Strict | 18 | 306 | 3,388 | 243.4 | 243.4 |
| Ambiguous | 0 | 0 | 0 | 234.3 | 234.2 |

The ambiguity method won all eight aggregate rounds. Median within-round wall time ratios relative to that method were 9.70 for direct, 1.34 for memo and 1.047 for strict. The [work charges](A35-B35/d10-distance-rule-work.tsv) include 8,940 letter-subset tests and 3,073 strict split comparisons. The ambiguity phase used 6,174 subset intersections and 3,038 split support tests. Across 108 column pairs, 174 split-pair comparisons found 54 conflicts. All three sparse methods still had to extract 2,540,927 variable columns across all surviving trials and 9,101 after grouping.

Most of the gain against direct came from memoization. The incremental timing advantage over strict pairing is small, and the machine was under varying load and clock throttling. Aggregate wall times ranged from 224 to 1,241 ms for ambiguity and from 2,133 to 7,384 ms for direct. These are measurements of the mixed survivors only. A complete search also pays for the expensive exterior and interior computations.

All 18 [physical profiles](A35-B35/d10-distance-witnesses.tsv) requiring this last bound come from [six-port cases](A35-B35/d10-distance-arity.tsv) on the 20-tip anchor. The nine profiles per branch reduce to [two types](A35-B35/d10-distance-port-types.tsv). Their [split tests](A35-B35/d10-distance-ambiguous.tsv) agree with independent enumeration over all 105 resolutions apiece. For example, [profile 265](A35-B35/d10-distance-example.tsv) has base 621 and six variable columns. Contracting the stem and two adjacent exterior edges leaves four exterior and two interior ports. With masks written in port order in hexadecimal, the columns are `441111,228222,441144,82a228,282888,288888`. The strict bound reaches 628. Pairs (3, 5) and (1, 4) force two distinct extras beyond the six changes, proving 629. Nine resolutions attain it.

We tested all $3^n$ columns for $n=3,\dots,6$ ports over two letters with allowed sets $\{a\},\{b\},\{a,b\}$. Among 844 variable columns, 316 impose a nontrivial split. The [pairwise check](A35-B35/d10-distance-support-tests.tsv) examined all 35,226 unordered pairs of these at each arity, including self pairs, with 92,734 split comparisons. The 9,312 conflicts agree exactly with disjoint sets of one-change resolutions from independent enumeration.

[Six synthetic controls](A35-B35/d10-distance-rule-controls.tsv) exercised every decision. The last control uses all ten three-against-three splits on six ports. Pairing reaches only 621 from a base of 606. The exact fallback proves 629, agreeing with the [independent port solver](A35-B35/d10-distance-port-controls.tsv). Both controls with a deliberately lowered answer failed as expected.

## Count the accepted starts once

A named grammar intersection is independent of the Fitch profile tests. The [intersection audit](../tests/topology_family/b35_distance_overlap.cpp) checks each active chart against itself, includes the entire old active slice in the replacement and requires its exterior to survive unchanged. For 32415 the [incoming products](A35-B35/d10-distance-parents.tsv) cover 795 distinct parent states and 800 child-pair rules. At 1810, three parent states account for five products. At 38233 there are two parents and three products. The audit also compares each isolated right probe to its live context after the left change, and both sets of anchors to their preceding grammar.

Let $D$ be the final B34 branch. We rebuilt the B34 two-change and four-change projections on $T$ with their original B33 donors, including the three anchors. Call these $E$ and $L$. The [historical intersections](A35-B35/d10-distance-history.tsv) establish

$$
D\subset E\subset L\subset G,\qquad E\subset A\subset G,\qquad
A\cap\mathrm{B33}=E,\quad G\cap\mathrm{B33}=L.
$$

Every older priced branch has the same intersection with $G$ as with $D$. We thus add $|G|-|D|$ to the previous union, retaining all $6.80960\times10^{114}$ older starts outside $D$. The [disjoint additions](A35-B35/d10-distance-partition.tsv) separate old projections from genuinely new donors.

| Contribution above $D$ | Named starts |
|---|---:|
| Two changes, B33 donors | $8.092393\times10^{117}$ |
| Extra rights, B33 donors | $1.348167\times10^{117}$ |
| Two changes, gain beyond B33 | $8.350914\times10^{119}$ |
| Extra rights, gain beyond B33 | $1.184761\times10^{116}$ |

A second [calculation](../tests/topology_family/b35_distance_growth.py) marks which of the seven states a tree visits. For each [visit set](A35-B35/d10-distance-visits.tsv) it counts the contexts after removing the selected interiors, then multiplies by the accepted interior sizes. For intersections, each interior uses the smaller of the two nested donor sizes. The [predictions](A35-B35/d10-distance-predicted.tsv) agree at all ten [physical steps](A35-B35/d10-distance-overlap.tsv). Expanding each new size into its old size plus the difference counts [exactly which changes are needed](A35-B35/d10-distance-increments.tsv).

We rejected a nested right pair, an image swap, a repeated state and crossing rights in a planner restricted to disjoint cuts. The [product control](A35-B35/d10-distance-product-control.tsv) catches an ambiguous derivation even when the original named set is unchanged.

## Production costs and order

The [charge model](A35-B35/d10-distance-charges.tsv) removes base productions when their last active owner disappears and charges each reachable donor rule once, even if several cuts share it. The three right donors have 39,409, 10,902 and 39,628 productions. Their union has only 39,896. Literal traversals verify all 80 transitions on the two-change branch and all 448 on the four-change branch.

The [optimal order](A35-B35/d10-distance-order.tsv) **reverses with the number of rights**. Among 120 orders for the first branch, left then right then anchors is uniquely cheapest at 4,908,423 exterior products. Reversing the entire sequence costs 16,437,403.

Among [5,040 orders](A35-B35/d10-distance-schedule.tsv) for the batch, putting all three rights before the left saves 29,461 products on each right, while increasing the left charge by only 39,839. That saves 48,544 compared with the tested 6,680,639. All six permutations of the rights followed by 32415 and the three anchors reach 6,632,095. Both tested and minimum orders have peak 1,348,691. These figures measure exterior traversal work. All prices and timings use the tested order.

## Reopen the menus on $T$ and $U$

We [screened](A35-B35/d10-distance-screen.tsv) both prefixes against the B34 donor population. Of 6,999 positive substitutions on $T$, 1,783 are span-disjoint from all anchors. On $U$ these figures are 6,608 and 1,392. The [costs](A35-B35/d10-distance-costs.tsv) distinguish replacing a state first from replacing it after the anchors.

The [optimization](A35-B35/d10-distance-optimization.tsv) keeps a set of mutually crossing spans on each side. Different states at the same span may be chosen together and all gains are positive. Each tree can visit at most one chosen state per side. The total therefore uses only the anchored baseline, individual gains and left-right interaction terms. We checked these terms by recomputing the change to left contexts after each right substitution and by [independent replay](../tests/topology_family/b35_distance_screen.py).

We enumerated all legal right choices. Upper bounds from independently maximizing each interaction column left one right choice per prefix for an exact conditional solve. On the left, relaxing to an antichain under strict inclusion gives a [flow bound](A35-B35/d10-distance-duals.tsv). The simultaneous [selected spans](A35-B35/d10-distance-selected.tsv) attaining the bound also cross, certifying the maximum **within this menu**.

| Source | Left offers | Right offers | Right choices | Pair | One left | Whole crossing menu |
|---|---:|---:|---:|---:|---:|---:|
| $T$ | 1,772 | 11 | 66 | 1.02815014 | 1.02829680 | 1.04151627 |
| $U$ | 1,384 | 8 | 35 | 1.02903357 | 1.02906176 | 1.04213445 |

[Volumes](A35-B35/d10-distance-crossing.tsv) are in units of $10^{121}$ named trees. The first two $T$ entries reproduce $A$ and $G$. The remaining maxima are unpriced. We [built all fourteen grammars](A35-B35/d10-distance-projection.tsv), intersected them with the historical baselines and made [28 comparisons](A35-B35/d10-distance-comparison.tsv) among the eight proposals.

* The full optimum on $T$ uses 439 left states at 371 spans and three rights. It omits $4.80211\times10^{117}$ starts of $G$.
* The full optimum on $U$ uses 166 left states at 165 spans and three rights. It includes all of $G$, but omits $9.46214\times10^{116}$ starts of the $T$ optimum.
* On $U$, the pair supplies $6.75213\times10^{117}$ starts outside the full optimum. The one-left, three-right selection includes that entire pair and adds **no further starts outside the full optimum**. The union of the pair and the full optimum would reach $1.04280966\times10^{121}$.

## Next test on $U$

The [leading pair](A35-B35/d10-distance-next.tsv) adds a projected $7.36769\times10^{117}$ starts. Left state 29613, image 62447, has 20 tips inside the 30-tip span at 32415. Right state 17364, image 59154, has 61 tips inside both 37765 and 16454. Their initial gates miss all 16 and 15 unedited exteriors at floors 628 and 609. The least expensive of [120 orders](A35-B35/d10-distance-next-order.tsv) is 29613, 17364, then anchors 1880, 10814, 41272, at 4,990,018 exterior products. Price those changes on their actual exteriors.

The [joint contexts](A35-B35/d10-distance-joint.tsv) have changed. On $T$, 32415 co-occurs with all eleven right offers. On $U$, only 17364 of the eight right offers can occur together with 29613. Both sets of candidate pairs have disjoint tip spans. Thus two disjoint spans need not have any accepting context in common.

For the three-right test add 16983 (57 tips) and 40654 (78), both [inside 37653](A35-B35/d10-distance-nested.tsv). With the same donors that would add $2.81878\times10^{116}$ beyond the pair. Check whether each isolated chart is unchanged after the pair, using exact named intersections before reusing its proof. Rebuild the three anchors and compare complete terminal prices against an incremental computation. Repeat the two-move sweep on B35. Measure the ambiguity test on the full mixed phase, including input gathering and the weak bound.

## Replay

The first command verifies the [deterministic receipts](A35-B35/d10-distance-pins.sha256) and the [separate timing hashes](A35-B35/d10-distance-clocks.sha256) for this acquisition. It reconstructs the totals from the archived proof data, checks physical donors and exterior domains, prices sparse profiles, verifies marked counts and schedules and checks the optimization witnesses. The second runs the full acquisition into a fresh directory, compares deterministic outputs against the published receipts and checks its own clocks.

~~~bash
tests/topology_family/b35_distance.sh --check \
  ../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/distance ../ogi-phylo-results
tests/topology_family/b35_distance.sh /scratch/distance ../ogi-phylo-results
~~~

Use Bash, Python 3.11 or newer, C++20 g++, GMP and zstd. Reserve 26 GiB available memory and 4 GiB disk. We acquired the archive in stages, reusing B28, B29, B32, B33 and B34 helpers with one pricing process alongside the raw sweep. The driver compiles the helpers and runs the phases sequentially. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.
