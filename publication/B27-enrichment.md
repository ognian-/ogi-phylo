# B27 · How many winners does the next rotation buy?

23 December 2026 · [B26](B26-enrichment.md) · [Local receipts](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/enrichment/) · [Replay](../tests/topology_family/b27_enrich.sh)

**The enlarged d10 menu has [1.1461699773 × 10¹²⁹ named trees at 629](A27-B27/b27-enrich-result.tsv), 4.34067 times B26.** Its synchronized named intersection with B26 retained every previous winner. The increase is 8.8211636152 × 10¹²⁸. The native verifier rebuilt the menu, and the emitted tree independently rescored 629.

* Weighting parents by recent productive rotations yielded 6.56 times the proportional control's increase at 8,192 new splits. It won all four paired seeds.
* A product bound recovered every choice of exhaustive local two-offer lookahead with 67.9 times fewer additional path quotes. The important qualification is that every eligible middle has a single accepting state. This yields an exact scalar calculation. Testing ambiguous interfaces remains open.

## Counting the union

The d10 run starts with [25,292,491 paid named splits](A27-B27/b27-enrich-inventory.tsv) including 144,247 dormant splits. It adds 2,663,196 named splits. Each split licenses every physical realization of that named partition. The native run takes the union of the B26 restricted grammar, dormant inventory and these proposals, discards the old scores and counts, and rebuilds the chart against the original observations. The [full menu](A27-B27/b27-enrich-result.tsv) has 414,752 accepting states and 28,162,919 products. The score is 629 on 297 named tips, rooted with the reference edge charged. Children are unordered. This is a count within one grammar. The unrestricted 628 question remains open.

The [sampler](../tests/topology_family/b27_enrich_draw.cpp) uses B26 states throughout. Its literal interior is the first child product in state-ID order, applied recursively. Its exterior follows the first incoming product at each highest-numbered parent. Each probe checks the physical score of $((x,y),z)$ and of its rotation $((x,z),y)$ in that exterior. Submit only rotations at 629 that require a new named split. Each offer buys one or both splits, the lower one on $m=x\cup z$ and the upper one on the original parent. Keep the donor state IDs with every submitted offer. The verifier reconstructs each named change from those IDs and independently rescores the first single and double from each stream [as literal trees](A27-B27/b27-enrich-anchors.tsv).

## Finding new permissions

We [fixed the acquisition protocol](../tests/topology_family/b27_enrich_protocol.txt) before drawing, and [sealed the menus](A27-B27/b27-enrich-holdout.sha256) before the new chart. Four fresh seeds each give the same five random quantiles per attempt to each sampler. These choose a parent state $p$ spanning at least three tips, one of its child products, an eligible child to open, a product under it, and an orientation. The last four choices use uniform sampling. For state $p$ let $I_p$ and $O_p$ count the B26 interiors and exteriors, with $C$ total winners. The four weight laws are as follows.

| ID | Name | Weight on the parent |
|---|---|---|
| 0 | P · proportional control | $w=\max(1,\lfloor 2^{40}I_p O_p/C\rfloor)$ |
| 1 | N · novelty | $\max(1,\lfloor 20w(2+g)/(40+n)\rfloor)$ |
| 2 | Y · yield | Same as N with exposure-weighted successes |
| 3 | F · branching | $w\min(64,\lfloor\sqrt{d_p}\rfloor)$, where $d_p$ counts oriented tripods |

Update N and Y every 50,000 attempts. At this parent, $n$ counts all attempts so far. The success counter $g$ advances only when an attempted rotation scores 629 and reveals at least one right unseen in this stream. Under N increment by one. Under Y increment by $2^{\min(6,\max(0,23-b))}$, where $b$ is the bit length of $C$ minus the bit length of the exposure below. A stream always starts from scratch. No update reads the new chart.

The exposure estimator follows B26. Write $L=I_xI_z$, $U=I_yO_p$. Start with $LU$, add $L O_m$ when the lower split is new and $U I_m$ when the upper is new. Use B26 sums across the named middle span $m$, or zero if it is absent. Rank by this estimate per new split with a 52-bit truncated significand, breaking ties by probe order. At 8,192 slots skip any packet that reuses a purchased split or exceeds the remaining budget. The uncapped arm takes all submitted rights, including partially overlapping offers. All choices face the same B26 inventory.

We also [enumerate the leading donor masses](A27-B27/b27-enrich-heap.tsv) in T. A row fixes the outside product and which child to open. Within it the mass $O_p I_z I_x I_y$ decreases with $I_x I_y$. Retain the best million row heads and lazily order the needed child lists. This yields a million distinct physical tripods up to the orientation of $x,y$ in descending compressed mass. Test both orientations. This ordering adds a pass over 25,497,249 products, 49,816,985 row heads and sorts 1,260,116 child products. Only 3,212 new rights survive these two million rotations. T cannot fill 8,192 slots. Two extra three-million-draw streams F and Y contribute to the union and are evaluated separately.

## Yield per attempt and per portfolio reprice

Each [paired run](A27-B27/b27-enrich-counts.tsv) uses 500,000 attempts and one exact forward recount per slot budget. The table gives the [four-seed mean](A27-B27/b27-enrich-samplers.tsv) increase over B26. The means describe independent counterfactuals. A winner may occur in multiple runs. Different sorting work and parent updates are extra.

| Sampler | Mean available splits | 8,192 per attempt in 10¹²⁰ | 8,192 per reprice in 10¹²⁶ | Uncapped per attempt in 10¹²⁰ | Uncapped per reprice in 10¹²⁶ |
|---|---:|---:|---:|---:|---:|
| P | 19,804 | 16.455 | 8.228 | 17.163 | 8.581 |
| N | 129,762 | 84.861 | 42.431 | 166.617 | 83.308 |
| Y | 230,203 | 107.918 | 53.959 | 324.487 | 162.243 |
| F | 78,210 | 47.911 | 23.955 | 65.217 | 32.608 |

Y's uncapped increase is **18.91 times proportional**. Y also wins every 8,192-slot comparison against N. The difference between Y and N narrows considerably when pooling the four seeds at fixed capacity. At two million proposals their gains are 60.983 and 57.743 × 10¹²⁶. Repeatedly drawing whole streams from fresh priors has diminishing returns at this capacity.

At two million attempts per policy, [pooled Y and P](A27-B27/b27-enrich-overlap.tsv) have 24.709 × 10¹²⁶ new winners in common without the cap. Y alone adds another 369.217, P alone 7.566. Combining the rights unlocks a further 6.872 through recombination. Under the 8,192 cap P still finds 11.136 × 10¹²⁶ winners that Y omits. Keep the two streams separate when measuring coverage.

The heap gives an instructive reversal. Uncapped T finds 21.131 × 10¹²⁶ extra winners against proportional's 32.275. In an exploratory [follow-up at the 3,212 available slots](A27-B27/b27-enrich-short.tsv), T beats P's 16.541. F, N and Y still lead with 27.039, 32.682 and 33.857. All five have the same two million rotation attempts and one portfolio reprice. The heap prepass remains substantial.

## Choosing the complementary second offer

The [second protocol](../tests/topology_family/b27_enrich_pricing.txt) was set after drawing and before the new chart was available. Reuse the B26 [reverse index](A27-B27/b27-enrich-lookahead-index.tsv). Each distinct observed double $(l,u)$ supplies two incidences, indexed by named split and role. Group by middle $m$. Pair any observed lower with any observed upper there. For such a crossing, require a positive count of trees using both. Select one highest-price exact tie between an intact and an unobserved crossed pairing per middle. When tied choose the first by split IDs. In decreasing price order, reserve every right in each case, skipping a case if its rights conflict with a prior reservation. Keep cases that admit a second purchase after either lead. This ensures every policy buys exactly four new splits per case at the same middles.

A legal second offer is an intact double at that middle sharing neither purchased right. Exclude the competing intact lead from both menus. This disjointness rule defines the purchase budget. Separately, a tree realizing a pair of permissions must have matching physical states. Neither test implies the other. The index detects menu changes by the symmetric difference of incident offers, including changes at other middles. We measure those remote changes without purchasing a remote continuation.

The [price calculation](../tests/topology_family/b27_enrich_ties.cpp) uses B26 counts projected onto the verified chart. Write $G(l)$ for the increase when buying a single split and $H(l,u)$ for the number needing both splits together. The gain is $V(l,u)=G(l)+G(u)+H(l,u)$. At a fixed middle each named tree uses at most one lower and one upper split. Hence for disjoint offers $(l,u)$ and $(j,v)$ the exact four-split gain is

$$
V(l,u)+V(j,v)+H(l,v)+H(j,u).
$$

For a lower right $l$ sum $I_x I_z$ over its placements at each middle state $s$, giving $L_l(s)$. For an upper right $u$ sum $O_p I_y$ over placements using that middle state, giving $U_u(s)$. The compatibility price is a dot product. Its bound is the product of two marginal sums.

$$
H(l,u)=\sum_s L_l(s)U_u(s)
\le \left(\sum_s L_l(s)\right)\left(\sum_t U_u(t)\right).
$$

Direct picks the intact lead and the highest standalone legal second offer. Price this default once per case. Rank challengers by the four-split bound minus this exact incumbent. A nonpositive difference rules out a strict improvement, even when the middle is absent from B26. A positive difference only earns a place in the pricing queue. Exact prices decide replacements. Break best ties by earlier path order, retaining the incumbent on equality.

Broad order follows decreasing tied price, intact before crossed, then decreasing standalone second price. The B26 equal-size trigger tests cases where the two second menus differ in membership but agree in size. Charge one extra reprice for both mixed terms along one legal challenger path. Compare the three schedules at the number of such paths in the trigger stratum and at the number of positive bounds. The [state comparisons](A27-B27/b27-enrich-lookahead-counts.tsv) account for unequal costs inside one reprice. All schedules share proposal collection, first-move pricing, menu enumeration and default prices. Bound ranking also needs marginal sums. The implementation deliberately recomputes mixed terms. A cache could reuse interactions seen during the initial tie search. These are comparison budgets, with no end-to-end speed claim.

All local choices use the same starting counts. Recount each full portfolio together, then price the intersection of its rights with direct. This separates genuinely new winners, losses and net changes. The best isolated choices can interact across different middles. Excluding nonpositive challengers preserves the exhaustive local rule and does not prove a global portfolio optimum.

## Exact choices at a single-state interface

Of [482,756 distinct intact doubles](A27-B27/b27-enrich-lookahead-index.tsv), the two incidence lists identify 570 rights used in both roles. Each of 1,140,313 crossed pairings has a joint realization. The 41,815 tied middles leave [32,746 eligible cases](A27-B27/b27-enrich-ambiguity.tsv) after reservation and balancing. Of these, 32,745 change their local legal menu, just two change a remote one, and 3,362 pass the B26 equal-size trigger. All policies buy 130,984 named splits.

Direct adds 1.1121697608 × 10¹²⁸ winners. The [ledger](A27-B27/b27-enrich-returns.tsv) gives gross additions beyond direct and displaced direct winners. Columns below show net growth above direct and the per-reprice return.

| Schedule | Extra path quotes | Cases improved | Net in 10¹²³ | Net per extra quote in 10¹²⁰ |
|---|---:|---:|---:|---:|
| Broad | 4,174 | 13 | 4.192 | 1.004 |
| Equal-size first | 4,174 | 92 | 23.520 | 5.635 |
| Bound | 4,174 | 2,154 | 138.352 | 33.146 |
| Broad | 33,056 | 93 | 32.841 | 0.993 |
| Equal-size first | 33,056 | 666 | 44.695 | 1.352 |
| Bound | 33,056 | 2,154 | 138.352 | 4.185 |
| Exhaustive | 283,365 | 2,154 | 138.352 | 0.488 |

The positive-bound schedule gains 0.94802 × 10¹²⁶ winners and displaces 0.80966 × 10¹²⁶. Its net improvement over direct is **0.1244%**. It compares 8,417 pairs of physical placements after building 352,664 marginal masses from 352,962 placements. Exhaustive pricing compares 568,072 pairs. All schedules also have default prices and a starting menu. The [independent four-right check](A27-B27/b27-enrich-lookahead-orders.tsv) restricts the whole chart for the first changed case, checking the two leads, their respective seconds and their combined purchases.

The bound was tight on **every one of 316,111 paths**, including defaults. The [support audit](A27-B27/b27-enrich-support.tsv) found exactly one accepting state on each eligible middle. Both tied middles with two states failed the eligibility test. On a single-state middle the two marginal sums multiply to the exact interaction, so in production one could compute this price directly and omit even the positive confirmation quotes. On a multi-state middle retain the upper bound and request the exact dot product for positive candidates. A future test should deliberately include such interfaces and measure how often collisions between incompatible states make the bound loose.

## Work and replay

Native build and verification charged 70,057,862,661 and 70,470,572,192 work units, peaking below 2.52 GB each. The [sampler replay](A27-B27/b27-enrich-prices.tsv) took 61 forward scans including endpoints and overlaps. The exploratory short-cap follow-up added 12. The second-move audit additionally uses the initial forward and reverse pass, 16 full portfolio and overlap recounts and six single-case checks.

There is a separate opportunity to reduce menu ingestion work. The native parser inserts each named split in sorted order. The [experimental packer](../tests/topology_family/b27_enrich_pack.cpp) coalesces the union by parent and emits child IDs in reverse order. The [degree ledger](A27-B27/b27-enrich-packing.tsv) predicts 27,477,832 list inspections at descending order versus 7,834,411,338 at ascending order. These are counts for the two idealized input orders. The verified run uses the three original menu files, and we did not benchmark end-to-end parsing of the packed alternative. Its count fields are placeholders for ingestion only.

## Reproduction

The [driver](../tests/topology_family/b27_enrich.sh) takes the Larch3 executable, a fresh output directory and the results root. This run used the unchanged A19 executable, C++20 with GMP and Python for the research checks. The [source](A27-B27/b27-enrich-sources.sha256) and [output](A27-B27/b27-enrich-pins.tsv) pins support read-only archive validation.

~~~sh
bash tests/topology_family/b27_enrich.sh --check \
  ../ogi-phylo-results/larch3-A27-B27.vrbzyRru/enrichment ../ogi-phylo-results
~~~
