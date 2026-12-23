# B25 · Reuse the proof at a compulsory cut

[Distance history](B24-distance.md) · [Contraction DP](B23-distance.md) · [Named grafts](../tests/topology_family/b25_distance_splice.py) · [Boundary check](../tests/topology_family/b25_distance_transfer.cpp) · [Replay](../tests/topology_family/b25_distance.sh)

**No sequence of at most three rooted NNIs improves any of $5.1779461058\times10^{112}$ distinct starts.** This is 202.94 times B24's previous count. Of this [union](A25-B25/d10-distance-union.tsv), $9.3884781582\times10^{111}$ starts (18.13%) lie outside B23 full.

D10 uses 297 named tips, unordered binary children and a charged reference edge. We count distinct starting trees. Several starts can share an endpoint. Every selected start costs 629. The three-move union still covers only $8.56\times10^{-16}$ of B24 full. The unrestricted interval remains **628–629**.

## Why preserve the conflict?

The two [previous panels](A24-B24/d10-distance-rf.tsv), called A and B here, shared all mandatory spans. Yet a [34-tip obstruction](A24-B24/d10-distance-mandatory.tsv) made their languages disjoint. A cheap way to gain coverage would be to keep an entire high-volume exterior and put a disjoint interior underneath it, provided the old proof survives the substitution.

The [selector](../tests/topology_family/b24_distance_select.cpp) prices each state by its exact marked fraction of the full B24 language. We fixed the support threshold at 1/2,000 and tried capacities 14, 16 and 22. We took the largest [selected language](A25-B25/d10-distance-selection.tsv) as anchor $X$. It has 18,769 states and 224,673 products. Only capacity 22 received a fresh [full RF pass](A25-B25/d10-distance-rf.tsv). The [fixed-cap controls](A25-B25/d10-distance-baseline.tsv) and the other two support selections give exact counts. We make no radius-three claim for them.

Reusing capacity 14 on the larger grammar actually selected fewer starts. B's $2.5514\times10^{110}$ on B23 full fell to $1.3979\times10^{110}$ on B24 full. Relative support and the restricted child rankings both change when a grammar grows. Keeping old panels available for recombination protects against losing useful structure at this step.

In all three panels the mandatory 34-tip span has **one** state. Marked counting verifies $N=I E$ at that state, where $I$ counts interiors and $E$ counts accepting exteriors. We retain all named states, including distinctions elsewhere between equal spans. Write $G_A = I_A \times E_X$ and $G_B = I_B \times E_X$ for the two grafts, now using $I,E$ as sets. The [named product](A25-B25/d10-distance-factors.tsv) counts both complete intersections and intersections after collapsing the cut to a single leaf. This recovers the exterior intersections even for disjoint interiors. The independent [C++ product](../tests/topology_family/b24_distance_overlap.cpp) checks containment in B24 full and recounts the intersections with $X$ and B23 full.

**The 34-tip conflict hid a second obstruction.** The [relaxed control](../tests/topology_family/b25_distance_cuts.py) replaces that entire interior by one common atom, forgets distinctions between states of the same span and asks whether the shared splits can still reach the root. Both A against B and A against $X$ [fail at 294 tips](A25-B25/d10-distance-cuts.tsv). For both comparisons each of the ten shared splits has [an impossible child](A25-B25/d10-distance-witness.tsv). B and $X$ pass. Thus replacing the small interior alone leaves independent disagreement above it. This also explains how A and $G_A$ can share all their 34-tip interiors and have no common start.

## A sufficient transfer criterion

As in [B23](B23-distance.md), one unit of distance means one old proper clade lost. Contract up to three edges and permit every binary refinement. This includes every sequence of at most three rooted NNIs, even through uphill intermediates. Each cut frontier carries a multiset of **complete** Fitch response vectors and the already charged cost. The RF calculation strips 149 constant private changes and restores them in the final price. The cut test uses the same transformed observations throughout.

**Mixed edits.** Charge a contraction of the cut's stem to the interior. With $d \le 2$ interior contractions, compare the open records of the graft with those of $X$. An equal multiset and cost at the same budget suffice. For any unmatched record, we can also use an anchor record of the same arity at any budget $\le d$. For matched ports $j$, let $P_{jt}$ be the graft mask at site $t$ and $Q_{jt}$ the anchor mask. Try each port bijection. The following inequality suffices for one such bijection.

$$
 c_Q + \sum_{j,t} [P_{jt}\setminus Q_{jt}\ne\varnothing] \le c_P .
$$

Indeed, keep the same exterior refinement and assignments at the attachment vertices. A branch of mask $P$ pays its internal price plus one if the attachment base is outside $P$. The difference at a port and site is at most one and can be positive only when a base is lost. Thus the anchor can realize a no-costlier completion, using no more contractions. This argument uses the entire response at each branch, even where an easier match might exist separately at each site. A budget-zero record must match literally. We apply the same bound after B23's absorption and dominance reductions. Absorbed supersets can be reattached to their surviving branch at zero extra cost.

**Three interior contractions, stem retained.** Here the whole exterior is unchanged. For each accepting graft exterior at the cut, find a no-costlier historical donor exterior under the same test. The sum for this comparison need count only differences visible in the union of tip masks inside the cut. Every achievable interior root mask is a subset of this union. A successful comparison transfers the donor's historical RF exclusion for every interior endpoint. The implementation falls back to pricing all interior budgets through three when this check fails.

**Three interior contractions, stem lost.** Two further contractions can occur below that stem. The exterior now presents two separate ports, the old sibling and the context above their join. A combined exterior mask would lose refinements. We therefore price the budget-two interior records against **every actual pair** of these ports, using the terminal calculation of the RF solver. These three cases partition the work needed for a graft. The proof uses the pinned [B24 RF certificates](A24-B24/d10-distance-rf.tsv) for A and B and the new full run for $X$.

## How much is new?

The [boundary ledger](A25-B25/d10-distance-transfer.tsv) reports raw boundary sizes, uses of the mask inequality and still-unmatched records separately. X exposes 7, 78 and 484 records at budgets zero through two. A exposes 7, 64 and 333. Exactly one of A's budget-two records lacks a literal match. The mask inequality supplies the missing comparison. The extra exterior of $G_A$ also passes the visible-mask test. B needs only literal comparisons for its 7, 70 and 398 records. In contrast, the 1,571 physical sibling and upper-mask pairs include 935 absent from A and 215 absent from B. All are checked afresh.

The [anchor pass](A25-B25/d10-distance-rf.tsv) used 3,359,335,728 products of search entries with a peak of 14,044 open entries. It returned 629. Once the three source certificates are available, checking all five cut signatures takes 26,507,226 products of search entries and 6,375,464 distinct frontier entries summed over tables. The largest open table has 1,024 entries. The stem case tries 4,475,779 combinations with actual exterior pairs. After bounding, 56,814 resolved responses receive a complete score. These counts exclude parsing the grammars, reconstructing their original responses and performing the named products.

The [overlap ledger](A25-B25/d10-distance-overlap.tsv) charges additions in the order A, B, $X$, $G_A$, $G_B$. A and $G_A$ have disjoint exteriors. Their interiors are both disjoint from $X$ and the B family. The B family does overlap $X$. Since $B\cap X\subseteq B\cap G_B$, inclusion and exclusion give

$$
 |U|=|A|+|B|+|X|+|G_A|+|G_B|-|G_B\cap X|-|G_B\cap B|.
$$

The single B23 state for the cut accepts every $I_B$ interior. Hence the number of starts of $G_B\setminus X$ outside B23 full is the number of $I_B\setminus I_X$ interiors times the number of $E_X$ exteriors absent from B23. This accounts for the triple overlap in the [union](A25-B25/d10-distance-union.tsv).

| Panel | Starting trees | New in this order |
|---|---:|---:|
| A | $1.1779084\times10^{102}$ | $1.1779084\times10^{102}$ |
| B | $2.5514195\times10^{110}$ | $2.5514195\times10^{110}$ |
| $X$ | $5.1063116\times10^{112}$ | $5.1043192\times10^{112}$ |
| $G_A$ | $4.8063233\times10^{110}$ | $4.8063233\times10^{110}$ |
| $G_B$ | $1.9739864\times10^{112}$ | $4.9515455\times10^{107}$ |

The new coverage from A's interior is about 971 times that from B's. B has the much larger gross volume. Its high overlap with the anchor makes most of that volume redundant. The boundary test has to compare both the cost and the remaining coverage when deciding which donor to try first.

## Two moves on the full B24 language

**No sequence of at most two rooted NNIs improves any of the $6.0464548766\times10^{127}$ B24 starts.** The proof allows uphill intermediates. It covers the additions since B23 full as well as the earlier grammar.

[Expanding](A25-B25/d10-distance-expanded.tsv) the 398,766 compact states and 16,577,531 products gives 2,869,644 exact Fitch states and 343,538,705 products. A complete recount on this grammar preserves the starting count. The same audited state ordering and exterior cache drive both sweeps. The [separated calculation](A25-B25/d10-distance-separated.tsv) allows one exterior edit and reopens every potentially favorable receiver at its physical placement. The [final bounds](A25-B25/d10-distance-bounds.tsv) separately cover siblings, nested edits and forks.

The single-rotation sweep covers 632,674,186,524 orientations. An altered exterior leaves 3,321,194 potential savings in 970 groups. Propagating changed responses gives 981 messages, 6,056,519,475 separated queries and 13,283,985 complete bounds with zero negatives.

The [adjacent checker](../tests/topology_family/b25_distance_adjacent.cpp) counts every named chain and balanced window. It reserves reverse arcs only where a chain has a possible saving site. It memoizes a bound only for equality of all four ordered interior vectors, the full exterior domain at every site, the shape and the site responsible for testing this window. A hash collision always requires an equality comparison. Counting multiplicities at the caller preserves the named window ledger. A repeated edit on the same edge reduces to one move or returns to the start. The [marked tally](A25-B25/d10-distance-coverage.tsv) independently reconciles the physical choice counts on compact and expanded grammars.

The [adjacent sweep](A25-B25/d10-distance-adjacent.tsv) covered 1,300,479,706,366,040 orientations. There were 1,488 complete interior mask vectors and 137,903 distinct projected exterior domains. Across [both shapes](A25-B25/d10-distance-shapes.tsv) only 17,384,484 of 96,436,104 candidate hits needed a fresh price. Removing 34 duplicate site hits left 96,436,070 completely evaluated windows, with zero negative bounds.

## What to try next

The 294-tip witness suggests looking for a second cut that makes the exterior disagreement smaller. Factor both intersections before spending a proof budget. At a candidate cut, first test exact matches and attachment inequalities on the cheap budgets. When a record survives both filters, reprice just the affected mixed contraction at its physical exterior. Record the added starts per newly evaluated frontier, including gains from restoring old alternatives after support rankings change.

## Replay and controls

Use Bash, a C++20 compiler, GMP and Python 3.11 or later. Reserve 14 GiB of scratch disk and 13 GiB of available memory for a serial replay. The measured campaign shared the host with other jobs and used overlapping stages. Thermal throttling precludes a speed claim.

~~~sh
tests/topology_family/b25_distance.sh /scratch/b25-distance ../ogi-phylo-results
~~~

The driver checks the observation matrix, the B23 and B24 full grammars and B24's certificate receipts. It rebuilds the checkers and deletes the large scratch streams after use. The [pins](A25-B25/d10-distance-pins.sha256) cover the regenerated deterministic artifacts. The driver also repeats the 64 independent small Sankoff cases and all 759,375 five-mask inputs. On panel A the [two adjacent implementations](A25-B25/d10-distance-controls.tsv) agreed over 533,117,144 orientations including 134,960 windows requiring full evaluation. Their common count of zero lower bounds was 241,578.
