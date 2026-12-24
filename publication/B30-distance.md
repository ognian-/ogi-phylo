# B30 · Repricing d10 substitutions across parent contexts

[Earlier neighborhoods](B29-distance.md) · [Starting population](B29-enrichment.md) · [Driver](../tests/topology_family/b30_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/distance/)

**No sequence of up to three rooted NNIs improves any of $6.2082265033 \times 10^{120}$ distinct d10 starts at 629.** The [union](A30-B30/d10-distance-union.tsv) grew by 41.39%. At two moves, the same exclusion holds throughout the $1.5269015041 \times 10^{129}$ [B29 starts](A30-B30/d10-distance-coverage.tsv), up 16.06%.

D10 uses rooted binary trees with 297 named tips, unordered children and a charged reference edge. We count starting trees once, even when many paths reach the same endpoint. The three-move test allows any three original proper clades to disappear and considers all binary resolutions. Each rooted NNI removes at most one original clade, so the test covers paths through worse intermediates. It leaves unrestricted 628 open.

## Two moves throughout B29

The [expansion](A30-B30/d10-distance-expanded.tsv) verified the inside count and the licensed child pairs at each of 415,409 states, then checked the charged root score. The 30,004,464 compact productions expand to 742,061,223 products on 3,458,995 exact Fitch states. Of these, 3,441,329 have multiple exterior responses, with 32,277,541 varying entries.

The [first sweep](A30-B30/d10-distance-separated.tsv) covered 2,913,417,717,286 single orientations. Each passed with the original exterior. Relaxing the exterior to allow another move left 11,926,938 potential improvements in 1,461 groups across 108 sites. Propagating the changes took 13,568,506 lifts and left 1,472 messages. Of 12,531,108,490 [separated queries](A30-B30/d10-distance-bounds.tsv), 17,212,581 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [adjacent pass](A30-B30/d10-distance-adjacent.tsv) found 1,488 complete interior profiles, 115,707 ordered profile pairs and 147,436 exterior domains. Arcs can reuse a price when their complete sibling profiles and parent exterior domains agree. For example, [state 325976](A30-B30/d10-distance-heavy.tsv) has 1,118,548 incoming arcs but 500,204 such representatives. Across 9,204,300,683,793,960 adjacent orientations, the [balanced and chain windows](A30-B30/d10-distance-shapes.tsv) needed 17,856,147 fresh prices. The 180,474,893 fully evaluated windows yielded no negative bound.

The compact and expanded grammars give identical physical counts. For $n$ trees and $b$ occurrences of internal degree-three vertices, these are $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. A repeated rotation on the same edge restores the start or reduces to one rotation.

## Where to add interiors

We return to a point **before** the last three substitutions of [B29](B29-distance.md#the-remaining-disjoint-stems). The following labels identify five previously certified grammars.

| Label | Starting language |
|---|---|
| $R$ | The 70-tip restriction on the earlier [B27 panel](B27-distance.md) |
| $Y$ | $R$ with all three 30-tip substitutions |
| $V$ | $Y$ with the 17-, eight- and 21-tip changes |
| pre70 | $V$ with the old 20- and 33-tip changes |
| $N$ | pre70 with the old 70-tip change, the B29 final grammar |

The [menu](A30-B30/d10-distance-screen.tsv) on $V$ contains 6,036 positive-gain states licensed in B29. Requiring disjointness with the three inherited states leaves 829 candidates across 792 spans. Of these candidates 488 lie at spans with multiple states. Each offer must include the complete old interior and every accepting exterior at its exact state.

We [ranked](A30-B30/d10-distance-costs.tsv) each offer by the gain after all three inherited changes divided by the number of named exterior products to inspect if proved first. The same top four appear by gain alone. We took the first three mutually disjoint spans, skipping the 47-tip offer which overlaps the 36-tip one. We included the second 31-tip state as a control for a proposal with little remaining gain after earlier substitutions.

| State in $V$ | Tips | Rank | First exterior | Exterior after inherited changes | Gain with inherited changes |
|---:|---:|---:|---:|---:|---:|
| 10240 | 36 | 1 | 548,653 | 3,522,143 | $6.3304 \times 10^{119}$ |
| 16114 | 31 | 2 | 338,083 | 3,231,413 | $3.4744 \times 10^{119}$ |
| 10330 | 15 | 4 | 558,770 | 3,532,260 | $2.2512 \times 10^{119}$ |
| 16115 | 31 | 444 | 353,915 | 3,327,405 | $8.1859 \times 10^{115}$ |

We can [certify the choice](A30-B30/d10-distance-packing.tsv) of 10240, 16114 and 10330 for either **additive** objective, even without limiting the number selected. Each certificate assigns nonnegative rational [charges](A30-B30/d10-distance-charges.tsv) to nine named tips. For each of the 829 offers, the sum on its span covers its gain, or its gain divided by first exterior size in the second certificate. The sum is exact at the three selected states and strictly larger at all 826 others. Disjoint offers cannot charge a tip twice, and our three states collect the full total. This proves unique optimality under each sum. It does not bound the combined gain when several interiors change in one tree or permit multiple states at one span.

The [same four offers](A30-B30/d10-distance-contexts.tsv) were measured on the other histories. The second 31-tip state would have added $2.408 \times 10^{119}$ on $R$ after the inherited changes. The 30-tip substitutions had already reduced this to $8.096 \times 10^{115}$ on $Y$. Both states at the 31-tip span are active, but one now offers far less new material. At the 36-tip span two additional positive-gain states ranked 42nd and 51st. We left both unchanged.

## The best joint choice on this menu

The tip certificate treats the gains as additive. We can also [bound the actual combined gain](A30-B30/d10-distance-joint.tsv) including trees using several new interiors. Fix the 20-, 33- and 70-tip changes throughout this comparison. With those alone, $V$ yields $4.9072552019 \times 10^{120}$ starts.

For a disjoint additional offer $i$ let $g_i$ be its gain on that fixed base and $f_i$ its new-to-old interior count ratio. For a bundle of all positive offers at one span, sum the gains and take the largest ratio. A base tree visits at most one state at that span.

If $D$ upper-bounds the extra starts before installing $i$, then

$$
D' = f_i D + g_i
$$

is an upper bound afterwards. The original base contributes exactly $g_i$ extra starts. Each earlier increment consists of complete old interiors at the remaining disjoint cuts, so substituting there multiplies that increment by at most $f_i$. Starting at zero, increasing order of $g_i/(f_i-1)$ minimizes the bound by adjacent exchange. The [enumeration](../tests/topology_family/b30_distance_joint.py) uses exact rational arithmetic and exhausts all nonempty disjoint choices. None has more than four spans.

| Permitted choice | Sets checked | Best gain | Largest bound on a rival |
|---|---:|---:|---:|
| One state per span | 1,205,993 | $1.30087 \times 10^{120}$ | $1.10497 \times 10^{120}$ |
| All positive states per chosen span | 817,994 | $1.33478 \times 10^{120}$ | $1.13535 \times 10^{120}$ |

Both optima use the same three spans. [Named products](../tests/topology_family/b30_distance_ceiling.cpp) verify the winners' counts, uniqueness, inclusion in B29 and intersection with the priced grammar. The single-state winner is the priced grammar without the second 31-tip state. The all-state [ceiling](A30-B30/d10-distance-ceiling.tsv) is $6.2420374172 \times 10^{120}$. Of those starts, $3.3817723471 \times 10^{118}$ require one of the two remaining 36-tip states and receive no three-move certificate here. This optimum concerns a fixed menu of disjoint additions. Reopening nested states or changing the inherited stems is a different search.

## Why compatibility and sharing both matter

The [planner](../tests/topology_family/b29_distance_order.py) counts the raw exterior products for each next substitution after every possible subset of the other six. This measures the size of the pricing input. Actual work also depends on the reachable Fitch masks and prices. Of the [5,040 orders](A30-B30/d10-distance-order.tsv), three reach the minimum total of 4,178,343 with peak 932,860. The chosen order has tip counts 15, 36, 31, 31, 20, 33 and 70. Sorting by donor size also attains the minimum. Opening the cheapest original exterior first, then following the same initial ranking, takes 20,269,786 products. Reversing the chosen order takes 20,915,407.

Two effects explain the [errors in simple cost estimates](A30-B30/d10-distance-predictors.tsv).

* **Disjoint spans can be mutually exclusive.** The two states at the 31-tip span cannot occur together. Neither can 16114 and the disjoint 20-tip state 1437. State 16115 can occur with 1437. These are exact [joint visit counts](A30-B30/d10-distance-cooccurrence.tsv) on $V$ and $N$. An earlier change affects the exterior of a later cut only if both can occur in one start.
* **Exclusive states can share donor productions.** The two 31-tip donors contain 229,024 and 47,846 productions. A direct [traversal](../tests/topology_family/b30_distance_cost.py) finds 47,716 in common. A receiver that can encounter either state in different starts needs to inspect their union only once.

We measured one net increase per inserted donor on an exterior where it can occur. Adding all increases to the initial exterior gives 176 wrong prices out of 448 and overestimates every order. Restricting to co-occurring pairs leaves 64 errors, affecting 3,360 orders. Deducting the shared productions whenever both donors are visible reproduces all 448 prices. All three models still select an optimal order here. This is a retrospective test on these seven states. A larger family may require higher-order corrections.

## Proving each active substitution

For each step we restricted the current grammar to starts using its exact state. We enlarged that interior only, checked the result, then kept all starts bypassing the state. Every step uses the full set of exterior contexts after all preceding changes.

The [initial floor](A30-B30/d10-distance-gates.tsv) combines forced bases and disjoint four-gamete witnesses with the exterior at the stem. On all four new proposals it fell short of 629. The [full checks](A30-B30/d10-distance-literal.tsv) first resolved each unchanged exterior. At 15 tips this brought the minimum floor to 629. Everywhere else, when that floor fell short we enumerated licensed three-contraction interior prices in all accepting exteriors, retaining separate sibling and upper responses at a contracted boundary.

| State | Initial floor | Resolved floor | Interior trials | Mixed exposed trials | Full resolution prices |
|---:|---:|---:|---:|---:|---:|
| 10330 | 628 | 629 | 0 | 553,220 | 144,817 |
| 10240 | 615 | 619 | 1,191,105 | 19,409,066 | 2,085,763 |
| 16114 | 625 | 626 | 649,836,578 | 27,744,437 | 32,078 |
| 16115 | 624 | 626 | 27,749,001 | 0 | 0 |

When both sides change and the stem survives, each side uses at most two contractions and their budgets sum to at most three. When the stem disappears, at most two contractions remain and we must jointly resolve the exposed branches. In both cases an old offer of the same complete response at no higher cost or budget transfers the earlier exclusion. The remaining combinations use a lower bound followed, where needed, by one binary resolution across all sites. Retained stems required 12,979 explicit mixed prices across these four steps.

The two 31-tip states behave very differently. State 16114 had 228 unmatched exposed forests before any interior edit and 14,512 at two edits. At 16115 [all exposed and resolved forests transferred](A30-B30/d10-distance-transferred.tsv), including 1,292 open forests and 38 closed responses at two edits. It required no edited exterior calculation. The high structural cost of adding that state overstates its pricing work.

The 20-, 33- and 70-tip states passed the initial gate. We rebuilt their [full exterior forests](A30-B30/d10-distance-frontier.tsv) through two contractions, resolved every surviving exterior forest for retained stems and [priced the remaining combinations](A30-B30/d10-distance-proof.tsv) at lost stems. All resolved exterior floors reached 629. The 70-tip step grew from 41,367 two-edit forests on B29's smaller panel to 41,461 here. It took 48,385,271 [mixed trials](A30-B30/d10-distance-mixed.tsv), with the same 159,953 full resolution prices as on the smaller panel. No price fell below 629.

We also checked one [physical old donor](A30-B30/d10-distance-donors.tsv) per unedited new response for the case where the stem survives and only the exterior changes. Of 66 transfers, 57 were literal. The [independent domain test](A30-B30/d10-distance-domains.tsv) computed the reachable exterior masks through all three edits on the unreduced grammar. At 36 tips, candidate 2 uses donor 0 at column 278 and candidate 4 uses donor 3 at column 63. At 33 tips, candidate 9 uses donor 0 simultaneously at columns 70 and 176. A donor must work across all disputed sites.

## Counting the same starts three ways

The [independent named product](../tests/topology_family/b30_distance_overlap.cpp) retains repeated local matches. In $V$, 48 child pairs occur in multiple states at the same span. A complete tree with $k$ derivations contributes $k^2$ to the self-product. Every active and combined grammar passed equality with its original count. The [four-tip control](A30-B30/d10-distance-product-control.tsv) with two accepting contexts passed at two pairs. Deliberately allowing the same named tree twice produced three derivations and five pairs. The real-data controls rejected both a swapped 31-tip donor and a nested 30-tip proposal.

For every [step](A30-B30/d10-distance-stages.tsv), the current grammar $C$ and enlarged active grammar $E$ intersect in exactly the original active grammar $D$. Both are contained in the next grammar, whose volume is $|C|+|E|-|D|$. Each product has 593 common marked vertices per common tree. At the cut we partitioned the named exteriors by immediate parent state and sibling state. For each cell, summing common upper contexts times common sibling interiors must recover its full volume in **both** grammars. This checked [516 incoming productions](A30-B30/d10-distance-parents.tsv) in each direction, including 110 for the 15-tip cut and 125 for the 36-tip cut.

A second [calculation](../tests/topology_family/b30_distance_volume.py) marks every visit to the seven exact states on $V$, pre70 and $N$. For each visitation set $S$, divide the root count by the product of the old interior counts $I_i$ at the visited states. The quotients are integers and agree on all three grammars. This gives 40 [nonempty visitation sets](A30-B30/d10-distance-visits.tsv). Replacing $I_i$ by the new count $F_i$ at each installed cut predicts each [prefix volume and overlap with $N$](A30-B30/d10-distance-overlap.tsv). In the intersection, an installed cut contributes its old $N$ volume, and an uninstalled cut contributes its $V$ volume. The direct named products agree.

Expanding $F_i=I_i+(F_i-I_i)$ from $N$ gives 80 ways to specify exactly which interiors are new, including the unchanged case. Of the added starts, 12.95% need at least two of the seven changes. [Combinations](A30-B30/d10-distance-increments.tsv) using at least two of the four additional states account for $9.52854 \times 10^{118}$ starts. The [subset comparison](A30-B30/d10-distance-subsets.tsv) holds the three inherited changes fixed and minimizes exterior work for each subset of the four. Omitting state 16115 alone cuts the minimum work by 9.86% and retains 99.9947% of the added starts. Those subsets inherit the full certificate by inclusion. Their alternative schedules are cost calculations.

Finally, rebuilding in reverse order from $V$ and independently reopening all seven states directly on $N$ produced the same grammar byte for byte. Call it $M$. Denote the original B27 panel by $H$ and retain the other [B28 labels](B28-distance.md#counting-named-starts). The [historical products](A30-B30/d10-distance-history.tsv) verify $N \subseteq M$, $M \cap H=R$, $M \cap A=M \cap B=\varnothing$, and inclusion of $X,W,Z,P$ in $M$. The [B29 accounting](B29-distance.md#union-with-the-earlier-panels) already includes $R$ in $N$. The updated union is

$$
|U_{30}|=|U_{29}|-|N|+|M|.
$$

The gain is $1.8175210117 \times 10^{120}$ distinct starts. Of those, $6.6389079547 \times 10^{119}$ lie outside B28. Three-move coverage still accounts for just $4.06590 \times 10^{-9}$ of B29.

## Next comparison

The [two unpriced states](A30-B30/d10-distance-residual.tsv) have unchanged-exterior floors of 615 and 618 on $V$. Both match all old closed responses at budget zero. Three exposed forests survive on 10241 and one on 10242. Price them before enlarging the inherited stems, then test whether the small residual exterior differences permit reuse of the later prices. The direct gain is limited to 0.542% of the ceiling. For larger gains, reopen the menu after changing a span and compare the true new coverage of nested offers against the best fixed-menu choice. At two moves, repeat on the next enlarged population.

## Replay

The first command verifies the input and [output pins](A30-B30/d10-distance-pins.sha256), reconstructs physical donors and exterior domains, replays the marked counts and cost models, and compares all tables. Controls include all 759,375 five-mask identities, [64 weighted six-tip cases](A30-B30/d10-distance-sankoff.tsv) and the [five-tip contraction test](A30-B30/d10-distance-domain-checks.tsv) on 64 patterns with 105 sources and 105 targets each.

The second command runs the complete acquisition into a fresh directory ending in `distance`. It needs Bash, Python 3.11 or newer, g++ with C++20, GMP and zstd. Reserve 24 GiB of available memory and 3 GiB of disk. The temporary compressed snapshot occupied 948 MiB. The archive here was built in stages, reusing the B28 and B29 helper executables while the B30 two-move pass ran. The driver compiles those helpers from source and runs both parts sequentially. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.

~~~bash
tests/topology_family/b30_distance.sh --check \
  ../ogi-phylo-results/larch3-A30-B30.H0IyfLus/distance ../ogi-phylo-results
tests/topology_family/b30_distance.sh /scratch/distance ../ogi-phylo-results
~~~
