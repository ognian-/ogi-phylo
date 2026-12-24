# B29 · Opening several optional stems in one d10 grammar

[Starting language](B28-enrichment.md) · [Earlier neighborhoods](B28-distance.md) · [Replay](../tests/topology_family/b29_distance.sh) · [Local archive](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/distance/)

**No sequence of at most three rooted NNIs improves any of $4.3907054916 \times 10^{120}$ distinct d10 starts at 629.** The [certified union](A29-B29/d10-distance-union.tsv) grew 5.36659 times. Most of the gain came from a 30-tip clade with three distinct states. Each state's initial lower bound fell short by two changes. Checking the actual licensed changes resolved all three.

D10 uses 297 named tips, binary trees with unordered children and a charged reference edge. We count each starting tree at score 629 once, even when different paths reach the same endpoint. The two-move test prices rooted nearest-neighbor interchanges. The three-move test allows any three original proper clades to disappear and considers all binary refinements. This covers all sequences of up to three rooted NNIs, including paths through worse trees. It does not settle the unrestricted 628 question.

## Two moves throughout B28

**No sequence of at most two rooted NNIs improves any of the $1.3155756938 \times 10^{129}$ B28 starts.** This extends the previous coverage by 14.78%.

The [raw expansion](A29-B29/d10-distance-expanded.tsv) takes 415,107 compact states and 28,900,807 productions to 3,450,894 exact Fitch states and 697,873,714 productions. Each compact inside count, production and charged root score was checked. The dynamic program for exteriors found several possible responses at 3,431,774 states and 32,004,091 varying entries across those states.

The [first sweep](A29-B29/d10-distance-separated.tsv) covered 2,662,146,574,020 orientations. Every single NNI passed with its original exterior. Relaxing the exterior to allow a second move left 11,276,806 potential improvements in 1,448 groups across 108 sites. Propagating these changes upward took 13,525,926 lifts and yielded 1,459 messages. Of 11,813,148,454 [separated queries](A29-B29/d10-distance-bounds.tsv), 17,139,979 needed the full bound. No negative bound remained in the sibling, chain or fork cases.

The [physical counts](A29-B29/d10-distance-coverage.tsv) came from two different passes. The compact grammar sums each marked product with its exterior and both interior multiplicities. The raw grammar propagates the same counts forward. Their exact branch totals agree. For $n$ trees and $b$ branch vertices of internal degree three, this gives $590n$ single moves, $8(294n+b)$ adjacent orientations and $4(43365n-294n-b)$ separated choices. A second rotation on the same edge restores the start or reduces to one rotation.

The [adjacent pass](A29-B29/d10-distance-adjacent.tsv) still sees 1,488 complete interior profiles and 115,707 ordered profile pairs. Distinct exterior domains fell from 156,276 to 152,181 even as the population grew. Incoming arcs share a price only when their parent exterior domains and complete sibling profiles agree. For example, [state 325941](A29-B29/d10-distance-heavy.tsv) has 1,116,828 incoming arcs and 514,419 such representatives.

The pass covered 8,080,862,062,997,416 adjacent orientations. It needed 17,951,600 fresh prices across the [balanced and chain windows](A29-B29/d10-distance-shapes.tsv). The 176,869,350 fully evaluated windows yielded no negative bound.

## Which stem should open first?

Use the [B28 notation](B28-distance.md#selecting-two-further-cuts). The panel $H$ has the older compulsory enlargements. Conditioning it on a visit to a particular 70-tip state gives $R$. Enlarging that state with B27 interiors gives $X$. Requiring two more visits and enlarging their 33- and 20-tip interiors gives $P$.

The [floor screen](A29-B29/d10-distance-screen.tsv) considers all eligible single-state spans disjoint from the 70-tip stem. The floor must reach 629 for every original pair of sibling and upper responses. Among cuts disjoint from **all three** inherited stems, the best passing candidate on $R$ had 25 tips. On $P$ the best had nine. The test misses two sources of gain. A single named span may have several distinct states, and a floor below 629 can reflect an overly permissive relaxation.

The [cost comparison](../tests/topology_family/b29_distance_cost.cpp) includes every positive-gain candidate on $R$ disjoint from all three inherited stems, regardless of state multiplicity. For a state $x$ with $I_x$ old interiors and $F_x$ licensed B28 interiors, the gain is $(F_x-I_x)E_x$. The exterior count $E_x$ depends on which other stems have already been enlarged. We computed it on $R$ and on the same grammar with all three inherited interiors set to their B28 volumes.

For each choice, the structural cost is the number of named exterior productions left after requiring a visit to $x$ and replacing its interior by an atom. This measures the input to the pricing pass. The work of combining reachable mask records remains data dependent. We [ranked](A29-B29/d10-distance-costs.tsv) each candidate by the gain it would give with all three inherited changes in place, divided by the cost of checking it first.

Of 1,341 candidates, 1,283 had one state at the span and 358 of these passed the floor. The best floor-passing candidate ranked 77th on the full list. The leader, state 12840, needs 365,183 exterior products if checked before the inherited changes and 3,301,710 if checked afterward. Its span has three states, ranked first, third and sixth. We took them all. The runner-up was a nested 21-tip proposal. We also took the highest ranked passing disjoint stems until none remained, initially eight tips and then 17.

## Three different states at one 30-tip span

On the selected span, states 12840, 12841 and 12842 of $R$ have distinct licensed images in B28. Matching just the span would lose the restriction on where each interior is allowed. The synchronized product checks both the complete old interior and every accepting exterior at each state. Assigning the second image to the first state failed this check.

No tree can visit two different states of this span. We isolated the three active slices separately, then generated them again during successive global replacements. The paired old and new grammars agreed byte for byte with the isolated slices. The [global replacement](../tests/topology_family/b29_distance_chain.cpp) leaves all bypasses in place. It keeps distinct states when an old branch and an imported branch have the same span. A donor production shared by several imported states is stored only once.

Each of the three [interior checks](A29-B29/d10-distance-literal.tsv) began with a floor of 627 in at least one unedited exterior. A floor of 627 says nothing about whether an arrangement costing 627 exists. The [second test](../tests/topology_family/b29_distance_literal.cpp) used the actual licensed interior and all its changes.

* When the stem survives and the exterior is unchanged, compute the three-contraction interior prices in every original accepting exterior. Account for the original sibling and upper masks separately at a contraction boundary.
* When the stem survives and the interior is unchanged, choose one physical old donor across all disputed sites. When both sides change, each uses at most two contractions. Retain the cheapest attainable price for each complete interior response. An old response at no larger cost and budget transfers the earlier proof.
* When the stem disappears, two contractions remain. Compare the entire exposed interior forest with old forests at the same or lower budget. For every unmatched forest and affordable exterior, apply the forced-base and four-gamete floor. For surviving combinations, price one common binary resolution across all sites.

All three tests used the same site labels and contraction budgets as B28. The response quotient forgets multiplicity only for minimization. The three 30-tip interiors alone required 361,704,557 local trials. All 14 unedited responses had literal donors. Even so, the first state produced 153 unmatched exposed forests at zero interior edits and 15,007 at two. Opening the boundary can distinguish interiors that a resolved root cannot.

| State in $R$ | Image in B28 | Interior trials | Mixed forests | Full prices | Changed closures |
|---|---|---:|---:|---:|---:|
| 12840 | 99262 | 306,949,758 | 69,234,213 | 2,789,198 | 742 |
| 12841 | 99263 | 27,239,145 | 4,011,230 | 1,051,707 | 589 |
| 12842 | 99264 | 27,515,654 | 51,152 | 187,364 | 229 |

No price fell below 629. The last row needed no trial with an unchanged interior at a contracted stem. Its 20 unmatched one-edit forests and 1,111 two-edit forests still required a fresh check.

## The remaining disjoint stems

The earlier 21-tip proposal lies **inside** the 30-tip span. Trying to schedule both together on $R$ failed the disjointness check. After installing the three 30-tip changes, we reopened the menu and selected the surviving original 21-tip state. It now applies only to paths bypassing those three substitutions. Conditioning on that exact state preserves the imported interiors elsewhere. The 21-, 8-, 17-, 20-, 33- and 70-tip states selected in this second round have pairwise disjoint spans.

For each subset of these six changes and each possible next change, the planner counts the exterior products on the active slice. These 192 costs determine all [720 orders](A29-B29/d10-distance-order.tsv). The [order calculation](../tests/topology_family/b29_distance_order.py) minimizes their sum, then the largest single cost, then the state sequence. The reverse order constructs the same final grammar byte for byte.

| Rule | Tip counts in order | Exterior products | Rank |
|---|---|---:|---:|
| Minimum total | 17, 8, 21, 20, 33, 70 | 3,201,485 | 1 |
| Smallest donor first | 8, 17, 21, 20, 33, 70 | 3,201,764 | 2 |
| Fewest tips first | 8, 17, 20, 21, 33, 70 | 3,252,422 | 6 |
| Cheapest original exterior first | 70, 21, 20, 17, 33, 8 | 16,091,211 | 645 |
| Reverse of selected order | 70, 33, 20, 21, 8, 17 | 16,936,357 | 720 |

Opening 70 first has the smallest immediate cost, 277,365. Its 2,810,330 new interior products then appear in each subsequent exterior. Sorting by donor size alone came within 279 products of the minimum. The new 17-tip interior replaces almost all of the old one at a compulsory stem, so opening it first adds just two products to the cost of checking the eight-tip stem.

Two of the six steps avoided edited exterior pricing altogether. The [17- and eight-tip comparisons](A29-B29/d10-distance-transferred.tsv) matched every new exposed forest and every resolved response through two contractions to an old offer at no larger budget or price. The 17-tip step had 124, 799 and 2,626 exposed forests at the three budgets. The eight-tip counts were 35, 78 and 105. The unchanged exterior already passed the floor for all interior changes, which covers three edits inside a retained stem. The planner still charges the raw exterior products inspected at these steps.

The 21-tip cut needed the explicit local test. Eleven resolved exteriors had a floor below 629. The unchanged boundary had 66 unmatched exposed forests despite every unedited closed response matching exactly. The 11,633,264 mixed trials on this restricted slice required 1,859,204 full prices. None improved the start.

For the remaining three cuts, we recomputed the [exterior forests](A29-B29/d10-distance-frontier.tsv) through two contractions, then applied the unchanged-exterior floor and resolved every surviving exterior forest before testing a retained stem. All resolved exterior floors reached 629. A lost stem required direct [mixed prices](A29-B29/d10-distance-mixed.tsv) on the surviving open forests. For the 20-tip stem the number of two-edit exterior forests grew from 42,519 on B28's smaller panel to 47,148. Exactly 6,354 still needed a mixed check, and both panels required 2,196,154 full prices.

The [donors](A29-B29/d10-distance-donors.tsv) include one physical old tree for every unedited new response. Of 70 transfers, 64 matched literally. On the 33-tip step, four of 13 responses required a nonliteral donor. Candidate 9 used donor 0 at both columns 70 and 176. The independent [domain calculation](A29-B29/d10-distance-domains.tsv) checks the reachable masks through three contractions directly on the unreduced exterior. On the 70-tip step the two nonliteral responses used columns 52 and 71. Each selected donor serves all columns at once.

The [last three proofs](A29-B29/d10-distance-proof.tsv) brought the total to 137,689,013 mixed forest trials across the nine steps. Of these, 976,000 combinations reached the refinement calculation, which evaluated 8,247,392 full prices. The separate retained-stem checks combined 1,560 pairs of changed responses. No price fell below 629.

## Counting physical starts

Every [step](A29-B29/d10-distance-stages.tsv) has a current panel $C$, an active old slice $D$, its enlarged slice $E$ and the next panel $N$. The independent [named product](../tests/topology_family/b29_distance_overlap.cpp) checks $D\subseteq C$, $D\subseteq E$, $C\cap E=D$, $C\subseteq N$, $E\subseteq N$ and $|N|=|C|+|E|-|D|$. Each product has exactly 593 common marked vertices per common tree. Each panel intersects with itself. A tree with $k$ derivations contributes $k^2$ to this product, so equality to the original count verifies uniqueness.

The [product reader](../tests/topology_family/b29_distance_product.hpp) must retain repeated local matches. In a combined grammar the old and imported states may share a child pair while having disjoint accepting contexts. The earlier reader rejected such a pair locally. After the 30-tip changes there are 40 such pairs, yet every complete tree has a unique derivation. A [four-tip control](A29-B29/d10-distance-product-control.tsv) uses two states for the same cherry, each accepted with a different third tip. Its two derivations give two pairs in the self-product. Letting both states also use the first context gives three derivations of the same two trees and five pairs. The second grammar fails the uniqueness check.

A second [calculation](../tests/topology_family/b29_distance_volume.py) marks exactly which of the six states each tree visits before the second round. The sum of the [visitation counts](A29-B29/d10-distance-visits.tsv) at each grammar state must equal its original inside count. For a root visitation set $S$, the number of accepting contexts is its count divided by $\prod_{i\in S} I_i$. This division must be exact. Replacing $I_i$ by $F_i$ for each grant recovers every intermediate volume. Expanding $F_i=I_i+(F_i-I_i)$ counts starts requiring each exact subset of genuinely new interiors. Two disjoint spans need not have independent visitation probabilities.

The six cuts have 16 possible visitation sets. The 17- and 70-tip states are compulsory. All 64 combinations of old and genuinely new interiors occur. With just the three inherited changes on $R$, the B28 menu would cover $9.0468455693 \times 10^{119}$ starts. Installing the three 30-tip changes first adds $3.1340114409 \times 10^{120}$ to that figure. Their contributions add exactly since the three states cannot co-occur.

[Repricing the contexts](A29-B29/d10-distance-contexts.tsv) changes the apparent gain of each further cut. The old 21-tip proposal would have added $8.6911589795 \times 10^{119}$. After the 30-tip change that drops to $3.0362236766 \times 10^{119}$. The eight-tip gain rises from $1.0043784144 \times 10^{118}$ to $4.4837497 \times 10^{118}$. Together the [combinations requiring at least two](A29-B29/d10-distance-increments.tsv) of the 21-, eight- and 17-tip grants add a further $3.3845915734 \times 10^{117}$.

## Union with the earlier panels

The [historical intersections](A29-B29/d10-distance-history.tsv) put the B28 panels $X,W,Z,P$ entirely inside the final grammar $N$. The intersections of $N$ with donors $A$ and $B$ are empty. Its intersection with $H$ is exactly $R$, which already lies in $X$. Write $V=X\cup W\cup Z\cup P$. The [B28 intersection identities](B28-distance.md#counting-named-starts) give $|V|\simeq 8.1814937833 \times 10^{119}$. Replacing $V$ in the old union gives

$$
|U_{29}|=|U_{28}|-|V|+|N|.
$$

The [stepwise intersections](A29-B29/d10-distance-overlap.tsv) give $3.5725493037 \times 10^{120}$ additional starts. Of the final union, $4.1637832437 \times 10^{119}$ (9.48%) were outside the B27 grammar. Three-move coverage still accounts for only $3.3374784 \times 10^{-9}$ of B28. All other B28 starts remain unresolved at radius three. The [B29 enrichment](B29-enrichment.md) adds further trees that require a separate audit.

The next candidates by projected gain per early exterior product are two states at a 31-tip span containing the 30-tip span. Recompute the available contexts before pricing either state. The 21-tip result shows why adding the original individual gains would overcount. For cheaper screening, check the entire two-edit interior against the old one first where the donor is small. This avoided materializing edited exteriors at both the eight- and 17-tip cuts.

## Reproduction

The controls repeat all 759,375 five-mask identities, [64 weighted six-tip cases](A29-B29/d10-distance-sankoff.tsv) and the [five-tip contraction check](A29-B29/d10-distance-domain-checks.tsv) on 64 patterns, 105 starts and 105 targets per start.

The first command verifies the input and [output pins](A29-B29/d10-distance-pins.sha256), independently reconstructs named donors and disputed exterior domains, recomputes the order and marked volumes, and checks the published tables. The second runs the full acquisition into a fresh directory ending in `distance`. It needs Bash, g++ with C++20, GMP, zstd and Python 3.11 or later. Set `B29_SERIAL=1` to keep the raw branch recount separate from the separated-pair check. Reserve 24 GiB of available memory and 3 GiB of disk. The temporary compressed snapshot occupied 909 MiB. Byte-for-byte frontier replay assumes the same C++ standard library because some dictionary identifiers depend on hash-table iteration.

Here we ran the two large calculations in stages. The final product reader reproduced the original candidate menus, exterior costs and 30-tip grammar files byte for byte. The fresh driver runs the two-move and three-move calculations sequentially.

~~~sh
tests/topology_family/b29_distance.sh --check \
  ../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/distance ../ogi-phylo-results
B29_SERIAL=1 tests/topology_family/b29_distance.sh /scratch/distance ../ogi-phylo-results
~~~
