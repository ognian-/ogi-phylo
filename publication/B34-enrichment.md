# B34 · When to reward both new permissions

24 December 2026 · [B33](B33-enrichment.md) · [Plan](A33-B33.md) · [Local receipts](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/enrichment/) · [Driver](../tests/topology_family/b34_enrich.sh)

**Reward both rights from the first draw.** On all four d10 panels, awarding two credits when both offered rights were new beat awarding one. Awarding three beat two. The strongest tested pair paid three on the first draw and two on the second. Its pooled gain was **4.3874% above paying one on both draws**. We tested the three-credit rule only on the first draw.

The combined d10 grammar grew **8.8869%** at score 629. The [exact counts](A34-B34/b34-enrich-result.tsv) rose from 2.18772810691 × 10¹²⁹ to 2.38214984910 × 10¹²⁹ named trees. A synchronized intersection matched all 415,975 old states. The two differences contain zero lost trees and 1.94421742194 × 10¹²⁸ added trees. The count covers the unrestricted recombination of these purchased named splits. Global optimality and completeness beyond this menu remain open.

## Test the first purchase

[B33](B33-enrichment.md) showed that paying for both new permissions in a neutral offer improved the second draw after a one-credit start. Filtering out first purchases reduced the gain in the two-credit arm. This leaves two questions. Does the same bonus work on the first purchase? What happens when we increase it again?

We [registered](../tests/topology_family/b34_enrich_protocol.txt) four new panels and [fixed the controls](../tests/topology_family/b34_enrich_control.txt) on B33 before acquiring any new grants. Each panel has one seed for a first purchase and another seed for an independent second purchase. Both use physical B33 donors. Neither uses B34 prices. Within each seed, all arms share five random words per attempt through the shortest run. Each history has its own credits and set of previously offered rights. We [froze the first menus](A34-B34/b34-enrich-frozen.tsv) before acquiring the continuations and [sealed all grants](A34-B34/b34-enrich-holdout.sha256) before scoring.

The [sampler](../tests/topology_family/b34_enrich_draw.cpp) classifies each offer by the number of rights appearing for the first time in that history. Each right is an unordered split of a named clade. Every new permission is retained. The reward changes how likely we are to revisit the parent.

| Arm | No new right | One new right | Two new rights | Where used |
|---|---:|---:|---:|---|
| 1 · Y | 0 | 1 | 1 | Both draws |
| 2 · R | 0 | 1 | 2 | Both draws |
| 3 · X | 0 | 1 | 3 | First draw |

As in B33, each credit gets the same per-offer exposure bonus. With initial parent mass $w$, cumulative weighted reward $c$ and total pulls $n$, the next mass is $\max(1,\lfloor20w(2+c)/(40+n)\rfloor)$. The [block updates](A34-B34/b34-enrich-waves.tsv) occur every 50,000 attempts. Offers through that point coincide within each seed. The [credits](A34-B34/b34-enrich-credits.tsv) show how all three rules would reward the offers actually encountered. Only the assigned rule affects sampling.

We keep the unfiltered [B33 charges](A34-B34/b34-enrich-work.tsv), including the parent distribution rebuild and searches, random words, joins, permission checks, offers, unpaid slots and first rights. Each history has 22 million acquisition units. It reserves the due rebuild plus 38 units before each draw. The unused allowance ranged from 11 to 37 units. A pair receives **44 million units**. Donor preparation, diagnostic snapshots, shared construction and audits are separate.

| Four panels | Attempts | Offers with a new right | Offers with two new rights | Distinct rights summed across panels | Work |
|---|---:|---:|---:|---:|---:|
| First Y | 2,132,768 | 355,957 | 14,180 | 370,137 | 87,999,882 |
| First R | 2,131,337 | 366,379 | 15,437 | 381,816 | 87,999,919 |
| First X | 2,129,969 | 376,964 | 17,249 | 394,213 | 87,999,909 |
| Second Y | 2,132,926 | 355,698 | 13,850 | 369,548 | 87,999,901 |
| Second R | 2,131,423 | 366,974 | 15,275 | 382,249 | 87,999,888 |

## First and paired gains

All entries below measure added score-629 named trees above B33 in units of 10¹²⁶. A pair such as YR uses the same second R grant as RR and XR in its panel. The pooled row recounts the union of each strategy's grants over four panels. The first three columns use one grant per panel. The remaining columns use two.

| Panel | Y | R | X | YY | YR | RY | RR | XY | XR |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 13.4801 | 13.9016 | **14.4150** | 26.9409 | 27.4229 | 27.3715 | 27.8253 | 27.8475 | **28.3523** |
| 1 | 13.3871 | 13.8255 | **14.4409** | 27.1706 | 27.2198 | 27.6138 | 27.6538 | 28.2075 | **28.2834** |
| 2 | 13.3588 | 13.9257 | **14.1655** | 26.9086 | 27.1963 | 27.4980 | 27.7846 | 27.7220 | **28.0187** |
| 3 | 13.7240 | 13.9799 | **14.5133** | 27.1650 | 27.7048 | 27.4263 | 27.9579 | 27.9450 | **28.4846** |
| Pooled | 53.5657 | 55.1901 | **57.0130** | 106.6444 | 107.9978 | 108.1964 | 109.5572 | 109.9338 | **111.3234** |

The pooled R first grant gained **3.0325%** over Y, then X gained a further **3.3030%** over R. With the same R continuation, RR gained **1.4439%** over YR and XR gained **1.6120%** over RR. Changing the continuation from Y to R increased the second purchase's own marginal gain by 2.5498%, 2.5673% and 2.6258% after Y, R and X respectively.

At [500,000 attempts per history](A34-B34/b34-enrich-control.tsv), the first grants added 49.0144, 50.5251 and 52.2317 units respectively. YR, RR and XR added 98.8726, 100.3409 and 101.9912. Holding either continuation fixed, the same first-arm ranking held on every panel at both endpoints. XR was largest among all six paired strategies in every panel at both endpoints.

## How much does recounting cost?

The [rates](A34-B34/b34-enrich-samplers.tsv) charge one unit per product in each forward scan of the same 35,239,690-product chart. Acquisition alone excludes scans. A final price adds one scan after pooling the purchases. A running price adds one scan after each history, including each first draw. These are counts of operations under equal weights. The timing of an incremental price update needs a separate measurement.

For these [pooled acquisitions](A34-B34/b34-enrich-samplers.tsv), the three rate columns are in units of 10¹¹⁷ added winners per work unit. A running price takes four scans for the first histories alone and eight for both purchases.

| Strategy | Distinct new rights | Acquisition only | With final price | With running prices |
|---|---:|---:|---:|---:|
| Y | 367,444 | 608.702 | 434.647 | 233.954 |
| R | 378,952 | 627.161 | 447.828 | 241.048 |
| X | 391,173 | 647.876 | 462.619 | 249.010 |
| YY | 727,098 | 605.935 | 504.851 | 232.890 |
| YR | 739,533 | 613.625 | 511.258 | 235.846 |
| RY | 738,465 | 614.753 | 512.198 | 236.279 |
| RR | 750,889 | 622.485 | 518.640 | 239.251 |
| XY | 750,571 | 624.624 | 520.422 | 240.073 |
| XR | 762,938 | 632.520 | 527.001 | 243.108 |

X and XR still lead their respective purchase sizes in every column. The choice of when to recount matters when comparing across budgets. XR has the higher rate if we price once at the end. X alone has the higher rate with a recount after each history.

At equal attempts, one close comparison reverses when we price the work. On panel 1 at 500,000 attempts per history, RR bought 25.26570 units of gain and RY bought 25.26419. RR also spent 10,387 more acquisition units, leaving its acquisition rate at 616.206 versus 616.325 for RY. The reversal persists with one or two scans. XR remained the highest-rate pair on that panel.

The [action ledger](A34-B34/b34-enrich-actions.tsv) records the changes in the [exact count](A34-B34/b34-enrich-counts.tsv) after each purchase. In the first twelve streams, panel $i$ has first grants $3i$, $3i+1$ and $3i+2$. Second grants are $12+2i$ and $13+2i$. Stage 0 shows first grants, 5 second grants in isolation and 1 their six paired menus. The corresponding pooled stages are 6, 7 and 2, with panel zero as the start of each cumulative sequence. Paired arm IDs encode the first rule in the tens place and the second in the units place.

In the rates table, `panel` denotes a single experiment, `paired` sums those four separate gains and `pooled` counts the menu union once. The `both` rows charge both histories and measure the full gain above B33. The `marginal` rows charge just the continuation and measure gain above the first purchase. The `tail` suffix treats the [common first block](A34-B34/b34-enrich-prefix.tsv) as sunk. The `matched` control cuts each included history at 500,000 attempts. The [exact effects](A34-B34/b34-enrich-effects.tsv) compare rates by subtraction before any rounding.

## Where the difference comes from

**More distinct rights account for most of the first-draw gain.** Y, R and X bought 367,444, 378,952 and 391,173 new rights respectively after pooling. Dividing the gain by the number of rights gives 145.779, 145.639 and 145.749 in units of 10¹²⁰ winners per right. These are averages on recombined menus. A single right's own marginal can differ substantially.

The [intersection audit](A34-B34/b34-enrich-cross.tsv) measures how much the continuation adds. A tree accepted by both grant menus uses only their shared permissions. Counting the shared menu therefore gives the exact duplicate volume. Trees in the combined menu outside either single-grant language measure recombination. For an R continuation the gains in 10¹²⁶ units were as follows.

| First arm | First gain | R alone | Duplicated gain | Recombined gain | Added by R |
|---|---:|---:|---:|---:|---:|
| Y | 53.56572 | 55.47887 | 1.94756 | 0.90082 | 54.43213 |
| R | 55.19009 | 55.47887 | 2.03292 | 0.92120 | 54.36715 |
| X | 57.01302 | 55.47887 | 2.11161 | 0.94308 | 54.31034 |

Changing Y to R on the first draw added 1.62438 units, duplicated 0.08536 more with the continuation and gained 0.02039 more from recombination. This leaves [1.55940 net additional units](A34-B34/b34-enrich-decomposition.tsv). Changing R to X instead added 1.82293 on the first draw and 1.76612 net.

The [removal test](A34-B34/b34-enrich-removed.tsv) also shows why the one-credit arm still merits study. In the full union, removing the four Y starts cost 26.691 units, compared with 24.286 for the R starts and 29.200 for the X starts. The controls deliberately share random words. Removal measures the unique contribution in this particular mixture, and losses across removals may overlap.

**Next experiment.** Try X on both draws. On fresh paired seeds, compare the three-credit rule with a fixed set of stronger bonuses for double offers. Track the number of distinct rights, volume per acquired right, total gain and time to the point where duplicating rights dominates. Include a lower-bonus arm to measure how much it still contributes when combined with a high-bonus purchase. The four current panels support testing a larger bonus. They cannot establish its best value.

## Independent checks

The [10,658,423 attempts](A34-B34/b34-enrich-draws.tsv) yielded 8,233,313 neutral rotations. Of these, 6,407,001 already had both rights. A [second implementation](../tests/topology_family/b34_enrich_previous.cpp) replays the B27 offers with its own separate novelty set and dense credit vector. It looks up each offered permission again for reward assignment. All [eight files](A34-B34/b34-enrich-replay.tsv) agreed byte for byte, including physical donors, offers, permission IDs and work charges. The [checker](../tests/topology_family/b34_enrich_report.py) reconstructs the named permissions, shared physical offers and [cumulative parent credits](A34-B34/b34-enrich-snapshots.tsv) at every block boundary.

The [physical audit](A34-B34/b34-enrich-audit.tsv) checks 1,749,783 single and 76,529 double offers against the B33 chart. It verifies source arcs, old and rotated scores, required splits, donor multiplicities and exposure estimates. The [literal witnesses](A34-B34/b34-enrich-anchors.tsv) reconstruct the first single and first double offer after 50,000 attempts in each history.

The [B33 inventory](A34-B34/b34-enrich-inventory.tsv) held 33,642,724 active and 144,246 dormant permissions. The twelve first histories added 716,538 distinct permissions. Adding the eight continuations brought the combined increase to 1,239,062. An independent pass removes each [packed permission](A34-B34/b34-enrich-packing.tsv) once from the expected set and checks that no rights remain.

The native repricer used 35,026,032 permissions, 297 named tips, unordered children and the charged reference edge. The [chart](A34-B34/b34-enrich-scope.tsv) contains 416,104 live states and 35,239,690 products after 40,296,839 joins. Buying a right enables every matching physical placement. There are 1,239,953 such placements for the 1,239,062 new permissions. Construction consumed 53,499,047,989 work units. The native verifier consumed 54,004,493,647 work units. Peak native accounting was 4,638,760,013 bytes in each pass. The witness independently rescored 629.

The [217 forward scans](A34-B34/b34-enrich-prices.tsv) cover both boundary counts, 77 paid purchases, 77 matched-attempt counts, 14 common prefixes, 42 intersections and 5 removals. The [literal control](../tests/topology_family/b34_enrich_literal.py) checks the [purchases](A34-B34/b34-enrich-literal-counts.tsv), [fixed controls](A34-B34/b34-enrich-literal-control.tsv), [prefixes](A34-B34/b34-enrich-literal-prefix.tsv), [crosses](A34-B34/b34-enrich-literal-cross.tsv) and [removals](A34-B34/b34-enrich-literal-removed.tsv) against exhaustive enumeration on 10,395 seven-tip trees inside a fixed exterior.

The [incidence audit](A34-B34/b34-enrich-incidence.tsv) partitions the increase across all twenty histories. Exactly one new right accounts for 96.881% of the added trees. Exactly two new rights matching a single offered double account for only 0.021%. Other combinations account for 3.098%. Of 127,445 rights seen only in pairs, [127,175 also help in isolation](A34-B34/b34-enrich-standalone.tsv). Trees requiring just one such permission and no other new rights account for 10.929% of the full increase. These measurements show how rewarding double offers can help even when relatively few trees require both their rights together. They describe the full set of grants and do not assign causality to individual offers.

The [reply control](A34-B34/b34-enrich-lookahead-index.tsv) identified 67,894 distinct doubles and 4,546 selected ties. Among 1,572 disjoint cases with legal replies on both leads, repricing all 3,875 alternatives improved 44 choices. [Repricing the 46 positive bounds](A34-B34/b34-enrich-lookahead-counts.tsv) reproduced every exhaustive choice. At the same 6,288 permissions, [net gain](A34-B34/b34-enrich-returns.tsv) above B33 rose 0.0742% relative to direct selection. Every [selected tie](A34-B34/b34-enrich-support.tsv) had one accepting middle state and no remote change. These controls leave more complex replies untested. None of these prices entered acquisition.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b34_enrich.sh --check \
    "$data/larch3-A34-B34.5CDG4dw9/enrichment" "$data"
bash tests/topology_family/b34_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command requires an existing parent directory and a fresh output directory. It uses C++20 with GMP, the campaign binary and Python for research checks. It reruns both samplers, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The read-only check validates the [sources](A34-B34/b34-enrich-sources.sha256), [deterministic receipts](A34-B34/b34-enrich-pins.tsv), pairings, charges, purchases, witnesses and price identities. Regenerating the chart and its full forward counts requires a rebuild.
