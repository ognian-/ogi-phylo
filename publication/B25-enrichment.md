# B25 · What should a receiver buy next?

23 December 2026 · [B24](B24-enrichment.md) · [Experiment archive](../../ogi-phylo-results/larch3-A25-B25.utnRMJaI/enrichment/)

**The enlarged d10 menu has [1.2996303180 × 10¹²⁸ distinct named trees at 629](A25-B25/b25-enrich-result.tsv), 2.14941 times B24.** An independent intersection retained every B24 tree and counted 6.9498483034 × 10¹²⁷ additions. This is a constructive lower bound on the number of score-629 rooted binary trees on 297 named tips, with unordered children and the reference edge fixed. The unrestricted 628 question remains open.

* Updating exact receiving counts made pooling slightly better than alternating the old and new donor histories. The original approximation favored alternation.
* Sampling parents by a softened measure of winner frequency nearly doubled growth on a clean B24 start. The simpler ranking captured most of this effect.
* Changing the physical responses at the same named offers exposed price errors at sites 57 and 372. We reconstructed and independently scored all 1,040 challenged trees.

## Acquisition and scope

The [sampler](../tests/topology_family/b25_enrich_draw.cpp) uses the final B23 and B24 accepting grammars as donors. The receiver starts with the entire B24 permission inventory, including 144,274 dormant splits. [Reconciliation](A25-B25/b25-enrich-inventory.tsv) checks the original three inputs, all B23 active products and the total of 16,423,888 distinct named splits.

We take six million probes from each of three streams. In streams 0 and 1 we sample a B23 or B24 state uniformly among states spanning at least three tips. Stream 2 continues the B24 random sequence with a different parent distribution. For state $p$, let $h_p$ be the bit length of its inside count times its outside count, and $h$ the bit length of the total B24 count. Give $p$ weight

$$
2^{32-\min(32,\lfloor(h-h_p)/4\rfloor)}.
$$

This coarsens the fourth root of winner frequency, retaining positive weight even for rare states. Products and eligible child orientations are still sampled uniformly within a parent. Probe counts are equal, and the extra work of constructing and looking up the cumulative weights is specific to stream 2.

A probe replaces $((x,y),z)$ by $((x,z),y)$. Fix the first child product recursively below each operand and the first incoming product encountered in descending parent order above $p$, following the [B24 convention](B24-enrichment.md). Every source scores 629. The [registry](../tests/topology_family/b25_enrich_menu.cpp) retains only rotations at 629 requiring at least one new split. A packet is the one or two new named splits of that rotation. A right licenses a named split across all its physical products, including those in other packets.

| [Stream](A25-B25/b25-enrich-workspace.tsv) | Single packets | Double packets | First occurrence of a right |
|---|---:|---:|---:|
| 0 · B23 uniform | 1,747,044 | 200,078 | 1,916,868 |
| 1 · B24 uniform | 2,148,833 | 392,212 | 2,331,936 |
| 2 · B24 tempered | 1,455,120 | 193,936 | 1,480,578 |

The final column depends on stream order. Donors can repeat a packet. [All 5,729,382 distinct new rights](A25-B25/b25-enrich-scope.tsv) occur in at least one winning product. The union covers 22,153,270 paid splits. Native construction examined 26,179,095 joins and emitted 409,605 states with 22,346,256 products. Construction and verification charged 44,300,146,015 and 44,636,717,639 native work units respectively, each with a reported peak of 2.45 GB.

The [protocol](../tests/topology_family/b25_enrich_protocol.txt) and [input manifest](A25-B25/b25-enrich-holdout.sha256) were sealed after sampling and before pricing the union. All policies below replay purchases in that same priced grammar. The clean-start controls and matched partner tests extend the protocol and are exploratory.

## Exact receiving counts

For any set of licensed rights, compute inside counts $I$ and exterior counts $O$ on the union grammar, traversing licensed products only. Keep states with zero current inside count in the exterior calculation. They can receive a new interior. A new named split $a$ gains precisely

$$
G(a)=\sum_{p\to x,z\ {\rm carrying}\ a} O_p I_x I_z.
$$

For two new adjacent splits $a,b$ with middle clade $m$, sum over pairs of compatible physical products $m\to x,z$ and $p\to m,y$ carrying $a$ and $b$. The extra gain is

$$
H(a,b)=\sum O_p I_y I_x I_z.
$$

The products must agree on the **same physical state** at $m$. A named split occurs at most once in a named tree. Every new tree uses $a$ alone, $b$ alone or both, and in the last case the two splits are adjacent. Thus the exact gain is $G(a)+G(b)+H(a,b)$. The [auditor](../tests/topology_family/b25_enrich_audit.cpp) checks these identities by full recount of the largest interaction in each pricing round, then counts every final portfolio by direct DP. Its across-packet remainder counts trees requiring two or more selected packets above the common base.

[On B24](A25-B25/b25-enrich-prices.tsv), 27,171 of 786,226 double packets admitted no new winner through either right individually. Every double had positive interaction. After 400,000 purchases, 27,152 of 703,929 remaining doubles still required both rights. These are counts of donor offers, including repetitions.

## Shared prefix and equal capacity

For the initial approximation write $l=I_x I_z$ and $u=I_y O_p$ using physical donor states. At the middle $m=x\cup z$, sum B24 inside and exterior counts over the states of the named clade to obtain $I_m$ and $O_m$. Rank by $lu$ plus $l O_m$ if the lower split is new and $u I_m$ if the upper split is new. Missing clades contribute zero to those two terms.

The common prefix alternates B23 and B24 uniform donors by that approximation. It buys 300,000 single and 50,000 double packets, for 400,000 rights. It reaches 8.2969584 × 10¹²⁷ winners. Every continuation buys 150,000 singles followed by 25,000 doubles, skipping any packet that touches an earlier purchase. We rank within size using a binary exponent and 52-bit truncated significand, breaking ties in donor order. Alternate queues switch after each successful purchase, starting with B23. Pooling orders the same eligible packets jointly.

| [Tail policy](A25-B25/b25-enrich-counts.tsv) | B23 packets | B24 uniform | B24 tempered | Additional winners in 10¹²⁶ |
|---|---:|---:|---:|---:|
| Initial approximation, pooled | 27,844 | 147,156 | 0 | 2.642964 |
| Initial approximation, alternating | 87,500 | 87,500 | 0 | 2.793266 |
| Exact on B24, pooled | 84,830 | 90,170 | 0 | 2.975097 |
| Exact on B24, alternating | 87,500 | 87,500 | 0 | 2.968748 |
| Refreshed singles only, pooled | 84,935 | 90,065 | 0 | 3.014681 |
| Refreshed singles only, alternating | 87,500 | 87,500 | 0 | 3.008513 |
| Refreshed packets, pooled | 84,944 | 90,056 | 0 | 3.015397 |
| Refreshed packets, alternating | 87,500 | 87,500 | 0 | 3.009218 |
| Refreshed, B23 only | 175,000 | 0 | 0 | 2.424359 |
| Refreshed, B24 uniform only | 0 | 175,000 | 0 | 2.450170 |
| Refreshed, B24 tempered only | 0 | 0 | 175,000 | 24.030334 |
| Refreshed, all streams pooled | 2,508 | 672 | 171,820 | 24.123152 |

The approximation underweighted B23. Pooling lost 5.38% to alternating. Exact pricing on B24 largely restored balance. Refreshing at the prefix [replaced 17,611 of 200,000 rights](A25-B25/b25-enrich-switches.tsv) and lifted the pooled tail another 1.35%. After refreshing, pooling led alternating by just 0.21%. Including $H$ in rank changed only 181 rights and added 0.024% over ranking packets by the sum of singleton increments.

The tempered stream alone gained 7.97 times as much as the two uniform streams pooled. The prefix had already bought many of the best uniform offers. To test that explanation, we repeated the same 200,000-right purchase directly on B24 for each source independently.

| Opening donor | Initial approximation, gain in 10¹²⁶ | Exact B24 ranking, gain in 10¹²⁶ |
|---|---:|---:|
| B23 uniform | 10.807057 | 10.966429 |
| B24 uniform | 11.546917 | 11.583862 |
| B24 tempered | 22.901065 | 22.991501 |

With the same B24 donor, six million probes per stream and equal purchase budgets, tempering yielded **1.985 times the gain** using exact prices and **1.983 times** using the initial approximation. At exact prices the two samplers shared only 21,960 of their 200,000 acquired rights. The large tail advantage therefore includes the effect of consuming uniform offers in the prefix. The improvement on a clean start supports testing the cheap sampling change before building an online equivalent of exact pricing. Within the tempered draw, exact ranking added only 0.395% over the approximation.

Multi-packet effects also concentrate in the tempered proposals. Among all three streams pooled, 2.9250 × 10¹²⁶ additional winners, or 12.13% of tail gain, required more than one tail packet. The corresponding share was 1.77% for uniform pooling. The isolated prices leave that part of the improvement unranked.

## Holding the receiving clade fixed

**Partner choice.** After the prefix and 150,000 pooled uniform singles, recompute the prices once. [Take all three streams](../tests/topology_family/b25_enrich_bundles.hpp) and group the 654,869 remaining distinct neutral double packets by middle. Cross the lower and upper permissions within each group. Exclude every pair already offered together as a neutral double. This permits pairs previously seen only in uphill physical probes. The [1,645,618 other pairings](A25-B25/b25-enrich-bundles.tsv) all have positive $H$, including 33,488 with zero separate gain.

Rank eligible clades by their best intact packet. Retain the first 25,000 for which all four policies can make disjoint purchases within their portfolios. This required visiting 25,107 clades. All four policies pay exactly two rights on every retained clade. The crossed policies choose different partners from the intact donor list.

| Partner rule | Additional winners in 10¹²⁶ |
|---|---:|
| Best intact offer | 1.951462 |
| Crossed, maximize $G(a)+G(b)$ | 1.953970 |
| Crossed, maximize $G(a)+G(b)+H(a,b)$ | 1.954835 |
| Crossed, maximize $H(a,b)$ | 1.848006 |

Accounting for $H$ changed the additive choice at just 19 of 25,000 clades and raised the crossed gain 0.044%. It improved on intact offers 0.173%. Prioritizing $H$ by itself lost 5.46% to the full price.

**Physical state changes.** Separately, we challenged the additive approximation to the *parsimony score* of a crossed tree. For lower responses $L_i$ and upper responses $U_j$, let $P_{ij}$ be their joined score. Given three cells of a two-by-two rectangle, the additive estimate of the fourth assumes that

$$
D=P_{00}+P_{11}-P_{01}-P_{10}=0.
$$

The endpoint costs cancel in $D$. At a single site the contribution is the same signed sum of the four indicators of disjoint Fitch masks. B24 identified sites 57 and 372 as potential exceptions in the 667-site input. They have zero-based indices 26 and 134 among the 312 variable sites.

We repeated the [attainability sweep](../tests/topology_family/b24_cross_witness.cpp) over B24 at those two sites and kept one witness rectangle per eligible active middle. Every named pairing in these rectangles was absent from the intact probes at every observed price. Hold the middle and named endpoint rules fixed between two measurements. First take the literal donor representatives. Then [recover actual B24 subtrees and exteriors](../tests/topology_family/b25_cross_realize.cpp) attaining the specified masks by tracing a single-site DP. This changes physical choices inside the endpoint spans, potentially including their donor history. Assemble all sites together and check each reconstructed 298-leaf tree, including the reference, with scalar Sankoff DP. A rectangle can use two realizations of one named rule. No new right is bought for this test.

| [Challenge](A25-B25/b25-enrich-corrections.tsv) | Rectangles | Held-out entries | Additive errors | Errors using site 57 | Errors using both |
|---|---:|---:|---:|---:|---:|
| Literal representatives, both sites | 260 | 1,040 | 0 | 0 | 0 |
| Realized responses at 57 | 214 | 856 | 856 | 0 | 0 |
| Realized responses at 372 | 46 | 184 | 184 | 184 | 0 |

Each entry in turn is held out using the other three as anchors. At site 57 the additive estimate missed 33 true 629 entries and yielded 33 false 629 predictions. At site 372 using only the site-57 correction yielded 46 false 629 predictions. These exceptions were deliberately selected for mixed response. Their error rates measure a failure mode and cannot estimate its prevalence. Other menus may require additional coordinates.

## Reproduction and limits

Run [the standalone driver](../tests/topology_family/b25_enrich.sh) with a Larch3 executable, a new output directory and the adjacent results repository. It uses the [pinned source files](A25-B25/b25-enrich-sources.sha256), C++20 with GMP and the research Python checks. The experiment used the unchanged local A19 executable. To check the acquired archive without regenerating the chart, run from the repository root

~~~sh
bash tests/topology_family/b25_enrich.sh --check \
  ../ogi-phylo-results/larch3-A25-B25.utnRMJaI/enrichment ../ogi-phylo-results
~~~

The [report checker](../tests/topology_family/b25_enrich_report.py) verifies the observation order, rescored witness, disjoint charging, named portfolio arithmetic, synchronized inclusion and [artifact hashes](A25-B25/b25-enrich-pins.tsv). The raw ledgers include every sampled offer requiring a purchase, charged split IDs, crossed choices, and each physical challenge tree as a postfix sequence. Leaf 0 is the reference, leaves 1 through 297 follow native mask order and a minus sign joins two subtrees.

This is one seeded comparison of licensed menus. Both uniform streams start at the same seed. The tempered block continues the B24 sequence. Every policy shares the complete union acquisition and native replay. Each final recount visits the same 22,346,256 products. Ranking work, candidate visits and standalone proposal costs differ. Exact gains exploit the verified supergrammar and require computing exterior counts at the current base. A prospective optimizer would need an incremental equivalent or a cheaper approximation before claiming a runtime benefit.

The next test should vary the parent frequency exponent across independent seeds, including uniform, fourth-root, square-root and proportional sampling. Refresh the distribution between purchase batches in one arm and freeze it in another. Measure winner growth per submitted split and per native work unit, and track the rate of repeated proposals. The current evidence favors spending the next experiment on how offers are generated.
