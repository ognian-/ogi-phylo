# S38 · Four sites can agree on the score and disagree on the budget

[Campaign 38](A38-B38.md) · [Symbolic families](S38.md) · [Proof ledger](A38.md) · [Strassen exchange](strassen-A39.md)

**Five tips suffice to defeat every linear price on a four-site allocation.** There is an alignment with optimum eight. Each proper restriction admits at most two changes per site. The proposed vector $(2,2,2,2)$ satisfies every weighted lower bound on the four sites. No named tree realizes it. This matters when an integer certificate proposes specific costs on each site.

## The smallest example

Use an all-zero fixed ancestor. Read each four-bit word from its least significant bit. The five tips are words **5, 6, 9, 10 and 15**. The C masks on these tips are 21, 26, 19 and 28. Each coordinate has both states at least twice, including the reference.

| Sites with cap two | Minimum total on those sites | Trees satisfying the caps, out of 105 |
|---|---:|---:|
| Any single site | 1 | 63 |
| Any pair | 3 | 35 |
| Any triple | 5 | 14 |
| All four | 8 | **0** |

[All sixteen restrictions](A38-B38/s38-sites-restrictions.tsv) include the empty restriction. The twelve permutations of $(1,2,2,3)$ are the minimal attainable vectors, each realized by two named trees. For example $(1,3,2,2)$ and $(3,1,2,2)$ average to the impossible allocation. A linear inequality valid for both endpoints is valid at their midpoint. There are [six such pairs](A38-B38/s38-sites-opposites.tsv).

With fewer than five tips there are at most five distinct observed words including the reference. The exhaustive test below finds no such failure there. At five tips there are three [supports](A38-B38/s38-sites-holes.tsv), related by permuting the four sites. This minimality statement is for four varying binary sites with a fixed ancestor. A failure here means passing every joint cap test on proper restrictions and the full scalar optimum.

## How to verify every budget

A set of four-bit terminal words has a 16-bit support mask $w$ with bit zero set. Distinct leaf names carrying the same word do not change feasibility. One may attach extra copies at zero cost and refine vertices with zero-change edges. Counts of named trees still require keeping the leaf names.

A labeled tree maps to a connected subgraph of the four-cube. Subdivide each edge into single-coordinate changes, identify equal words and delete cycles. This never increases any coordinate charge. Conversely take a spanning tree on any connected superset of the terminal words. Attach each required leaf at its own word, including the reference. Prune unused branches, suppress bivalent vertices, resolve higher degrees for free and root at the reference edge. These operations cannot increase the per-site charges. Thus a cap vector is feasible precisely when it dominates a direction-count vector of one of those spanning trees.

The [native calculation](../tests/topology_family/a38_vectors.hpp) enumerates a connected set's spanning vectors by adding a nonzero leaf to an adjacent vertex. Every tree with at least two vertices has a nonzero leaf. Then visit sets in decreasing mask order. Merge the spanning vectors with the previously computed minimal vectors of every immediate superset and discard componentwise dominated costs. A coordinate direction has only eight edges, so a cap larger than eight can be clipped for feasibility. Tabulate the smallest fourth cap at each of the $8^3$ choices for the others.

The [replay](../tests/topology_family/a38_vectors.py) checks all 32,297 supports with four varying coordinates against the independent component and clade calculation in [S38](S38.md). It checks every minimal vector and every literal price on 4,505 supports through five tips, totaling 325,873 named trees. The reference edge is charged throughout.

| [Complete positive-cap census](A38-B38/s38-sites-vectors.tsv) | Number |
|---|---:|
| Minimal vectors over all supports | 550,164 |
| Proper restrictions feasible, below the full scalar price | 122,058 |
| Proper restrictions feasible, infeasible at the full scalar price | 47,793 |
| Proper restrictions feasible, infeasible above the full scalar price | 8,070 |
| Supports with at least one of the last two failures | 14,644 |

A cap test is a necessary check on a proposed exact allocation. Passing it allows a cheaper coordinate on the chosen tree. It does not assert equality, and independent successes on overlapping quartets need not have a common tree.

## Exactly 32 ordered prices in a small integer library

Consider the **55,863** failures at or above the scalar price. For each of **291** cases the target is exactly the [midpoint of two minimal vectors](A38-B38/s38-sites-midpoints.tsv). Even a bank of all linear prices would miss them. For the other **55,572**, use all distinct orientations of the five rows below. At a proposed budget $b$, reject when $p\cdot b<\min_x p\cdot x$ over the minimal vectors.

| Weights up to permutation | Ordered tests |
|---|---:|
| 1, 1, 1, 3 | 4 |
| 1, 1, 2, 2 | 6 |
| 1, 1, 2, 4 | 12 |
| 2, 2, 2, 3 | 4 |
| 2, 2, 3, 3 | 6 |

The [first-hit ledger](A38-B38/s38-sites-tariff.tsv) accounts for every linearly detectable case. The finite library for minimality consists of positive integer prices from one to four. A zero coefficient would read only a proper restriction. Divide out common factors. This leaves 29 unordered patterns. The [five witnesses](A38-B38/s38-sites-required.tsv) have pairwise disjoint sets of admissible separating patterns. All [36 five-pattern solutions](A38-B38/s38-sites-panels.tsv) were checked.

Even if orientations can be purchased separately, [32 permuted witnesses](A38-B38/s38-sites-oriented.tsv) have disjoint lists of separating ordered tests in this library. This proves the matching lower bound of 32. The coefficient limit matters. For example the ordered costs $(2,2,7,3)$ can separate two witnesses whose small-integer lists are disjoint.

## The sharp price bound without a coefficient limit

**Twenty-one ordered prices are necessary and sufficient, even allowing arbitrary nonnegative real weights.** The library is fixed across all supports and budgets. It has to reject every one of the 55,572 linearly detectable failures left after proper joint checks and the scalar minimum. The 291 exact midpoints are outside that task. A price with one zero entry only reads a proper restriction, so every useful direction is strictly positive.

| Largest allowed positive integer coefficient | Minimum library size |
|---|---:|
| 1 to 3 | Impossible |
| 4 | 32 |
| 5 to 6 | 26 |
| 7 to 10 | 22 |
| 11 and above | **21** |
| Arbitrary nonnegative real coefficients | **21** |

**Upper bounds.** The [four libraries](A38-B38/s38-sites-libraries.tsv) specify every direction in order and the number of cases charged to the first separating price. At height eleven take all twelve permutations of $(3,3,5,11)$, seven of $(6,6,10,11)$ and two of $(7,7,8,11)$. The orientations matter. The checker recomputes each weighted minimum from the direction counts and verifies each rejection with strict integer arithmetic.

**Finite lower bounds.** The [76 inputs](A38-B38/s38-sites-price-inputs.tsv) come from eight budgets and their site permutations, identifying identical tests. At each of the limits 3, 4, 6 and 10 enumerate all primitive prices. Record which demands each one satisfies. Discard actions contained in other actions. On an uncovered demand, try every remaining maximal action containing it, remove the newly covered demands and recurse. This proves the matching lower bounds at the right endpoints of each interval. [Search counts](A38-B38/s38-sites-prices.tsv) · [Independent integer verifier](../tests/topology_family/s38_prices.py).

**Unrestricted lower bound.** Three inputs give [thirty demands](A38-B38/s38-sites-price-real.tsv) after permutation. Number coordinates 0 to 3. In the table $i,j$ are special coordinates and $a,b$ are the others. Write $p_i$ for the weight of coordinate $i$.

| Type | Support | Caps | $i,j$ before permutation | Permuted demands |
|---|---:|---|---|---:|
| A | 6027 | 3, 2, 1, 3 | 2, 1 | 12 |
| B | 22443 | 3, 2, 2, 3 | 1, 2 | 6 |
| C | 5887 | 3, 3, 2, 2 | 3, 2 | 12 |

Any attained vector $v$ and rejected budget $x$ require $p\cdot(v-x)>0$. The verifier exhibits the following necessary inequalities among the attainable differences on each input. Exchange $a,b$ freely. On B also exchange $i,j$.

* A requires $p_j>p_a$, $p_i>p_j+p_a$ and $p_i>2p_a+p_b$. It identifies the largest and second-largest coordinates in order.
* B requires $p_i>p_a$, $p_i<2p_a+p_b$ and $2p_i>p_j+p_a$. It identifies the unordered pair of two largest coordinates.
* C requires a unique maximum $p_i$, with $p_i<2p_t$ for each $t\ne i$, and $p_i+p_j>2p_a$.

The twelve A demands need twelve different prices. None can handle B because their top pairs would have to agree and their bounds on the largest price disagree. None can handle C because C bounds the maximum by twice every other weight.

View the four coordinates as vertices of the complete graph. B needs one price per edge. A C demand is an edge with a specified endpoint $i$. If B shares a price with C, its pair must contain the peak $i$. If the other endpoint were $a$ instead of $j$, B would give $2p_a>p_i+p_j$, contradicting C. So each B price covers at most one C demand, on that same edge. An additional price can cover at most the three C demands at one vertex.

Suppose eight prices beyond A sufficed. Covering six B demands and twelve C demands forces exactly six B prices, each sharing one C demand, and two additional prices, each covering three C demands. But two vertices leave the edge between the other vertices untouched. Only one of its two C demands can be covered. Thus at least nine more prices are required, proving $12+9=21$.

## A second check on all budgets

Delete every cube edge in a direction set $D$ from a connected candidate superset. If $r$ components remain, any spanning tree pays at least $r-1$ edges in $D$. Impose all sixteen such inequalities. For every choice of the first three caps take the smallest possible fourth cap, then minimize it over connected supersets.

This uses necessary conditions only. We compare every resulting threshold against the attainable spanning vectors from leaf addition. They agree on [134,217,728 budget entries](A38-B38/s38-sites-components.tsv) including supports with inactive coordinates. The [independent component pass](../tests/topology_family/s38_components.cpp) reindexes the four triple projections and recovers the same 122,058 scalar and 55,863 joint failures. Agreement here is an exhaustive four-site result.

## Why fractional budgets need more prices

A fractional allocation can pass every linear test exactly when it dominates a convex combination of attainable vectors. After testing every proper restriction against this convex relaxation, **49 ordered prices suffice and are necessary** for a fixed library covering every support. One is the scalar price. This leaves **48** after a scalar check, compared with 21 for the corresponding integer failures. In both comparisons the library is chosen once. The price minimum for a given direction depends on the support.

| [Shape](A38-B38/s38-sites-facets.tsv) | Distinct orientations | Support and direction pairs defining a facet |
|---|---:|---:|
| 1, 1, 1, 1 | 1 | 15,110 |
| 1, 1, 1, 2 | 4 | 17,424 |
| 1, 1, 1, 3 | 4 | 408 |
| 1, 1, 2, 2 | 6 | 13,782 |
| 1, 1, 2, 3 | 12 | 3,084 |
| 1, 1, 2, 4 | 12 | 192 |
| 2, 2, 2, 3 | 4 | 476 |
| 2, 2, 3, 3 | 6 | 234 |
| Total | **49** | **50,710** |

The earlier library with integer coefficients up to four can omit 17 of these orientations when testing integer charges. The smaller 21-price library also uses directions that need not define facets.

**Sufficiency.** At each support retain a direction only if four affinely independent attainable vectors minimize that price. Include the already checked positive facets on every lower-dimensional projection, padding their weights with zeros. This outer polyhedron has the nonnegative orthant as its recession cone, since it includes single-coordinate lower bounds. Enumerate all intersections of four independent bounding planes and retain the feasible ones. The [integer implementation](../tests/topology_family/s38_facets.cpp) uses determinants throughout and checks every resulting vertex for membership in the original list of attainable vectors. This proves equality with the convex hull of those vectors plus the orthant. The argument starts at one site and proceeds to four.

Across the four-site supports, the [checker](A38-B38/s38-sites-vertices.tsv) tried 44,424,829 plane combinations. Of these 31,573,707 were independent and 2,353,465 gave feasible intersections. All **392,539 distinct vertices**, counted within support, occur among the 550,164 minimal attainable vectors. During discovery we also clipped the nonnegative price cone of each minimizer by its comparisons with the other vectors. That gave the same facets. The vertex test verifies the proposed list directly.

**Necessity.** For each proposed direction the [witness table](A38-B38/s38-sites-facets.tsv) gives a support and four affinely independent minimizers. Take their mean. Every valid price tight there must be tight on all four vectors, so it must have that same direction. If a finite list omits the direction, each price in the list and each proper facet is strict at the mean. Decrease one coordinate by a sufficiently small rational amount. All listed tests still pass while the omitted price fails. This lower bound also allows arbitrary real coefficients.

**Why pairs and triples suffice on proper integer projections.** Enumerate the edge subsets of the smaller cubes separately. On [all 109 three-site supports](A38-B38/s38-sites-proper.tsv), 6,370 of 6,976 positive cap assignments through four are feasible. Pair tests reject 557 of the others, the full scalar test rejects 40, and permutations of $(1,1,2)$ reject the last nine. The [independent reader](../tests/topology_family/s38_facets.py) checks all these cases. Hence passing all linear prices on proper restrictions is enough to pass their joint integer tests here. At four sites the 291 midpoints are the precise exceptions.

## Minimal midpoint obstructions

Keep the reference word zero. Give each other distinct word one named tip. A permutation of sites transports the support, the budget and the endpoints together. The 291 cases form [27 groups](A38-B38/s38-sites-orbits.tsv) under those permutations. For each representative, enumerate all rooted binary names and score them site by site. This gives 1,115,205 full inputs to the named-tree test, including repeated supports under different budgets. Then remove each site and each nonreference word separately. Transport every answer back to the original coordinates and check the counts at both midpoint endpoints.

| Nonreference words | Ordered cases | Groups | Minimal cases | Minimal groups |
|---|---:|---:|---:|---:|
| 5 | 3 | 1 | 3 | 1 |
| 6 | 28 | 3 | 4 | 1 |
| 7 | 152 | 16 | 104 | 12 |
| 8 | 108 | 7 | 12 | 1 |
| Total | **291** | **27** | **123** | **15** |

Here minimal means that removing **any** one nonreference word restores joint feasibility at the same cap. Removing a site already does so by construction. The word test is sufficient for inclusion minimality since removing requirements preserves feasibility. In the [full deletion ledger](A38-B38/s38-sites-deletions.tsv) the entries of `site_deletions` are counts in site order and `word_deletions` follows `words`. For every zero count after a word deletion the smaller support and unchanged cap also occur in the midpoint list. The [literal calculation](../tests/topology_family/s38_midpoints.py) checks this equivalence in both directions. Both [surviving d10 tests](A38-prices.md#deleting-a-physical-tip) belong to minimal groups.

## Actual columns and the floor restriction

Use every unambiguous binary physical column with at least two occurrences of both states, counting the reference. Code the reference state as zero. Keep repeated patterns at their own site addresses. The [physical census](../tests/topology_family/a38_sites.cpp) checks every ordered-by-address selection of four distinct sites and the [reader](../tests/topology_family/a38_sites.py) rebuilds an example of every observed support from the pinned R21 witness.

Let $h$ be the maximum number of sites that can attain their single-site floors together. The floor restriction insists on attaining that number. The scalar relaxation selects positive integer site costs satisfying every exact pair and triple price, the distinct-word lower bound $|W|-1$, and the minimum total $8-h$ from the number of releases. It does not require the separate minima to come from a common tree.

| [Case](A38-B38/s38-sites-results.tsv) | Eligible sites | Selections | Floor restriction loses all optima | Loss of two | Four-site price beats relaxation |
|---|---:|---:|---:|---:|---:|
| d2 | 158 | 24,992,045 | 23,026 | 8,882 | 4,557 |
| d6 | 316 | 407,624,595 | 893,874 | 335,701 | 98,178 |
| d10 | 148 | 19,190,605 | 8,118 | 2,179 | 3,177 |

These last two phenomena are disjoint even over [all possible supports](A38-B38/s38-sites-cone.tsv). On 3,273 supports the exact price improves the relaxation by one. On another 1,938 the floor restriction loses one and on 96 it loses two. The other 26,990 do neither. Examples on d10 are sites 493, 500, 501, 563 for a loss from eight to nine, and 69, 475, 525, 543 for an improvement from seven to eight. [Addresses and allocations](A38-B38/s38-sites-examples.tsv) · [Complete groups](A38-B38/s38-sites-groups.tsv).

## Feed the result back into d10

Reopen all 148 [recorded proposals](A38-B38/s38-sites-paid.tsv) from U30 and A31 through A38. These include repeated arms. Resolve each physical site through the original 180 pattern representatives and restore the floor, checking that the full cost is $375+253=628$. Apply the exact joint cap test to all 19,190,605 physical binary quartets per proposal, **2,840,209,540** comparisons. The 629 witness passes all quartets. The floor-only control fails 8,157,728.

Of 148 proposals, **25** fail. There are 19 failures of the full scalar price and 51 additional failures of joint feasibility. Thirteen proposals fail only the joint check. The [70 physical rows](A38-B38/s38-sites-paid-cuts.tsv) use 28 different quartets. All admit linear prices. These use the cheapest small integer separators found per case, independent of the universal 32-test panel.

* **Parent 896, wave 4** budgets $(2,3,1,1)$ at sites 142, 156, 439 and 644. The scalar optimum is seven. With weights $(1,1,1,2)$ it pays eight against a minimum of nine. This particular inequality would reject 17 proposals across campaigns.
* **Parent 1487, wave 3** budgets $(1,3,1,1)$ at sites 142, 156, 439 and 528. Eight distinct words already require seven. The original A38 ledger generated this same row.
* Freeze the 27 addresses of the A30–A35 failures. They capture eight of the nine later failed selections, covering four of the five rejected proposals. The single recurrent row on 142, 156, 439 and 644 alone catches those same four. This is a retrospective comparison.

All affected proposals had already acquired a different rejection or the same row. The count ledger and **628–629** score interval stand. Buy the recurrent row first in the next comparison and measure the remaining search. Keep the 291 midpoint cases for testing disjunctions when the scalar and linear prices are silent.

The [target-score test](A38-prices.md) goes beyond these recorded proposals. Only two of the 110 physical midpoint conditions can arise at 628 under the original unconditional rows and all the separate binary prices. Each has a verified example that fails just that one test. This makes the two explicit disjunctions useful even though all 148 historical proposals missed them.
