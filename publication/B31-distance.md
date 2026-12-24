# B31 · Reopening the d10 neighborhood

[Previous audit](B30-distance.md) · [Starting population](B30-enrichment.md) · [Driver](../tests/topology_family/b31_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/distance/)

**No sequence of up to three rooted NNIs improves any of $7.0784944684\times10^{120}$ distinct starts at score 629.** The [union](A31-B31/d10-distance-union.tsv) grew by 14.018%. The same exclusion holds at two moves on all $1.6844903050\times10^{129}$ [B30 starts](A31-B31/d10-distance-coverage.tsv), up 10.321%.

We count rooted binary trees on 297 named tips, with unordered children and a charged reference edge. A starting tree counts once even if multiple paths lead to the same endpoint. At radius three we allow up to three original proper clades to disappear and consider all binary refinements. Each rooted NNI removes at most one original clade, so this covers paths through worse intermediates. Unrestricted 628 remains open.

## Two moves throughout B30

The [expansion](A31-B31/d10-distance-expanded.tsv) verified the inside counts, child pairs and charged root score. The 415,581 compact states and 30,924,097 productions expanded to 3,465,983 exact Fitch states and 779,365,335 products. Of those states, 3,449,222 have multiple exterior responses, with 32,479,588 varying entries.

All 3,093,497,704,802 [single orientations](A31-B31/d10-distance-separated.tsv) passed in their original exterior. Relaxing the exterior to allow a second move left 12,291,320 potential improvements in 1,471 groups over 108 sites. Propagating the changes took 13,597,535 lifts and left 1,482 messages. Of 13,100,835,272 [separated queries](A31-B31/d10-distance-bounds.tsv), 17,263,355 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [adjacent pass](A31-B31/d10-distance-adjacent.tsv) found 1,488 complete interior profiles, 115,707 ordered profile pairs and 144,738 exterior domains. Arcs with the same sibling profile and parent exterior domain can reuse prices. At [state 326012](A31-B31/d10-distance-heavy.tsv), for example, this reduced 1,120,565 incoming arcs to 490,437 representatives. Across 10,055,214,067,883,240 adjacent orientations, the [balanced and chain windows](A31-B31/d10-distance-shapes.tsv) needed 17,784,492 fresh prices. The 182,692,061 fully evaluated windows yielded no negative bound.

The compact and expanded grammars give identical physical counts. For $n$ trees and $b$ occurrences of internal degree-three vertices, these are $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. A repeated rotation on the same edge restores the start or reduces to one rotation.

Controls include all 759,375 five-mask identities, [64 weighted six-tip cases](A31-B31/d10-distance-sankoff.tsv) and the [five-tip contraction test](A31-B31/d10-distance-domain-checks.tsv) on 64 patterns with 105 sources and 105 targets each.

## Reopen the menu after changing a span

Return to $V$, the [B29 prefix](B30-distance.md#where-to-add-interiors) before the 20-, 33- and 70-tip changes. Call these three changes the anchors. On [B30](B30-distance.md), the 15-, 36- and 31-tip spans provided the best disjoint additions to the anchors. The priced grammar $M$ omitted two states on the 36-tip span. Installing both would reach the fixed-menu ceiling $C$.

We started at $T$, B30's certified prefix immediately before the anchors. Its two remaining states are numbered 10984 and 10985, corresponding to 10241 and 10242 on $V$. Both passed using B29 donors, giving $U$. Replacing the two 31-tip states by their B30 images gave $J$. We [reopened the choices](A31-B31/d10-distance-screen.tsv) on both $U$ and $J$ to isolate the effect of donor growth.

| Donors | Fixed menu on $V$ | Reopened menu | New starts from reopening |
|---|---:|---:|---:|
| B29 | $C=6.24203742 \times 10^{120}$ | $Q=6.50642988 \times 10^{120}$ | $2.64392467 \times 10^{119}$ (+4.236%) |
| B30 | $F=6.79057885 \times 10^{120}$ | $D=7.07848766 \times 10^{120}$ | $2.87908810 \times 10^{119}$ (+4.240%) |

The [two new spans](A31-B31/d10-distance-costs.tsv) go in opposite directions. A 47-tip span contains the earlier 36-tip one. A 22-tip span is strictly inside the 31-tip one. Each new intervention takes the full licensed interior at an exact state and keeps all its accepting contexts. These nested steps use the grammar **after** the earlier change. Installing overlapping substitutions simultaneously on a stale grammar failed a negative control.

Two different old states at 22 tips, 17252 and 17253, map to the same donor 71701. The [builder](../tests/topology_family/b31_distance_chain.cpp) checks the full named interior and exterior of each old state against the donor. It gives each installation its own switch and shares the donor's 28,502 productions. We required a unique derivation for every accepted tree after each change. The [two active enlargements](A31-B31/d10-distance-aliases.tsv) at this span have zero intersection, even with identical interiors.

## How far does the comparison reach?

On $V$ with B30 donors, 877 offers across 840 spans remain disjoint from the anchors. [Tip charges](A31-B31/d10-distance-charges.tsv) verify both additive objectives, gain and gain divided by the first exterior size. The [joint calculation](A31-B31/d10-distance-joint.tsv) also allows interactions between offers. For a state or same-span bundle with marginal gain $g$ and maximum interior expansion factor $f$, adding it after an earlier gain $z$ increases the total gain to at most $g+fz$. This follows by partitioning the earlier extra starts according to which state of the span, if any, they visit. The [B30 bound](../tests/topology_family/b30_distance_joint.py) orders each disjoint choice to minimize that upper bound.

On $V$ the enumeration checked 1,228,937 single-state and 834,554 bundled choices. On $U$ and $J$ every positive offer disjoint from the anchors intersects exactly one of the new spans. We checked every pair. Two offers on the same side overlap, and offers on opposite sides are disjoint. Thus we need at most one offer per side. On $J$ this leaves $41 \times 745$ state pairs or $36 \times 725$ pairs of same-span bundles, plus the singletons. Three [competitors](A31-B31/d10-distance-recounts.tsv) across the two histories survived the bound. Each substitutes the 20-tip state 17213 for the 22-tip choice. A direct count after those substitutions put all three below the target.

The [winners](A31-B31/d10-distance-ceiling.tsv) maximize joint volume for one disjoint round on each named menu with the three anchors fixed. The all-state result also bounds partial bundles by monotonicity. Further rounds, different initial choices and changing the anchors remain open.

## Why the updated prices can be reused

We first kept the donors fixed at B29 and changed only the two remaining 36-tip states. Their initial floors were 615 and 618. In both cases resolving the unchanged exterior raised the floor to 619. Full interior pricing took 361,703 and 314,506 product trials. Crossing the uncovered interior and exterior forests took 616,981 and 8,846 exposed trials, plus 694 and 46 retained-stem prices. Every case reached 629 or higher.

Both 36-tip changes [preserve every closed response at budget zero](A31-B31/d10-distance-transferred.tsv). Hence any new price on a later exterior must spend a contraction at or below that span. The [incremental calculation](../tests/topology_family/b31_distance_delta.cpp) marked all four states there. It rebuilt zero- and one-edit backgrounds, computed two edits below the marks and propagated only combinations with an edit at a mark or below. One marked contraction leaves at most one for an off-path sibling. The calculation kept the minimum price of each entire exposed forest, compared both lower budgets against direct prices and rescored any mixed pairs lacking an earlier offer at equal or lower price.

| Anchor | Prior direct exterior trials | Incremental trials | Marked two-edit forests | Mixed trials reused |
|---|---:|---:|---:|---:|
| 20 | 167,607,145 | 47,696,535 | 24 | 4,055,436 |
| 33 | 514,479,697 | 94,981,518 | 3 | 635,400 |
| 70 | 944,572,712 | 141,867,591 | 106 | 48,385,271 |

All 133 [marked terminal forests](A31-B31/d10-distance-delta.tsv) were already covered. The [update](A31-B31/d10-distance-isolated.tsv) used 284,545,644 exterior product trials compared with 1,626,659,554 on B30. The two counts use different implementations and measure product work only. A separate [direct rerun at 20 tips](A31-B31/d10-distance-delta-control.tsv) used 167,631,836 trials and matched every updated terminal and mixed price summary. This experiment isolates the mixed case. The full three-move result follows independently from the new chain and named inclusion.

## Choosing the order

The [planner](A31-B31/d10-distance-order.tsv) priced every next exterior for each subset of the seven changes on $J$. Of 5,040 orders, four attain the minimum total of 4,849,861 raw exterior products with peak 989,423. The chosen order has tip counts 47, 47, 22, 22, 20, 33 and 70. Reversing it costs 21,859,105 products and reconstructs $D$ byte for byte.

[Joint visits](A31-B31/d10-distance-cooccurrence.tsv) and shared donor productions explained all prices on B30. Here they leave [80 errors out of 448](A31-B31/d10-distance-predictors.tsv). The 47-tip donors share 9,720 new productions. In the **old** grammar 123 productions survive either change alone but become unreachable when both are installed. The [independent count](../tests/topology_family/b31_distance_order.py) marks every path to each production by the original state it passes through. If a bypass exists the production stays. Otherwise it disappears when all such states are replaced. Applying both corrections on reachable pairs reproduces all 448 prices and every order total. This comparison concerns the measured seven states.

## Three moves after reopening

For each intervention we used **all** accepting exteriors of the selected state after the preceding changes. A retained stem with three contractions entirely inside the cut uses the actual old exterior. With three contractions entirely outside, each unchanged new response must transfer to a single old donor. If both sides change, each uses at most two contractions, with a combined budget of three. Removing the stem leaves a combined budget of two. Unsupported exposed responses must then share a single binary resolution across all sites.

All six additional [initial floors](A31-B31/d10-distance-gates.tsv) fell below 629. The [interior checks](A31-B31/d10-distance-literal.tsv) first resolved unchanged exteriors, priced the licensed interior on any remaining misses and transferred every covered forest at equal or lower budget and cost.

| State | Tips | Initial floor | Resolved floor | Interior trials | Mixed exposed trials | Retained-stem prices |
|---:|---:|---:|---:|---:|---:|---:|
| 22162 | 31 | 625 | 626 | 661,328,023 | 0 | 0 |
| 22163 | 31 | 624 | 626 | 27,785,883 | 0 | 0 |
| 11602 | 47 | 611 | 615 | 2,593,020 | 11,400,097 | 5,307 |
| 11604 | 47 | 611 | 615 | 491,587 | 57,119 | 0 |
| 17252 | 22 | 627 | 628 | 15,763,980 | 5,150,932 | 1,944 |
| 17253 | 22 | 627 | 628 | 15,763,980 | 0 | 0 |

All zero-, one- and two-edit forests transferred at both 31-tip states. The two 22-tip states share the same donor and need very different mixed work. At 17252, 103 unedited open forests are new. At 17253, every forest transfers. The full local calculation still has to exclude a three-edit improvement entirely inside the cut.

All three anchors passed the original gate. We rebuilt their [exterior forests](A31-B31/d10-distance-frontier.tsv) through two contractions, resolved every surviving exterior forest at retained stems and [priced the remaining combinations](A31-B31/d10-distance-proof.tsv) at lost stems. When only the exterior changes, each unedited interior response must have a [physical old donor](A31-B31/d10-distance-donors.tsv). Across all eleven steps we reconstructed a donor for each of 80 responses. Of these, 72 matched literally. We recomputed all five [disputed exterior domains](A31-B31/d10-distance-domains.tsv) through three edits on the unreduced grammar. At 33 tips, candidate 9 uses donor 0 at columns 70 and 176 simultaneously. A single donor must cover all sites.

We then [reissued only the mixed trials](A31-B31/d10-distance-reuse.tsv) lacking an earlier price. This test includes the larger donors and both nested changes. It compares complete port vectors in a shared dictionary at the same individual budgets. At a lost stem, an earlier pair covers the new one if both halves match and each old price is at most the new price. We independently rebuilt the [exterior dictionaries](A31-B31/d10-distance-retained.tsv) in Python from the full bit masks.

* At 20 tips all 4,055,436 pairs transferred.
* At 33 tips the one-edit interior count stayed at 16,666. However, [six two-port keys disappeared](A31-B31/d10-distance-changes.tsv). One new key has two ports and five have three, all at price 61. The six new keys paired with 12 exterior forests, requiring 72 fresh trials. Comparing sizes alone would miss this change.
* At 70 tips the 148 additional one-edit interiors paired with 436 exteriors. The ten additional two-edit exteriors paired with 979 unedited interiors. This gave 64,528 and 9,790 fresh trials respectively.

Of 53,150,425 pairs, 53,076,035 transferred. All 74,390 remaining pairs passed the intersection bound. The [full direct calculation](A31-B31/d10-distance-mixed.tsv) confirmed the result. Rebuilding the interior and exterior dictionaries still costs work. The figures measure reuse at the final pairing step.

## Count each named start once

At each of the [eleven steps](A31-B31/d10-distance-stages.tsv) the current grammar intersects the enlarged active family in exactly the old active family. Both the current grammar and the enlarged family are subsets of the next one. Its volume increases by precisely the active difference. The [named product](../tests/topology_family/b31_distance_overlap.cpp) counts all derivation pairs and checks 593 common marked vertices per common tree. At each cut, common parent exteriors times common sibling interiors must reproduce the separate counts for every [parent and sibling pair](A31-B31/d10-distance-parents.tsv) in both grammars. This checked 488 incoming productions in each direction.

A second calculation marks visits on $V$, $U$ and $J$. Divide the count in each [visitation set](A31-B31/d10-distance-visits.tsv) by the old interior volumes of its visited states to obtain the number of joint exteriors. Substituting new volumes gives the resulting counts. Capping the $V$ interior volumes at their values in $M$, $C$ and $F$ predicts every [prefix intersection](A31-B31/d10-distance-overlap.tsv) with those three families. All 33 predictions match the direct products.

The [historical products](A31-B31/d10-distance-history.tsv) establish $M\subseteq C\subseteq Q\subseteq D$, $C\subseteq F\subseteq D$, $F\cap Q=C$ and $D\cap\mathrm{B29}=Q$. This gives the following [disjoint accounting](A31-B31/d10-distance-partition.tsv) of the gain.

| Additional family | Starts |
|---|---:|
| Remaining 36-tip states, $C\setminus M$ | $3.38177235\times10^{118}$ |
| Reopening alone, $Q\setminus C$ | $2.64392467\times10^{119}$ |
| Donor growth alone, $F\setminus C$ | $5.48541432\times10^{119}$ |
| Both changes, $D\setminus(F\cup Q)$ | $2.35163427\times10^{118}$ |

As in [B30](B30-distance.md#counting-the-same-starts-three-ways), $D$ misses the old panels $A$ and $B$, meets $H$ in exactly $R$ and contains $X,W,Z,P$ and $N$. The full union therefore grows by $|D|-|M|=8.70267965\times10^{119}$ starts. Of those, $5.72057775\times10^{119}$ lie outside B29. Three-move coverage amounts to $4.20216\times10^{-9}$ of the B30 population.

## A further round to test

The [look-ahead](A31-B31/d10-distance-next.tsv) reopened the menu after both 47- and 22-tip changes and before the anchors. Among all [21,285 single-state and 20,131 bundled choices](A31-B31/d10-distance-next-joint.tsv), the same pair wins in each model.

| State | Tips | Relation | First exterior | Initial floor | Marginal gain with anchors |
|---:|---:|---|---:|---:|---:|
| 18939 | 20 | Inside 22 | 381,730 | 627 | $3.73203602\times10^{118}$ |
| 25818 | 97 | Contains 47 | 741,142 | 585 | $6.61772058\times10^{118}$ |

Although the spans are disjoint, no start visits both states. The gains add exactly. The [named product](../tests/topology_family/b31_distance_next.cpp) verifies a unique family of $7.18198522\times10^{120}$ starts, 1.462% above $D$, containing $D$ and contained in B30. All 111 original exposed forests at 20 tips and all six at 97 tips missed the initial gate. The additional starts have **no three-move certificate here**.

Price these offers independently before installing the anchors. At 97 tips, compare the bound on resolved exteriors with the actual interior calculation. Try incremental exterior propagation when the new interior preserves all original closed responses. Check each update against a full run before relying on its savings. Repeat the two-move sweep on the enlarged population.

## Replay

The first command verifies [archive hashes](A31-B31/d10-distance-pins.sha256), reconstructs physical donors and exterior domains, checks the planning calculations and compares the tables. The second runs the full acquisition into a fresh output directory. It requires Bash, Python 3.11 or newer, a C++20 g++, GMP and zstd. Reserve 24 GiB of available memory and 3 GiB of disk. The temporary compressed snapshot used 981 MiB.

~~~bash
tests/topology_family/b31_distance.sh --check \
  ../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/distance ../ogi-phylo-results
tests/topology_family/b31_distance.sh /scratch/distance ../ogi-phylo-results
~~~

We acquired this archive in stages, using existing B28 and B29 helper executables while the two-move sweep ran. The driver compiles those helpers from source and runs the two parts sequentially. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.
