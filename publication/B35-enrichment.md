# B35 · How much credit to give a double offer

24 December 2026 · [B34](B34-enrichment.md) · [Plan](A34-B34.md) · [Local receipts](../../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/enrichment/) · [Driver](../tests/topology_family/b35_enrich.sh)

**Nine credits for finding two new permissions on either draw won all four panels.** At the same acquisition allowance, its pooled gain beat one credit on both draws by **18.0852%**, three by **12.4373%** and six by **4.9912%**. The increase came from buying more distinct permissions. The gain per purchased permission fell. A separate reply test found a tied lead where following the effect on another clade gave 14.65 times the gain at the same four-permission cost.

The combined d10 grammar grew **12.4186%** at score 629. The [exact counts](A35-B35/b35-enrich-result.tsv) rose from 2.38214984910 × 10¹²⁹ to 2.67798044367 × 10¹²⁹ named trees. A synchronized intersection matched all 416,104 old states. The two differences contain zero lost trees and 2.95830594567 × 10¹²⁸ added trees. This counts all winning trees over the purchased named splits. Global optimality and completeness beyond this menu remain open.

## Pricing the same two purchases

[B34](B34-enrichment.md) tested a three-credit reward only on the first purchase. Here both purchases earn the same choices of reward. Each history samples candidate rotations from B34 and keeps offers with score 629. A right licenses an unordered split of a named clade. Each rotation needs two splits, either of which B34 might already own. We keep every offered right outside B34. A right's first appearance in the current history can increase the future sampling weight of its parent.

The [protocol](../tests/topology_family/b35_enrich_protocol.txt) and [controls](../tests/topology_family/b35_enrich_control.txt) fixed four new seed pairs and the prices before sampling. The first 16 histories use four bonuses on each of four first seeds. We [froze their grants](A35-B35/b35-enrich-frozen.tsv) before starting 16 independent second histories. After [sealing all 32](A35-B35/b35-enrich-holdout.sha256) we built the combined grammar and priced the 16 pairings on each panel. The sampler sees neither the other histories' grants nor the B35 counts.

The [sampler](../tests/topology_family/b35_enrich_draw.cpp) gives zero credits if both rights are familiar, one if just one is new, and **1, 3, 6 or 9 credits** if both are new. Every credit carries the B34 exposure weight of the offer. With starting parent weight $w$, weighted reward $c$ and pulls $n$, the next weight is $\max(1,\lfloor 20w(2+c)/(40+n)\rfloor)$. We [update the weights](A35-B35/b35-enrich-waves.tsv) every 50,000 attempts. Within each seed the arms consume the same five random words per attempt through the shortest run. All offers within the first 50,000 attempts agree, including the physical donor and the required splits. The [four credit totals](A35-B35/b35-enrich-credits.tsv) show how each rule would score the realized offers. Only the assigned rule affects sampling.

We allowed [22 million work units](A35-B35/b35-enrich-work.tsv) per history and **44 million per pair**. Charges include parent distribution rebuilds and searches, random words, joins, permission checks, offers, unpaid slots and first rights. The sampler reserves the due rebuild and 38 units before each attempt. Unused allowances ranged from 4 to 37 units. Donor preparation, diagnostics, shared construction and audits are separate.

| Purchase and reward | Attempts | Offers with a new right | Of which two new | Rights summed across panels | Work |
|---|---:|---:|---:|---:|---:|
| First 1 | 2,129,374 | 334,486 | 12,754 | 347,240 | 87,999,952 |
| First 3 | 2,127,156 | 352,615 | 15,072 | 367,687 | 87,999,912 |
| First 6 | 2,124,029 | 377,439 | 18,400 | 395,839 | 87,999,881 |
| First 9 | 2,121,286 | 400,576 | 21,703 | 422,279 | 87,999,899 |
| Second 1 | 2,129,181 | 335,991 | 12,724 | 348,715 | 87,999,922 |
| Second 3 | 2,126,874 | 354,340 | 15,207 | 369,547 | 87,999,927 |
| Second 6 | 2,123,663 | 379,949 | 18,996 | 398,945 | 87,999,922 |
| Second 9 | 2,121,049 | 402,948 | 22,019 | 424,967 | 87,999,931 |

## Results on fresh d10 panels

All gains in the tables below count added score-629 named trees above B34 in units of 10¹²⁶. The pooled row recounts the union of each strategy's grants over all four panels. The first four columns use one grant per panel and the last four use two.

| Panel | First 1 | First 3 | First 6 | First 9 | 1/1 | 3/3 | 6/6 | 9/9 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 12.3029 | 12.9203 | 14.0604 | 14.4619 | 24.8109 | 26.2032 | 28.1670 | 29.4319 |
| 1 | 12.4925 | 13.1366 | 13.8525 | 14.7669 | 24.9928 | 26.0826 | 27.7864 | 29.4010 |
| 2 | 12.4835 | 13.0910 | 14.0455 | 14.9739 | 24.8563 | 26.1187 | 27.9065 | 29.4850 |
| 3 | 12.2179 | 12.9107 | 13.9389 | 14.6886 | 24.4974 | 25.7634 | 27.8845 | 29.2068 |
| Pooled | 49.1301 | 51.7087 | 55.4139 | 58.3397 | 97.7938 | 102.7062 | 109.9902 | 115.4800 |

Changing the first bonus from 1 to 9 increased the pooled gain by 18.7454%. The corresponding increase on the independent second seeds alone was 18.1213%. After paying nine credits on the first purchase, the second purchase added 48.4523, 50.8861, 54.5415 and 57.1403 at successive bonuses.

Here are all 16 pooled choices. Within a panel each row uses exactly the same first history across columns, and each column uses exactly the same second history down the rows. Increasing either bonus while keeping the other fixed improved every panel. Switching just one side of 9/9 to the lowest reward reduced gain by 7.6235% for 1/9 and 7.5234% for 9/1.

| First reward | Second 1 | Second 3 | Second 6 | Second 9 |
|---|---:|---:|---:|---:|
| 1 | 97.7938 | 100.2824 | 103.8952 | 106.6765 |
| 3 | 100.2719 | 102.7062 | 106.4437 | 109.1012 |
| 6 | 103.8929 | 106.2975 | 109.9902 | 112.6965 |
| 9 | 106.7920 | 109.2258 | 112.8812 | 115.4800 |

At 500,000 attempts per history, the respective gains of 1/1, 3/3, 6/6 and 9/9 were 89.7912, 94.2587, 100.9023 and 106.0967. Again every increase in either reward helped on each panel. The gap between 9/9 and 1/1 was 18.1593%.

## Returns on work and permissions

The pooled 9/9 purchase acquired 21.5754% more rights than 1/1. Its gain per right was 2.8708% lower. This ratio averages over the recombined menu and need not equal any individual permission's marginal gain.

The next table expresses gain per distinct right in units of 10¹²⁰ and gain per work unit in units of 10¹¹⁷. One forward scan costs 37,185,837 units, one per product in the common chart. A final price adds one scan after pooling. Running prices add one scan after each history, four on the first seeds alone and eight on both sets. These are counts of operations under equal weights. Measuring [incremental update time](B35-replies.md) requires a separate experiment.

| Strategy | Distinct new rights | Gain per right | Acquisition only | With final price | With running prices |
|---|---:|---:|---:|---:|---:|
| First 1 | 344,962 | 142.422 | 558.297 | 392.457 | 207.525 |
| First 3 | 365,280 | 141.559 | 587.599 | 413.055 | 218.417 |
| First 6 | 393,212 | 140.926 | 629.704 | 442.653 | 234.067 |
| First 9 | 419,371 | 139.112 | 662.952 | 466.025 | 246.426 |
| 1/1 | 685,661 | 142.627 | 555.647 | 458.726 | 206.540 |
| 3/3 | 726,261 | 141.418 | 583.558 | 481.769 | 216.915 |
| 6/6 | 782,458 | 140.570 | 624.945 | 515.936 | 232.298 |
| 1/9 | 760,441 | 140.282 | 606.117 | 500.392 | 225.300 |
| 9/1 | 759,332 | 140.639 | 606.774 | 500.934 | 225.544 |
| 9/9 | 833,595 | 138.533 | 656.137 | 541.688 | 243.893 |

In all four panels, 9/9 had the highest total gain per work unit among the 16 pairs under every charging rule, both at equal allowance and at equal attempts. Going from a single first purchase to both changes the answer. At bonus nine, one final scan gives the pair the higher rate. Paying for a recount after each history gives the first purchase alone the higher rate.

The [action ledger](A35-B35/b35-enrich-actions.tsv) prices the incremental [count](A35-B35/b35-enrich-counts.tsv) for each purchase. In zero-based panel $i$ and bonus position $j$, the first stream is $4i+j$ and the second is $16+4i+j$. Stages 0 and 5 buy a first or second history in isolation. Stage 1 adds a second history to the first. Stages 6, 7 and 2 pool those three types across successive panels starting from panel zero. The tens and units digits of a pair ID identify the first and second bonuses.

In the [rate table](A35-B35/b35-enrich-samplers.tsv), `panel` is one panel, `paired` sums separate gains and costs across four panels, and `pooled` counts the menu union once. The `both` rows measure gain above B34. The `marginal` rows measure the gain above the first purchase, charging only the continuation. A `tail` row treats the [common first block](A35-B35/b35-enrich-prefix.tsv) as sunk. The `matched` rows cut histories at [500,000 attempts](A35-B35/b35-enrich-control.tsv). The [exact comparisons](A35-B35/b35-enrich-effects.tsv) subtract rates before rounding.

The gain from the continuation alone need not increase with a stronger first purchase. Across the four paid panels we compared 3 against 1, 6 against 3, 9 against 6 and 9 against 1 on the first purchase while holding each of the four continuations fixed. The continuation added fewer rights in 56 of 64 comparisons and less volume in 53. In the pooled transition from 1/9 to 9/9 the same continuation added 1,255 fewer rights and 0.4061 fewer units of gain. The larger first purchase still more than compensated.

## Overlap and diversity

A tree accepted by both grant menus uses only shared permissions. Counting their intersection therefore measures duplicate volume. Trees accepted by the union of permissions but by neither separate menu measure [recombination](A35-B35/b35-enrich-cross.tsv). In each row, subtract duplicate gain from the second purchase's isolated gain and add recombination to obtain its marginal gain.

| Pair | Shared rights | First alone | Second alone | Duplicate gain | Recombination | Added by second |
|---|---:|---:|---:|---:|---:|---:|
| 1/1 | 5,744 | 49.1301 | 49.5099 | 1.5270 | 0.6809 | 48.6637 |
| 3/3 | 6,177 | 51.7087 | 51.9512 | 1.6903 | 0.7366 | 50.9975 |
| 6/6 | 6,947 | 55.4139 | 55.7008 | 1.9420 | 0.8175 | 54.5763 |
| 9/9 | 7,784 | 58.3397 | 58.4817 | 2.2165 | 0.8752 | 57.1403 |

The [decomposition](A35-B35/b35-enrich-decomposition.tsv) from 1/1 to 9/9 gives 9.2096 more units on the first purchase and 8.9718 more on the second in isolation. Duplication increased by 0.6895 and recombination by 0.1943. The net increase was 17.6862.

We also [added another pair](A35-B35/b35-enrich-diversity.tsv) to an existing 9/9 purchase. Here the two pairs reuse the same seeds, including their common initial blocks. “Pair only” counts winners from the lower-bonus pair that 9/9 alone misses. Recombination again counts additional winners requiring both menus. The last column reverses the order of purchase.

| Pair | Shared rights | Added rights | Duplicate gain | Pair only | Recombination | Added after 9/9 | 9/9 added last |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1/1 | 284,766 | 400,895 | 34.9203 | 62.8735 | 1.5155 | 64.3890 | 82.0752 |
| 3/3 | 301,958 | 424,303 | 36.8252 | 65.8810 | 1.5329 | 67.4138 | 80.1877 |
| 6/6 | 359,592 | 422,866 | 43.7215 | 66.2687 | 1.3837 | 67.6524 | 73.1422 |

The 3/3 addition bought 1,437 more rights than 6/6, yet 6/6 gave 0.2386 more units of gain. The lower-bonus purchases have useful exclusive volume, even with the same random words. The [removal test](A35-B35/b35-enrich-removed.tsv) measures their contribution after buying the full union. Removing the four first histories at each bonus cost 25.2618, 25.7990, 29.4183 and 34.1692 units. Removing the four second histories instead cost 26.1916, 26.4222, 29.7432 and 34.2603. A winner can be lost under multiple removals.

The [block diagnostics](A35-B35/b35-enrich-saturation.tsv) track how soon histories rediscover rights. Across all histories, 7,522 of 3,082,741 right occurrences outside B34 had already appeared within their own history, or 0.2440%. For the second purchase, we also counted locally fresh rights that the first history on the same panel and bonus had already bought. The largest combined repeat fraction in any continuation block was 79 of 7,171 occurrences, or 1.102%. We reached no point at which these repeats dominated. The denominator excludes B34 rights and this diagnostic does not count overlap across different panels or bonuses.

## A tied lead can change a distant purchase

The [reply control](A35-B35/b35-enrich-lookahead-index.tsv) found 123,053 distinct doubles and 13,279 selected ties. Among 6,714 disjoint cases with legal replies on both leads, repricing all 20,087 alternatives improved 224 choices. [Repricing the 244 positive bounds](A35-B35/b35-enrich-lookahead-counts.tsv) reproduced every exhaustive choice. At the same 26,856 permissions, [net gain](A35-B35/b35-enrich-returns.tsv) above B34 rose 0.13215% relative to direct selection.

Each [selected middle](A35-B35/b35-enrich-support.tsv) has one accepting state. Across 26,801 priced paths, 54 needed three state comparisons instead of two. The [extra placements](A35-B35/b35-reply-placements.tsv) occur above the middle. Every upper bound was tight.

[Trial 13236](A35-B35/b35-enrich-remote.tsv) is the [only selected tie](A35-B35/b35-enrich-ambiguity.tsv) where another middle's menu changes. All three native pairs are present among the paid offers. The two tied leads exchange which of two disjoint continuations is legal.

| Lead | Allowed continuation | Blocked continuation | Shared permission causing the block |
|---|---|---|---:|
| Intact (608053, 608054) | Local (404286, 404287) | Remote (926140, 608054) | 608054 |
| Crossed (608053, 404287) | Remote (926140, 608054) | Local (404286, 404287) | 404287 |

Permission 608054 is an upper split in both offers. The lower splits refine opposite children of that upper split. A test for permissions occurring in both roles misses the conflict. Keeping an index of all offers using a permission catches it. The 6,714-case comparison requires a local continuation on both leads and therefore excludes this case.

The [independent reader](A35-B35/b35-reply-remote.tsv) follows both continuations from the same tied gain of 1.79508 × 10¹²⁰. Adding the local offer raises the total gain to 3.18914 × 10¹²⁰. Starting with the crossed lead and adding the remote offer raises it to 4.67234 × 10¹²¹. That is **14.65 times the gain at four paid permissions**. This comparison concerns one tied lead and two specified continuations. None of these prices entered acquisition.

## Independent checks

The [17,002,612 attempts](A35-B35/b35-enrich-draws.tsv) yielded 13,130,173 neutral rotations. Of these, 10,185,374 required only B34 permissions. A [dense replay](../tests/topology_family/b35_enrich_previous.cpp) uses the B27 probe with a separate novelty set and credit vector. It looks up each permission again before assigning the bonus. The [eight outputs](A35-B35/b35-enrich-replay.tsv) agreed byte for byte, including physical donors, offers, permission IDs and work. The [checker](../tests/topology_family/b35_enrich_report.py) reconstructs the named permissions and [parent credits](A35-B35/b35-enrich-snapshots.tsv) at each block boundary.

The [physical audit](A35-B35/b35-enrich-audit.tsv) checks 2,806,857 single and 137,942 double offers against the B34 chart. Only 412 of the 2,944,799 offers use a middle clade missing from the B34 live chart. The audit verifies source arcs, old and rotated scores, required splits, donor multiplicities and exposure estimates. The [literal witnesses](A35-B35/b35-enrich-anchors.tsv) reconstruct the first single and first double offer after 50,000 attempts in each history.

The [B34 inventory](A35-B35/b35-enrich-inventory.tsv) held 34,881,786 active and 144,246 dormant permissions. The 16 first histories added 988,259 distinct permissions. The 16 continuations brought the combined increase to 1,944,917. An independent pass removes each [packed permission](A35-B35/b35-enrich-packing.tsv) once from the expected set and checks that no rights remain.

The [478 forward scans](A35-B35/b35-enrich-prices.tsv) cover both boundary counts, 168 paid purchases, 168 matched controls, 14 common prefixes, 112 intersections, eight removals and three further intersections and unions. The [literal control](../tests/topology_family/b35_enrich_literal.py) compares purchases, fixed controls, prefixes, crosses, removals and [diversity](A35-B35/b35-enrich-literal-diversity.tsv) with exhaustive enumeration on 10,395 seven-tip trees inside a fixed exterior.

The native repricer used 36,970,949 permissions, 297 named tips, unordered children and the charged reference edge. The [chart](A35-B35/b35-enrich-scope.tsv) contains 416,406 live states and 37,185,837 products after 42,395,266 joins. Buying a right enables every matching physical placement. There are 1,946,147 such placements for the 1,944,917 new permissions. Construction consumed 56,326,455,231 work units. Native verification consumed 56,857,483,100 work units. The peak native accounting was 4,637,245,133 bytes in each pass. The witness independently rescored 629.

The [incidence audit](A35-B35/b35-enrich-incidence.tsv) partitions the increase across all 32 histories. Exactly one new right accounts for 95.827% of the added trees. Exactly two rights matching an offered double account for 0.024%. Other combinations account for 4.149%. Of 223,943 rights seen only in doubles, [223,296 help even in isolation](A35-B35/b35-enrich-standalone.tsv). Trees using just one such permission and no other new rights account for 11.722% of the increase. A double offer can therefore be useful without both rights appearing in the same tree. This audit covers the full set of grants and leaves individual offers' causal contributions open.

## Next test

Nine is the top of the tested range. A fresh experiment should compare nine with larger bonuses on both purchases and measure where the extra rights cease to offset lower gain per right. For an additional purchase after 9/9, compare an independent fresh pair at the same bonus with lower bonuses on those same fresh seeds. Retain the shared-seed controls to isolate the effect of reusing random words. In reply pricing, follow all offered pairs sharing a permission before discarding a lead that has no local continuation.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b35_enrich.sh --check \
    "$data/larch3-A35-B35.uaa3dHT0/enrichment" "$data"
bash tests/topology_family/b35_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command takes a fresh output directory under an existing parent. It uses C++20 with GMP, the campaign binary, gzip and Python for research checks. It reruns both samplers, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The uncompressed packed input and dense replay are temporary. The archive retains the compressed input and both replay digests.

The read-only check verifies [sources](A35-B35/b35-enrich-sources.sha256), [deterministic receipts](A35-B35/b35-enrich-pins.tsv), uncompressed menu hash, replay digests against the primary files, pairings, charges, purchases, witnesses and price identities. Regenerating the second set of sampler files, chart and full forward counts requires a fresh run.
