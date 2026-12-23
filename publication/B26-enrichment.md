# B26 · Which parents and which second moves?

23 December 2026 · [B25](B25-enrichment.md) · [Local receipts](../../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/enrichment/) · [Replay](../tests/topology_family/b26_enrich.sh)

**The enlarged d10 menu has [2.6405361578 × 10¹²⁸ distinct named trees at 629](A26-B26/b26-enrich-result.tsv), 2.03176 times B25.** Every B25 winner survived. The difference is 1.3409058398 × 10¹²⁸ trees. The reference edge is charged and the 297 tips are named. Children are unordered. This is a constructive count within a supplied menu. The unrestricted 628 question remains open.

* **Sample parents in proportion to their frequency in current winners.** At 8,192 new named splits, this produced 8.12 times the growth of uniform parent sampling. It won the frozen-weight comparison on all four seeds.
* Refreshing the frequencies once helped square-root weighting on three seeds, with little benefit for proportional sampling. The new draws often differed from the old ones, even where the gains were similar.
* In the two-purchase experiment, broad lookahead improved on direct selection by just 0.026%. Most exact ties changed which second offers were available locally. Only six changed a menu at another middle clade.

## What was held fixed?

A [preliminary block](A26-B26/b26-enrich-predraws.tsv) of two million fourth-root probes added 541,269 neutral rights to B25. The starting inventory includes [144,250 dormant rights](A26-B26/b26-enrich-preinventory.tsv). One right licenses one named split in every context where it applies. The common prefix reached 1.4401612514 × 10¹²⁸ winners. We [fixed the protocol](../tests/topology_family/b26_enrich_protocol.txt) after drawing this block and before its native count was available.

The [sampler](../tests/topology_family/b26_enrich_draw.cpp) uses B25 as the physical donor throughout. At a state spanning at least three tips, draw a child product, choose an eligible child to open, draw its product and orient its children. The proposed rotation replaces $((x,y),z)$ by $((x,z),y)$. The middle clade is $m=x\cup z$. Each intact offer carries an actual subtree and exterior, using the [B25 representative convention](B25-enrichment.md). Every sampled source has score 629. Keep only proposals at 629 requiring at least one unpaid split. Two new splits together constitute a double packet.

Let $C_i=I_i O_i$ count winning trees through B25 state $i$, with $I_i$ and $O_i$ the numbers of interiors and exteriors. Let $C$ be the total number of winners. A frozen sampler gives parent $i$ weight

$$
w_i=\max(1,\lfloor 2^{40}(C_i/C)^\alpha\rfloor), \qquad
\alpha\in\{0,1/4,1/2,1\}.
$$

The uniform sampler uses unit weights. At positive exponents we also test one refresh. For a state on span $s$, replace $C_i$ by $\lfloor C_i C'_s/C_s\rfloor$ and $C$ by the new total. The prime denotes the prefix. The span count is the sum of its state counts. This preserves the B25 proportions within each named span up to integer rounding. It isolates a change of frequency on the same physical donor states. New prefix states never become parents in this comparison. The fourth-root approximation in B25 used bit lengths. B26 takes integer roots of the scaled ratios.

Each of four new seeds supplies 500,000 draws per setting. The seven settings in a seed see the same five random quantiles at every probe, even if a product has just one eligible child. Thus 14 million draw attempts produce [seven paired series](A26-B26/b26-enrich-draws.tsv). We sealed the [observed offers and permissions](A26-B26/b26-enrich-holdout.sha256) before constructing the final chart. Their union includes 2,515,984 packets and 2,597,952 distinct new rights. All occur in [winning products](A26-B26/b26-enrich-scope.tsv).

## Parent frequency dominates the opening budget

The [policy replay](../tests/topology_family/b26_enrich_market.cpp) ranks packets by the B25 exposure estimate per unpaid right, with a binary exponent and truncated 52-bit significand. With $l=I_x I_z$ and $u=I_y O_p$ for the physical donor, start at $lu$ and add $l O_m$ for a new lower right and $u I_m$ for a new upper right. Use B25 span totals for the receiver terms, zero when missing. Ties use probe order. At a cap, skip any packet that reuses a purchased right or exceeds the remaining slots. The uncapped test licenses all distinct submitted rights, including those from partially overlapping offers.

The [table](A26-B26/b26-enrich-samplers.tsv) below gives means over the four seeds. Gains are **additional named winners in 10¹²⁶** over the same prefix. The arm IDs match the [individual runs](A26-B26/b26-enrich-counts.tsv).

| Arm | Weight | 1,024 slots | 8,192 slots | 32,768 cap | Uncapped | Mean available rights |
|---|---|---:|---:|---:|---:|---:|
| 0 | Uniform | 0.5114 | 1.0457 | 1.5007 | 1.6999 | 203,864 |
| 1 | Fourth root | 1.1119 | 2.1612 | 3.0052 | 3.4518 | 133,287 |
| 2 | Square root | 2.2097 | 3.8488 | 4.9556 | 5.3475 | 91,127 |
| 3 | Proportional | 5.5449 | 8.4926 | 8.8154 | 8.8203 | 21,137 |
| 4 | Fourth root, refreshed | 1.0570 | 2.1029 | 2.9408 | 3.3859 | 133,859 |
| 5 | Square root, refreshed | 2.4216 | 4.0917 | 5.1985 | 5.5911 | 91,446 |
| 6 | Proportional, refreshed | 5.4694 | 8.4099 | 8.7397 | 8.7437 | 21,282 |

The first two caps filled everywhere. At 32,768, both proportional settings ran out of disjoint packets after 20,951 to 21,415 purchases. The others filled the cap. Across all four seeds the frozen proportional sampler submitted 74,943 eligible offers versus 728,004 under uniform sampling. Counting every appearance of a new right in its own stream, 531 of 85,078 proportional appearances repeated a right and 6,893 of 822,348 uniform appearances did so. Already-owned and uphill probes remain charged in all arms.

At 8,192 slots the refresh changed mean gains by −2.70%, +6.31% and −0.97% in exponent order. In the [uncapped paired intersections](A26-B26/b26-enrich-overlap.tsv) frozen and refreshed proportional sampling shared only 6,946 rights per seed on average, yet they shared 6.6703 × 10¹²⁶ added winners. Frozen sampling alone contributed another 2.1500 × 10¹²⁶ and refreshed sampling alone 2.0734 × 10¹²⁶. Recombination between the two supplied another 0.0282 × 10¹²⁶ beyond their set union.

**Exploratory saturation check.** After seeing the first exhausted proportional stream, we [pooled four half-million blocks](../tests/topology_family/b26_enrich_mix.cpp), one per seed. All [33 portfolios](A26-B26/b26-enrich-mixtures.tsv) fill 32,768 slots. Frozen proportional sampling gained 28.8924 × 10¹²⁶ compared with 14.9916 for square root, 8.6787 for fourth root and 4.1624 for uniform. Rotating all four exponents over the seeds yielded 15.3054 to 15.9274 with fixed weights and 15.5624 to 15.8924 with refreshed weights. These combinations reuse the original observations. They supply a capacity check on this menu, with no additional independent seeds.

## What survives a price tie?

The [Strassen exchange](../../ogi-phylo-results/larch3-strassen-xlii-xliii.QQbBzDMh/family/README.md) found equal gains with different remaining choices on B25. The [B26 implementation](../tests/topology_family/b26_enrich_ties.cpp) tests that distinction on the new offers. At the prefix, project the verified final chart onto the inherited permissions. If $G(a)$ is the number of winners gained by a new split $a$ alone, the gain from lower and upper splits $l,u$ at a middle is

$$
V(l,u)=G(l)+G(u)+H(l,u).
$$

$H$ counts new trees requiring both splits, summing only placements whose physical states agree at the middle. [B25](B25-enrichment.md) gives the inside and exterior formula. With two disjoint packets $(l,u)$ and $(j,v)$ at this same middle, their joint increment is

$$
V(l,u)+V(j,v)+H(l,v)+H(j,u).
$$

A named tree can use at most one lower and one upper right at a fixed middle. Those four terms therefore enumerate disjoint cases. Crossing requires a positive $H$ to witness joint use. The [independent order tests](A26-B26/b26-enrich-lookahead-orders.tsv) also recount representative portfolios in both orders by restricting the entire chart.

From the pooled streams take every distinct intact double. Group by middle and cross lower and upper rights there, excluding intact pairs. The [reverse index](A26-B26/b26-enrich-lookahead-index.tsv) stores 546,202 incidences of 273,101 intact doubles. Of the named rights, 1,575 occur on both sides. All 260,653 cross combinations have a joint realization at 629. Select one highest-gain exact tie between an intact and a crossed pairing per middle, breaking ties by right IDs. There are 22,524 such middles. At 14,591 the tie attains the best immediate price at that middle.

A second intact double is legal if neither of its rights was purchased first. Remove the competing intact lead from both second menus. This is the disjoint-purchase convention. A different controller could buy just the remaining right from an overlapping packet. The index used 90,096 lookups and read 92,660 incidences. All 22,524 ties change the local legal menu. Only six change any intact double's eligibility elsewhere.

### When does a second local purchase repay the search?

Process ties in descending immediate gain. Reserve all rights in each case across all its possible continuations. Skip a case if the reservation intersects an earlier one. This leaves [22,488 cases](A26-B26/b26-enrich-ambiguity.tsv) with no inter-case right collisions. Direct selection takes the intact lead, then the best remaining legal intact double by standalone gain. If no second offer is legal, stop at the lead. Broad lookahead tests both leads and all legal continuations. It changes the lead only on strict improvement. Individual cases are decided independently at the prefix, then the entire selected portfolio is repriced together. The gain includes interactions among cases.

The [comparisons](A26-B26/b26-enrich-lookahead-counts.tsv) use 89,952 new rights each. The charge below measures additional lookahead only. Each inspected continuation costs one disjointness check per lead and, when legal, two cross terms. All arms share the preceding generation, price and index calculations. A direct implementation could omit much of that work. These are replay costs in inspection units, with no conversion to CPU time.

| Trigger | Cases priced | Extra inspections | Changed leads | Gain in 10¹²⁶ |
|---|---:|---:|---:|---:|
| Direct | 0 | 0 | 0 | 4.595154 |
| Reprice only the intact lead's continuations | 22,488 | 120,840 | 0 | 4.595194 |
| A lead right occurs in both roles | 206 | 1,820 | 2 | 4.595159 |
| Different menu sizes or both roles | 21,908 | 190,266 | 21 | 4.595388 |
| Broad | 22,488 | 197,300 | 212 | 4.596337 |
| Equal sizes, different named menus | 587 | 7,126 | 193 | 4.596107 |
| Broad under the same 7,126 ceiling | 927 | 7,124 | 26 | 4.595780 |

The last two rows are an exploratory follow-up to the weak size-difference result. The equal-size trigger recovered **80.6% of the broad improvement over direct** at 3.61% of the extra inspection cost. The capped broad queue visits the highest-priced first moves in order and skips probes that no longer fit. The full improvement was only 0.0257%. Much larger gains in some cases cancel losses elsewhere in the joint portfolios. Relative to direct, broad admitted 5.2673 × 10¹²³ distinct new winners and lost 4.0845 × 10¹²³.

The index is worth sharing across batches only if its maintenance is cheap. Charging one unit per incidence written, lookup and incidence read would cost 728,958 units to build and use it here. That alone exceeds all 197,300 broad continuation inspections under this illustrative tariff. The next practical test should reuse the per-middle lists already needed for crossing and maintain links only for rights occurring at multiple middles.

In 10,671 retained cases the crossed lead left no legal second purchase. The balanced comparison keeps the other 11,817. All 212 lead switches survive, and the equal-size rule again recovers 80.6% of the broad improvement. The trigger deserves a prospective test using a new seed and an independently priced reverse index.

### A change of role at another middle

The [six remote exceptions](A26-B26/b26-enrich-remote.tsv) precede inter-case reservation. In each, a double at another middle remains legal after just one of the tied leads. The [matched fallback test](../tests/topology_family/b26_enrich_remote.py) offers a second choice. From the intact leads of all other cases, take a middle incompatible with the current one and choose the smallest standalone gain strictly exceeding the contested second gain. Incompatible clades overlap without nesting. Buying either right of a packet requires its middle in every tree that uses that right. Consequently no tree can use rights from both packets in this fallback, and their gains add exactly.

The [full recount](../tests/topology_family/b26_enrich_remote.cpp) confirmed both fallback totals and every legal contested path. Recombination lifted the contested gain by 0.038% to 13.0% over its standalone value, enough to reverse the second choice in all six matched cases and switch the lead in five. Across the same [24 new slots](A26-B26/b26-enrich-remote-counts.tsv) the gain rose from 1.80648 to 1.81590 × 10¹²² (+0.521%). These fallbacks were deliberately chosen near a decision boundary. Among all 78,471 incompatible fallback comparisons with a higher standalone gain, just 328 reverse. This is a mechanism test on six contacts. The experiment gives little support for broad cross-middle lookahead.

## What the verification covers

The record uses every neutral right in both stages. This is separate from all equal-capacity comparisons. The native menu has 25,292,491 paid splits, 413,542 accepting states and 25,497,249 products. Independent native reconstruction checked both stages. The final build and replay charged 49,070,604,269 and 49,448,587,290 work units, with reported peaks below 2.49 GB. Three synchronized products compare B25 to the prefix, the prefix to the final family and B25 directly to the final family. Each retained its entire earlier named language. Both emitted trees were rescored independently from the original observations.

All counterfactual counts restrict the same verified score-629 chart. Two portfolios share precisely the winners licensed by their common rights. The sampler replay charges 162 full scans over the chart, including 48 for pairwise intersections and combined permissions. Candidate ranking, reverse indexing, sampling and the native construction are additional work. These experiments compare acquisition and selection, with no end-to-end speed claim.

Run the [driver](../tests/topology_family/b26_enrich.sh) with the Larch3 executable, a new output directory and the results root. This experiment used the unchanged A19 executable. The research checks require C++20 with GMP and Python. To validate the acquired archive against the [source](A26-B26/b26-enrich-sources.sha256) and [output](A26-B26/b26-enrich-pins.tsv) pins, run

~~~sh
bash tests/topology_family/b26_enrich.sh --check \
  ../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/enrichment ../ogi-phylo-results
~~~
