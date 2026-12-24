# B33 · Why does the second draw improve?

24 December 2026 · [B32](B32-enrichment.md) · [Plan](A32-B32.md) · [Local receipts](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/enrichment/) · [Driver](../tests/topology_family/b33_enrich.sh)

**Paying for both new permissions explains the advantage on these draws.** The unfiltered two-credit continuation won on each of four first menus. It gained 3.878% over the one-credit continuation after pooling.

The expanded d10 grammar has **9.7623% more score-629 named trees** than B32. The [exact count](A33-B33/b33-enrich-result.tsv) rose from $1.99315078196 \times 10^{129}$ to $2.18772810691 \times 10^{129}$. A synchronized intersection matched all 415,859 old states. The two differences contain zero lost trees and $1.94577324951 \times 10^{128}$ added trees. Counts apply to the recombination closure of the purchased named splits. Global optimality and completeness beyond this menu remain open.

## Cross two changes in the reward rule

[B32](B32-enrichment.md) found that Y followed by C beat Y followed by another Y on all four first menus. Nearly all of C's advantage was already visible when its second grants were priced by themselves. B33 separates two possible explanations. One is paying for both new permissions in a double offer. The other is withholding payment for permissions already present on the first menu.

We [fixed the protocol](../tests/topology_family/b33_enrich_protocol.txt) on B32 and [sealed the draws](A33-B33/b33-enrich-holdout.sha256) before scoring the union. Four new adaptive Y histories supply four separate [first menus](A33-B33/b33-enrich-frozen.tsv). Their union has 389,087 new permissions. In each panel we use one fresh second seed four times, with the same five random words per attempt through the shortest run. All proposals use physical donors in B32.

Let $t$ be the number of rights appearing for the first time in this history on the current offer. Let $m$ count those also absent from the panel's own first menu. Both lie between zero and two. The [sampler](../tests/topology_family/b33_enrich_draw.cpp) weights each credit by the same B32 exposure bonus.

| Arm | First-menu filter | Maximum credits | Credits on this offer |
|---|---|---:|---|
| 1 · Y | Off | 1 | $\min(t,1)$ |
| 2 · R | Off | 2 | $t$ |
| 3 · F | On | 1 | $\min(m,1)$ |
| 0 · C | On | 2 | $m$ |

Filtering affects rewards only. Every offered right is retained, and each history starts with fresh pulls and credits. The first 50,000 proposals coincide within each panel. The subsequent parent updates use each history's cumulative credits and pulls. A parent of original mass $w$ receives updated mass $\max(1,\lfloor 20w(2+\text{credit})/(40+\text{pulls})\rfloor)$. The [audit](../tests/topology_family/b33_enrich_report.py) verifies the common offers down to the physical donors, computes [all four credit totals](A33-B33/b33-enrich-credits.tsv) on the realized offers, and checks every nonzero [parent credit](A33-B33/b33-enrich-snapshots.tsv) at every block boundary.

## Equal paid work

Each history receives 22 million acquisition units. Every pair thus has **44 million units** with the same first history on all arms. We use [B32's ordinary charges](A33-B33/b33-enrich-work.tsv) for attempts, random words, joins, distribution builds and writes, search comparisons, permission checks, offers, unpaid slots and first rights. F and C reuse the first history's set and pay one membership check per distinct second right. They reserve 40 units before each draw, plus a table rebuild when due. Y and R reserve 38 plus the rebuild. The unused allowance ranged from 6 to 35 units per history.

| Four panels | Attempts | Distinct rights summed across panels | Extra membership checks | Acquisition units |
|---|---:|---:|---:|---:|
| First Y | 2,124,082 | 392,384 | 0 | 87,999,919 |
| Second Y | 2,124,029 | 392,036 | 0 | 87,999,900 |
| Second R | 2,122,418 | 406,591 | 0 | 87,999,923 |
| Second F | 2,112,294 | 389,003 | 389,003 | 87,999,922 |
| Second C | 2,110,681 | 400,139 | 400,139 | 87,999,912 |

These are explicit work counts with equal weights. We report the cost of a full forward recount separately. Building the shared chart, writing diagnostic snapshots and running the independent checks are outside the acquisition budgets.

## Which second draw wins?

Gains in this table are in $10^{126}$ named winners. The first column measures gain above B32. Each continuation measures additional gain above the same first history. The last row unions all four first histories and all continuations of a given kind before recounting.

| Panel | First Y | Y | R | F | C |
|---|---:|---:|---:|---:|---:|
| 0 | 14.968 | 14.496 | **15.247** | 14.498 | 14.826 |
| 1 | 14.861 | 14.970 | **15.381** | 14.682 | 15.175 |
| 2 | 14.863 | 14.846 | **15.366** | 14.832 | 15.343 |
| 3 | 15.065 | 14.877 | **15.465** | 14.882 | 15.096 |
| Pooled | 59.206 | 57.645 | **59.880** | 57.428 | 58.873 |

The [pooled comparisons](A33-B33/b33-enrich-samplers.tsv) also favor R if we include first-history work and one final scan. Units of gain are again $10^{126}$. Rates are in $10^{117}$ winners per unit of work. The last two columns include a 33,999,737-product scan in the bill.

| Second arm | Net rights after pooling | Gain from both draws | Second rate | Second rate with scan | Both rate with scan |
|---|---:|---:|---:|---:|---:|
| Y | 380,099 | 116.850 | 655.055 | 472.500 | 556.431 |
| R | **394,340** | **119.086** | **680.459** | **490.824** | **567.077** |
| F | 377,146 | 116.634 | 652.596 | 470.726 | 555.401 |
| C | 388,207 | 118.079 | 669.016 | 482.570 | 562.282 |

The [paired comparisons](A33-B33/b33-enrich-paired.tsv) use four starting points. The `double` rows charge both histories and start at B32. The `second` rows treat the first purchase as sunk. The `matched` rows end each second stream at 500,000 attempts. The `tail` rows start from the common 50,000-attempt grant, charging any first-block filtering to the continuation. [Aggregate comparisons](A33-B33/b33-enrich-samplers.tsv) sum gains from four separate panels and charge four final scans in `paired`. The `pooled` rows recount their union once. Scans cost one unit per live product on the same chart for all arms.

The [action ledger](A33-B33/b33-enrich-actions.tsv) aligns purchases with [before and after counts](A33-B33/b33-enrich-counts.tsv). Stages 0 and 6 are individual and cumulative first histories. Stages 1 and 2 add the corresponding second histories. Stages 3 and 4 use only the shared first block of the second history. Stages 5 and 7 measure how much the second grants would add to B32 alone. These last rows price the grants diagnostically. Generating F or C still needs the first menu. Panel zero serves as the first cumulative entry for each sequence.

## Which change matters?

The two-credit arm won all four panels at either filter setting. Each [comparison at 500,000 attempts](A33-B33/b33-enrich-control.tsv) gave the same sign. The [pooled effects](A33-B33/b33-enrich-effects.tsv) below use the gain from the second history. Percent changes use the subtracted arm's gain as denominator. The interaction is the difference of the two credit effects, $(C-F)-(R-Y)$.

| Change | Equal budgets, $10^{126}$ | Change | Equal attempts, $10^{126}$ | Change |
|---|---:|---:|---:|---:|
| Two credits, filter off · R − Y | +2.23560 | +3.878% | +2.03828 | +3.835% |
| Two credits, filter on · C − F | +1.44492 | +2.516% | +1.36281 | +2.556% |
| Filter with one credit · F − Y | −0.21637 | −0.375% | +0.17112 | +0.322% |
| Filter with two credits · C − R | −1.00705 | −1.682% | −0.50435 | −0.914% |
| Interaction | −0.79068 | | −0.67548 | |

R encountered 17,716 offers granting two internally new rights, compared with 15,441 for Y. They represent only 4.56% and 4.10% of internally novel offers. Filtering had few duplicates to avoid. R repeated 2,324 of its own panel's first rights across the four runs, C repeated 2,261, Y repeated 2,229 and F repeated 2,259. Each is below 0.6% of the second grants. Charging for checks left C with 11,737 fewer attempts than R and F with 11,735 fewer than Y. At equal attempts the effect of filtering changed sign with one credit, and stayed negative with two in the pooled comparison. The adaptive paths also diverge, so a change of endpoint alone cannot assign an exact causal share to the lookup charges.

The [intersection counts](A33-B33/b33-enrich-cross.tsv) explain [the components](A33-B33/b33-enrich-decomposition.tsv) of R's $2.23560 \times 10^{126}$ advantage over Y. R bought 2.31963 more units on its own, duplicated 0.11760 more units of the first menu's winners, and unlocked 0.03357 more through recombination. This explains why the two-credit sampler can do better even when it repeats more first purchases. The original [C versus Y comparison](A33-B33/b33-enrich-overlap.tsv) still favored C in all four panels, by 2.131% pooled.

The [removal test](A33-B33/b33-enrich-removed.tsv) prices each arm's contribution in the presence of the other three. Removing all R continuations costs 124,750 distinct permissions and 23.517 units of gain. Removing C costs 22.673 units, Y 21.448 and F 21.120. These losses overlap whenever a tree requires permissions unique to multiple arms.

**Next experiment.** On fresh paired seeds, compare R on both draws against Y followed by R. Since R uses no first-menu information, one can also cross each R start with the same second histories at the same paid work. Include an arm with an extra bonus when an offer grants two new rights to test how the returns change with the bonus. Measure first-purchase gains and the final recombined count. The current four panels all began from Y and do not establish which initial history is best.

## Independent checks

The [prespecified replay](../tests/topology_family/b33_enrich_control.txt) uses a [separate credit implementation](../tests/topology_family/b33_enrich_previous.cpp). It looks up each offer's named permissions again after sampling, searches sorted first-menu IDs, and maintains its own distinct marginal set and full credit vector. It uses the funded sampler's stopping rule. All [eight receipts](A33-B33/b33-enrich-replay.tsv) agreed byte for byte, including physical donors, grant identities, offers, block counts and work charges.

The [10,593,504 attempts](A33-B33/b33-enrich-draws.tsv) yielded 8,219,846 neutral rotations. Of these, 6,316,189 already had both permissions. An [independent pass](../tests/topology_family/b33_enrich_validate.cpp) checks all 1,821,276 single and 82,381 double offers. It reconstructs the source arcs, old and rotated scores, required named splits, donor multiplicities and exposure estimates. The [literal witnesses](A33-B33/b33-enrich-anchors.tsv) additionally reconstruct the first single and first double after attempt 50,000 in each of the twenty histories.

We retained [32,456,085 active and 144,246 dormant B32 permissions](A33-B33/b33-enrich-inventory.tsv), then added 1,186,639 distinct named splits. An independent pass removed each [packed permission](A33-B33/b33-enrich-packing.tsv) once from the expected set and checked the result was empty. Native repricing and verification used all 33,786,970 splits with the original observations on 297 named tips, unordered children and the charged reference edge. The native witness independently rescored 629.

The native chart has 415,975 live states and 33,999,737 live products after 38,922,789 joins. It consumed 51,697,095,739 build units. Verification consumed 52,186,186,304 work units. Peak native accounting was 4,638,735,245 bytes in each pass. The [chart](A33-B33/b33-enrich-scope.tsv) has 1,187,557 placements of the new rights. Buying a right enables every matching physical placement.

The [146 forward scans](A33-B33/b33-enrich-prices.tsv) cover both boundary counts, 70 purchases, seven C–Y intersections, seven C–Y unions, 28 matched-attempt counts, 28 first-versus-second intersections and four removals. A winner in both portfolios must use only shared permissions. The [literal control](../tests/topology_family/b33_enrich_literal.py) tested these calculations against exhaustive enumeration on seven variable tips with a fixed exterior. All 70 counts, [seven overlap decompositions](A33-B33/b33-enrich-literal.tsv), 28 matched counts, [28 pickup comparisons](A33-B33/b33-enrich-literal-cross.tsv) and [four removals](A33-B33/b33-enrich-literal-removed.tsv) agreed. Of the 10,395 named trees in the complete control, 6,930 belong to the combined C–Y menu.

**Why reward a double when few trees need that pair?** The [incidence audit](A33-B33/b33-enrich-incidence.tsv) partitions the new winners across the whole run. Exactly one new right suffices for 96.526% of them. Exactly two new rights matching one offered double account for only 0.021%. Other combinations account for 3.453%. Of 1,186,639 new rights, 1,059,076 appeared alone on a rotation. Of the 127,563 seen only in pairs, [127,299 also add trees by themselves](A33-B33/b33-enrich-standalone.tsv). Only 264 need a companion to help. Trees needing exactly one of those pair-only rights and no other new rights account for 11.293% of the full increase. These counts are consistent with doubles supplying useful independent rights. They do not measure each offer's effect on future draws. The endpoint checker also verified both single purchases and the joint purchase of the strongest offered interaction by direct recount.

The [reply index](A33-B33/b33-enrich-lookahead-index.tsv) contains 67,892 distinct doubles and 4,652 selected ties. Among 1,604 disjoint cases with legal replies on both leads, repricing all 4,019 alternatives improved 48 choices. [Repricing the 52 positive bounds](A33-B33/b33-enrich-lookahead-counts.tsv) reproduced every exhaustive choice. At the same 6,416 permissions, [net gain](A33-B33/b33-enrich-returns.tsv) above B32 rose 0.1196% relative to direct selection. This is a separate control on offers in the complete run. None of these prices entered acquisition.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b33_enrich.sh --check \
    "$data/larch3-A33-B33.E0k2xWC6/enrichment" "$data"
bash tests/topology_family/b33_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command requires an existing parent directory and a fresh output directory. It uses C++20 with GMP, the campaign binary and Python for research checks. It reruns both samplers, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The read-only check validates the [sources](A33-B33/b33-enrich-sources.sha256), [deterministic receipts](A33-B33/b33-enrich-pins.tsv), pairings, charges, purchases, witnesses and price identities. Regenerating the chart and its full forward counts requires a rebuild.
