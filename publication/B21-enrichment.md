# B21 · What survives an uphill purchase?

22 December 2026 · [B20 baseline](B20-enrichment.md) · [Results and inputs](../../ogi-phylo-results/larch3-A21-B21.zMYXFzug/enrichment/)

**The final union contains 1.2280710561 × 10¹²⁵ trees at 629, 13.53 times the B20 count.** The most effective tested ranking considers both the proposed change and the opportunities above and below its new middle clade. The stronger additions came from physically neutral proposals.

The d10 counts below concern distinct rooted unordered binary trees on 297 named tips, scored with the fixed reference edge. Every reported winning family costs 629. They certify existence inside explicit constructed menus. They imply neither a global minimum of 629 nor completeness.

## One physical draw, four prices

[B20](B20-enrichment.md) found that removing **packages** quoted at 630 would forfeit half the growth. Most of those packages had one individually neutral endpoint. To separate the two effects we assign each endpoint its own purchase ledger, match costs at both ends, and compare the results with purchases of two neutral endpoints.

The [new sampler](../tests/topology_family/b21_enrich.cpp) draws separated rooted rotations from B20's compact accepting grammar. Each compact row may represent several physical Fitch responses. For each untouched subtree take the first production in child-ID order, recursively. For the exterior take the first parent encountered in descending state order, using the same sibling convention. Inside the proposed change reconstruct both selected productions, the unchanged connecting path and each off-path subtree. Hold this literal realization fixed while evaluating the old tree, either rotation alone and both rotations. In particular, replacing a selected subtree with its row's default representative midway through an omission could change the response seen by the other rotation.

The original price was checked on every draw. Of 3,200,000 probes, 3,194,286 gave [legal physical comparisons](A21-B21/b21-prices.tsv). The comparison includes only packages costing exactly (629,629,629) or (629,630,630) for the two endpoints and the pair, ordering the neutral endpoint first. It excludes 48 physically recovered pairs with an uphill individual price but a joint price of 629, along with other price patterns. Both endpoints must purchase at least one new split. Charge only splits absent from **all** three B20 input files. This preserves even the 76,390 B20 purchases absent from its accepting chart.

The first eight ranked mixed offers have [literal four-way controls](../tests/topology_family/b21_enrich_physical.py). All 32 d10 trees were exported, read back and checked with Sankoff. For each case the two new split sets and the two removed sets are disjoint, and the changes in the combined tree equal their exact unions. The first sampled mixed case is also the first ranked mixed offer with a winning realization of both purchases. Its original combined price was 630.

## Matched acquisition

The four arms share one pool and [identical acquisition slots](A21-B21/b21-selection.tsv). Within an arm a new split can be purchased once. Arms may overlap. Each arm buys 2,218 packages with one fresh split at each end, 3,080 with one then two, 611 with two then one, and 1,363 with two at both ends. This gives **7,272 packages and 20,961 fresh splits** apiece, split as 9,246 and 11,715. The minimum available count across arms sets each quota. Construction uses one common final chart. The comparison controls draws and capacity. It makes no equal-runtime claim about sorting or filtering.

For a proposed exchange replacing $((x,y),z)$ at a state $p$, its route exposure is the product of the outside count at $p$ and the three inside counts at $x,y,z$. Ranking uses the largest exposure observed for the same pair of output rules in this draw pool. The first experiment adds the binary exponents and fixed-point leading mantissas as a cheap approximation to log exposure. Ranked policies sort by whether the second exchange had a neutral realization anywhere in the pool, then by the larger and smaller of the two exposures. No prices or counts from the enlarged chart enter this ranking.

| Arm | Physical offer | Order | Additional trees | Complete purchases co-occurring at 629 |
|---|---|---|---:|---:|
| N | Both neutral | First available | 6.92559 × 10¹²² | 7,272 |
| R | Both neutral | Ranked | 1.76359 × 10¹²³ | 7,272 |
| U | Neutral and uphill | First available | 2.03651 × 10¹²² | 19 |
| S | Neutral and uphill | Ranked | 4.01358 × 10¹²² | 21 |

Ranked selection recovered 2.55 times as much growth as first available for neutral pairs and 1.97 times as much for mixed pairs. The counts in the last column require **all** new splits from the same package in a single tree. The [arm ledger](A21-B21/b21-policies.tsv) also counts trees using both endpoint pools without tying them to one package. No individual winning split needed the other pool for activation. The [sample witnesses](A21-B21/b21-examples.tsv) give exact multiplicities for particular packages, including both mixed arms.

The [alternate-realization flag](A21-B21/b21-evidence.tsv) separates two filters. In U, all eight flagged uphill exchanges led to successful joint use. In S, all twelve had their splits individually available, but two still failed the joint test. In each arm eleven unflagged packages succeeded as well. The arms share 2,313 probes, and their outcomes agree on all of them. Counting each probe once gives **10 of 12 flagged packages** with complete joint use versus **14 of 12,219 unflagged**. This rare feature comes from the same proposal pool. Different probes can share a split and the arms select on the feature itself. A future test should freeze the alternate realizations before sampling the next set of proposals.

## What accounts for the record?

The four arms together yield 1.15034878 × 10¹²⁴ trees. To expand further, the exploratory full menu also buys up to 100,000 additional previously observed neutral endpoints in exposure order, with no overlapping fresh split. This separate arm purchased 110,301 splits. The [full chart](A21-B21/b21-counts.tsv) has **3.47310787 × 10¹²⁴** trees compared with 9.07703027 × 10¹²³ in B20. That is a factor of 3.826. The controlled comparison above excludes the larger exploratory purchase.

| Source of growth over B20 | Named trees | Share |
|---|---:|---:|
| Matched bundles only | 2.42646 × 10¹²³ | 9.46% |
| Additional neutral endpoints only | 1.79482 × 10¹²⁴ | 69.96% |
| Both sets required | 5.27943 × 10¹²³ | 20.58% |

Deleting only the uphill endpoints from U and S, retaining any split also purchased neutrally, forfeits 0.356% of the matched growth or **0.121% of full growth**. This changes the interpretation of B20. Most of the value retained by buying uphill packages can come from their neutral halves. This intervention uses a new menu on a different starting family. Its percentages should not be retroactively applied to B20.

## Adapting the next donor

The [second intervention](../tests/topology_family/b21_enrich_wave.cpp) fixes the full menu above. Either keep B20's grammar as donor (F) or sample from the newly accepted full grammar (A). All eligibility checks and purchases are against the same full B21 menu, including losing splits. Both donors use the same generator seed and 1,800,000 draws among internal states with at least three tips. Only physically neutral single rotations qualify. Each donor has three orderings applied to its own identical draw stream. Each ordering buys [32,768 single-split and 32,768 two-split rotations](A21-B21/b21-wave-selection.tsv), exactly 98,304 new splits per arm.

0. Take the first disjoint offers.
1. Rank by the exact integer exposure $LU$, where $L=I(x)I(z)$ and $U=O(p)I(y)$ for the proposed middle span $m=x\cup z$.
2. Start from $LU$. When the lower split is new, add $L\sum_{q\text{ at }m}O(q)$. When the upper split is new, add $U\sum_{q\text{ at }m} I(q)$. Break ties by $LU$.

The third ordering looks for another route above or below the newly created junction. It intentionally ignores state compatibility and can double-count routes. These values rank offers only. The physical price and exact post-acquisition tree counts remain separate.

The [complete counts](A21-B21/b21-wave-counts.tsv) include one-at-a-time omissions of each of the six policies. Each entry below is a **gain over full**, measured in 10¹²⁴ named trees.

| Order | Frozen donor | Refreshed donor | Gain from refreshing |
|---|---:|---:|---:|
| First available | 0.268320 | 0.272605 | 1.60% |
| Local exposure | 2.380073 | 2.458014 | 3.27% |
| Include the receiving span | 3.290031 | 3.473144 | 5.57% |

Including exposure at the receiving span increases the gain over local ranking by **38.23% with frozen history and 41.30% after refreshing**. The refreshed version added 12.74 times as many trees as the first available ordering at the same acquisition capacity. The two receiving-span policies together recover 87.41% of the growth achieved by all six policies. Their pooling is an extra budget. When all other offers are available, removing F2 costs 1.41459 × 10¹²⁴ trees and removing A2 costs 1.48606 × 10¹²⁴.

The [donor decomposition](A21-B21/b21-wave-bins.tsv) assigns the entire gain to disjoint sets. Shared means either donor's three policies suffice, even when the particular candidate paths differ. Joint means a winning tree needs at least one exclusively licensed split from each donor.

| Source of growth over full | Named trees | Share |
|---|---:|---:|
| Either donor suffices | 8.53301 × 10¹²³ | 9.69% |
| Only frozen suffices | 2.79451 × 10¹²⁴ | 31.73% |
| Only refreshed suffices | 2.96433 × 10¹²⁴ | 33.66% |
| Joint | 2.19546 × 10¹²⁴ | 24.93% |

This is one seeded comparison. Refreshing changes both the reachable state population and the assignment of the random draws. To isolate ordering from availability in the next experiment, retain both proposal streams, score each menu with frozen and refreshed outside lists where the span exists, and expose an explicit absence indicator elsewhere. Reserve an equal number of purchase slots for cross-history combinations. Score on subsequent independent draws. Keep both histories until the marginal value of the older one is measured.

## Verification and replay

Every sub-menu used for an omission contains the previous 629 family. Every such sub-menu lies in the enlarged menu whose verified optimum remains 629. Therefore the exact winners of a sub-menu are precisely the trees of the enlarged accepting chart that use no unavailable named splits. This equality would not follow across a strict price change.

The [independent auditor](../tests/topology_family/b21_enrich_audit.cpp) synchronizes the previous and enlarged grammars by matching named child partitions. It checks [the full intersection](A21-B21/b21-product.tsv) and [the adaptive intersection](A21-B21/b21-wave-product.tsv) against the full previous cardinality. Each named split in the larger grammar receives the set of policies which purchased it. Any one purchaser licenses it. For each omission, remove unlicensed products, recount in topological order, then trace from the accepting root before testing whole packages in the retained language. Missing endpoints, conflicting split obligations and successful co-occurrence are separate outcomes. No package query exhausted its search limit.

The [physical checks](../tests/topology_family/b21_enrich_report.py) recover the listed new splits in sample trees and independently price both native and reconstructed trees. The wave attribution distinguishes trees admitted by both donors from those requiring contributions by one or both of them. A named split bought on both sides imposes no donor requirement. For exclusively licensed splits, OR their donor requirements with both child tags. Each complete tree contributes to exactly one bin. This gives another check on both pooled omission counts.

| Native chart | Named splits | Products evaluated | Retained states | Retained products | Work | Peak bytes |
|---|---:|---:|---:|---:|---:|---:|
| [Full](A21-B21/b21-full-meters.tsv) | 4,662,657 | 5,445,654 | 315,461 | 4,668,010 | 11,999,679,721 | 863,505,125 |
| [Wave](A21-B21/b21-wave-meters.tsv) | 5,068,933 | 5,966,515 | 324,271 | 5,097,621 | 13,008,550,991 | 876,161,285 |

Both charts replayed natively. Every previously accepted tree survived both enlargements. The 406,276 additional named splits in the wave are the union of the six matched arms. Counts and witness checks use the same named leaf order as B20 throughout.

A separate [five-prefix incremental solve](A21-B21/b21-test-cuts.tsv) reordered and regrouped all the purchases. It checked A19 third, B20 plus the uphill endpoints of S alone, B20 plus both endpoints of S, full plus A2, then the final wave. All five counts matched their independently predicted values. Both the final accepting chart and the physical witness were byte-identical to the cold wave solve. The sequence used 27,751,857,544 work units and 2,536,012,277 peak bytes.

The [driver](../tests/topology_family/b21_enrich.sh) takes the normal Larch3 executable, a new output directory and the results root. The research checks require Python with assertions and C++20 with GMP. The Larch3 executable needs no new dependency. It produces and replays one compact chart per stage. Work and peak bytes describe those native commands. They exclude proposal generation, policy sorting and research audits. The campaign was executed in stages on a thermally throttled shared host.

```bash
tests/topology_family/b21_enrich.sh /absolute/path/to/larch3 NEW_DIR "$HOME/github/ogi-phylo-results"
cmp NEW_DIR/full-pins.tsv publication/A21-B21/b21-full-pins.tsv
cmp NEW_DIR/wave-pins.tsv publication/A21-B21/b21-wave-pins.tsv
cmp NEW_DIR/test-pins.tsv publication/A21-B21/b21-test-pins.tsv
```
