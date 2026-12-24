# B27 · When an optional clade is the best place to graft

[B26 premises](B26-distance.md) · [Named products](../tests/topology_family/b27_distance_overlap.cpp) · [Boundary prices](../tests/topology_family/b27_distance_optional.cpp) · [Replay](../tests/topology_family/b27_distance.sh)

**No sequence of at most three rooted NNIs improves any of $9.2747629049 \times 10^{118}$ distinct d10 starts at 629.** This [union](A27-B27/d10-distance-union.tsv) is 13,802.05 times the previous one. Almost all the increase came from one optional 70-tip clade. The cut was safe to enlarge once we computed which masks the rest of the tree could actually return at two sites.

D10 uses 297 named tips, unordered binary children and a charged reference edge. Every starting tree counted here costs 629. The three-move test allows loss of any three old proper clades, followed by every binary refinement. This contains all sequences of up to three rooted NNIs, even through uphill intermediate trees. We count each starting tree once. The number of distinct endpoints is a different question. The unrestricted interval remains **628–629**.

## Choose a cut after conditioning on its occurrence

The compulsory 10-tip cut was the cheapest large gain in B26. Its interior already covers all 2,027,025 rooted binary trees. Reopening the [compulsory cuts](A27-B27/d10-distance-mandatory.tsv) against the full B26 construction left a chain of equal gains at 17, 19 and 26 tips, plus an independent 34-tip gain. We took the 17-tip cut and then the 34-tip cut. All their budget-zero through budget-two frontier prices [transferred](A27-B27/d10-distance-proof.tsv). Neither needed a new mixed calculation. Write $H$ for this enlarged panel.

An optional state with many accepting contexts and a restricted interior can yield a much bigger gain. The [candidate search](../tests/topology_family/b27_distance_menu.cpp) intersects $H$ with B26 full. It keeps a pair of states when their named interior intersection equals the entire old interior and their exterior intersection equals the entire old exterior. This check tolerates changes in the number of grammar states sharing a span.

For a proposed cut $x$, let $I_x$ and $E_x$ count the old interiors and accepting exteriors. Let $J_x$ count all interiors of the matching B26 state. The [splice](../tests/topology_family/b27_distance_splice.cpp) conditions the old panel on visiting $x$. It keeps just those ancestral productions leading to $x$ and all productions on disjoint side branches. In the resulting panel $R$, the cut is compulsory. Replacing the whole interior gives panel $G$. On the selected cuts the old state is unique on its span, so $R=H\cap G$. The independent product checks this identity again. The exact additional count over $H$ is

$$
 |G|-|R|=(J_x-I_x)E_x .
$$

We screened 6,924 proposals with positive gain. For four optional tip limits and a compulsory comparison, the [shortlist](A27-B27/d10-distance-picks.tsv) takes the largest such gain under each limit. The gap over the runner-up exceeds the entire historical donor volume whenever a runner-up exists. Intersections with those donors cannot change the winners.

| Tips | Starts added over $H$ if accepted | [Outcome of the cheap tests](A27-B27/d10-distance-gates.tsv) |
|---:|---:|---|
| 26 | $5.0354 \times 10^{117}$ | Two new unedited responses lack a donor |
| 34 | $6.1606 \times 10^{117}$ | One unedited response lacks a donor |
| 70 | $9.2741 \times 10^{118}$ | Passes both tests |
| 84 | $1.1512 \times 10^{120}$ | The original exterior floor drops to 625 |
| 167 | $1.7089 \times 10^{118}$ | The original exterior floor drops to 531 |

These are separate proposals. We make no exclusion claim on the four that miss a test. In particular a loose floor or an unmatched response does not imply a cheaper tree.

## Check the stem with its actual exterior

The old and new [active panels](A27-B27/d10-distance-active.tsv) must have identical exterior productions after replacing the cut by an atom. For pricing we subtract 149 private changes, root at the cut and treat the charged reference as a leaf. The two sides of the stem are now independent subtrees. Each side preserves all its production alternatives.

The [pricing quotient](../tests/topology_family/b27_distance_shell.hpp) identifies tips with identical complete transformed masks. An internal state is identified by its entire set of unordered child-class pairs. Induction on the tree shows that this preserves the set of attainable trees of mask vectors, including refinements after contracting a given number of internal edges. Duplicate realizations cannot change a minimum. The named counts use the unreduced grammar.

**Retained stem, unedited interior.** Every old interior remains available. The new panel has 13 original Fitch profiles, 11 of which match literally. We need the two additional profiles even when all three contractions lie outside. For each disputed column the [projection](../tests/topology_family/b27_distance_optional.cpp) computes the complete set $D_t$ of attainable exterior root masks through three contractions. A transparent branch carries the multiset of ports exposed by contracting its stem. Enumerating all binary refinements of a multiset uses the fact that every resolution has a cherry. A parent uses one original production before refining. This projection retains all four bases and does not prune on price.

Let $P$ be a new profile and $Q$ an old one with internal prices $c_P,c_Q$. Transfer is justified when

$$
 c_Q + \sum_t [\exists e\in D_t : (P_t\cap e\ne\varnothing) \land (Q_t\cap e=\varnothing)] \le c_P .
$$

For any attainable exterior tree this sum upper-bounds the possible extra join price. One donor must work across all sites. Allowing different worst exteriors at different sites only weakens the test. Projecting two disputed columns sufficed for both additional 70-tip responses. A comparison that allowed every base observed somewhere in the exterior failed on both. The [screening table](A27-B27/d10-distance-gates.tsv) records those failures under `support_misses` and the failures after projection under `missing`.

The same projection reduced the number of unproved profiles from eight to two on the 26-tip proposal and from six to one on the 34-tip proposal. A natural next test is to project pairs of disputed columns together and maximize the **signed** sum of the two join differences. The same exterior may force a saving at one position whenever it adds a penalty at the other. The larger 84-tip proposal needs a stronger bound on the unedited exterior first. All 102 of its exposed records failed the floor.

**Interior changes and losses of the stem.** With the stem contracted, at most two contractions remain to distribute between the sides. With the stem retained and the interior changed, at most two contractions can lie outside. The [exterior DP](../tests/topology_family/b27_distance_frontier.cpp) therefore needs budgets 0–2. The [frontier](A27-B27/d10-distance-frontier.tsv) has 9, 713 and 41,319 exposed records. The exterior grammar contracted from 148,547 products to 96,948 for pricing.

For an exposed outer forest, take its internal price. At each site find the smallest set of bases containing all forced interior singletons and meeting every exterior port mask. Connecting that many distinct bases costs at least its cardinality minus one. A detached branch is equivalent to a terminal with its Fitch mask and an additive price, since attachment outside the mask costs one.

Five disjoint biallelic pairs witness all four gametes inside this cut. Each still costs at least one extra change **even when a port forces an additional base**. Equality with the distinct-base minimum at both columns would connect each base in a single component. Separating the two original base components at each column would then display the two incompatible splits on the four witness tips. Extra components cannot remove this contradiction.

The original exterior passes the floor for all interior changes. Among edited exterior forests, 436 and 35,162 records remain below 629 at budgets one and two. The strengthened floor did not reduce those counts here. Resolving the exterior before joining a retained stem leaves just 9 and 71 distinct responses respectively, all excluded by the floor. When the stem is absent, budget-one exterior records require interior budgets zero and one. Budget-two exterior records require only unedited interiors. Each surviving pair of exposed frontiers is priced by the coherent B26 refinement algorithm.

The [mixed calculation](A27-B27/d10-distance-mixed.tsv) therefore stops the interior DP after one contraction, at 913 and 28,523 exposed records. This leaves $436(913+28{,}523)+35{,}162(913)=44{,}937{,}002$ trials. Counting sites where the port masks have empty intersection excludes all but 17,205. On those, the [exact check](A27-B27/d10-distance-optional.tsv) holds out one port, resolves the rest together and joins the held-out port. All 159,731 resulting prices are at least 629.

## Count the union after repricing

The earlier donor panels $A$ and $B$ are disjoint. With $f(X)=|X|-|X\cap A|-|X\cap B|$, the [named intersection ledger](A27-B27/d10-distance-overlap.tsv) gives

$$
 |A\cup B\cup H\cup G| = |A|+|B|+f(H)+f(G)-f(R).
$$

Both donors lie inside B25 full. Subtracting the B25 intersection for each of $H,G,R$ with the same signs gives the starts outside B25 full. In this example neither $R$ nor $G$ overlaps either donor.

The two compulsory substitutions contribute $1.2928916803 \times 10^{113}$ additional starts. The optional graft adds $9.2740779913 \times 10^{118}$. Of the final union, $2.0605468118 \times 10^{118}$ starts (22.22%) are outside B25 full. B26 full contains the whole union, which covers only $3.5124544 \times 10^{-10}$ of that grammar.

## Two rooted NNIs on all B26 starts

**No sequence of at most two rooted NNIs improves any of $2.6405361578 \times 10^{128}$ B26 starts.** This [coverage](A27-B27/d10-distance-coverage.tsv) is 2.03176 times that of the B25 grammar. New B27 starts remain outside this audit.

The [raw expansion](A27-B27/d10-distance-expanded.tsv) takes 413,542 compact states and 25,497,249 products to 3,438,248 exact states and 553,374,214 products. The B26 in-memory checker verifies the charged root score and each compact state's count. The separated, adjacent and physical-count passes share this ordering. The last recount independently checks the compact grammar's marked moments.

The [first sweep](A27-B27/d10-distance-separated.tsv) covered 848,872,217,352 orientations. Allowing one exterior edit left 3,959,564 possible gains in 1,038 groups. Propagating the changed responses through the grammar required 13,401,817 lifts and left 1,049 messages. Of 9,067,935,128 separated queries, 15,538,474 required full bounds. No negative bound remained in the [sibling, chain or fork cases](A27-B27/d10-distance-bounds.tsv).

The [adjacent pass](A27-B27/d10-distance-adjacent.tsv) covered 2,086,537,062,547,184 orientations. It groups incoming arcs by the complete outside domain of the parent and the entire sibling profile. For example, [state 325871](A27-B27/d10-distance-heavy.tsv) has 1,114,675 arcs and 506,785 representatives. Pricing the [balanced and chain windows](A27-B27/d10-distance-shapes.tsv) required 20,517,707 fresh prices. The 113,192,398 fully evaluated windows produced no negative bounds. Repeating an edge either restores the start or reduces to one move.

## Replay

The first command validates the [pinned receipts](A27-B27/d10-distance-pins.sha256) without writing to the archive. The second runs the full audit serially into a fresh directory. It uses Bash, g++ with C++20, GMP, Python 3.11 or later and zstd. The campaign used GCC 16.2.1 and Python 3.14.10. Reserve 18 GiB of available memory and 2 GiB of disk for serial replay. The compressed temporary snapshot occupied 781 MiB here. The campaign overlapped stages on a thermally throttled host. Compare operation counts, since elapsed times include varying host contention.

~~~sh
tests/topology_family/b27_distance.sh --check ../ogi-phylo-results/larch3-A27-B27.vrbzyRru/distance
tests/topology_family/b27_distance.sh /scratch/b27-distance ../ogi-phylo-results
~~~

All 759,375 five-mask inputs pass the rotation identities. The [Sankoff controls](A27-B27/d10-distance-sankoff.tsv) use all 945 rooted six-tip topologies on each of 64 weighted instances with a common four-tip clade. The cut DP agrees in every case, including 60 with improvements and 15 with multiple starting trees. For each disputed exterior column all three unpadded arrangements occur in the projected mask domain. With the remaining tips exposed directly, the stronger floor improved on the previous floor in 36 cases and never exceeded the unrestricted six-tip minimum.
