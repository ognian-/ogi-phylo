# B32 · What should follow the first adaptive draw?

24 December 2026 · [B31](B31-enrichment.md) · [Plan](A31-B31.md) · [Local receipts](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/enrichment/) · [Driver](../tests/topology_family/b32_enrich.sh)

**The [d10 construction](A32-B32/b32-enrich-result.tsv) has 1.9931507820 × 10¹²⁹ named trees at 629, up 8.8829% from B31.** The synchronized intersection retained all B31 winners and the difference contains 1.6260540052 × 10¹²⁸ new trees. The count is exact within the supplied menu. Whether d10 admits a tree at 628 remains open.

## Four new first menus

[B31](B31-enrichment.md) found substantial differences between an adaptive history and one that rewards rights absent from a common pool. Here we ask what a second history adds after just **one** adaptive history. We [fixed the protocol](../tests/topology_family/b32_enrich_protocol.txt) and [sealed the draws](A32-B32/b32-enrich-holdout.sha256) before scoring the union. All proposals use physical donors in B31.

Four fresh adaptive histories Y each produce their own menu of new rights. The [sampler](../tests/topology_family/b32_enrich_draw.cpp) freezes each set before drawing any second history. Their union has 410,411 new permissions. Each panel receives a different second seed. For that seed we run two continuations from scratch using the same five random words per attempt through the shorter history.

* **Y + Y** credits the second history once per offer with any right new to that history.
* **Y + C** credits the second history once per distinct right absent from its own [frozen first menu](A32-B32/b32-enrich-frozen.tsv). An offer can earn zero, one or two credits.

Both weight each credit by the same B31 exposure bonus. The starting parent weights use B31 counts. The first 50,000 proposals coincide. C uses marginal credits from the first update onward. No later switch or credit adjustment is needed. The [audit](../tests/topology_family/b32_enrich_report.py) verifies common offers down to the physical donors, recomputes [both credit totals](A32-B32/b32-enrich-credits.tsv), and checks every nonzero [parent credit](A32-B32/b32-enrich-snapshots.tsv) at each block boundary.

## Equal paid work

Each history receives 22 million acquisition units. Every pair thus has **44 million units** with the same first history on both arms. We use [B31's ordinary charges](A32-B32/b32-enrich-work.tsv) for attempts, random words, joins, distribution builds and writes, search comparisons, permission checks, offers, unpaid slots and first rights. C reuses the first history's set and pays one membership check per distinct second right. It reserves 40 units before each draw, plus a table rebuild when due. Y reserves 38 plus the rebuild. The unused allowance ranged from 6 to 32 units per history.

| Four panels | Attempts | Distinct rights summed across panels | Extra membership checks | Acquisition units |
|---|---:|---:|---:|---:|
| First Y | 2,129,499 | 414,492 | 0 | 87,999,959 |
| Second C | 2,115,040 | 424,766 | 424,766 | 87,999,911 |
| Second Y | 2,129,477 | 415,718 | 0 | 87,999,921 |

These are explicit work counts with equal weights. We report the cost of a full forward recount separately. Building the shared chart, writing diagnostic snapshots and running the independent checks are outside the acquisition budgets.

**Y + C won all four comparisons at equal work.** Pooling the four first menus and their continuations, the mixed strategy added 0.854% more winners above B31. Measured from the first menus alone, C brought 1.724% more new winners than another Y. At exactly 500,000 attempts per second history, C led by 2.600% pooled.

| Panel | First Y | Second C | Second Y | C at 500k | Y at 500k |
|---|---:|---:|---:|---:|---:|
| 0 | 16.140 | 16.792 | 16.336 | 15.545 | 14.964 |
| 1 | 16.333 | 16.392 | 15.969 | 15.221 | 14.657 |
| 2 | 16.324 | 16.658 | 16.573 | 15.470 | 15.261 |
| 3 | 16.233 | 16.367 | 16.247 | 15.139 | 14.914 |
| Pooled | 64.379 | 64.310 | 63.221 | 59.619 | 58.108 |

The first column of results gives [additional winners](A32-B32/b32-enrich-paired.tsv) above B31 in 10¹²⁶. Each remaining column gives the gain above the same first history, with the [fixed-attempt controls](A32-B32/b32-enrich-control.tsv) taken from the funded draws. The last row uses the union of all four first histories. Winners may overlap across panels.

| Pooled strategy | New rights | Added winners in 10¹²⁶ | Per acquisition unit in 10¹¹⁷ | With one scan in 10¹¹⁷ |
|---|---:|---:|---:|---:|
| Y + C | 820,362 | 128.690 | 731.19 | 616.30 |
| Y + Y | 811,454 | 127.600 | 725.00 | 611.08 |
| Second C | 409,951 | 64.310 | 730.80 | 532.32 |
| Second Y | 401,043 | 63.221 | 718.42 | 523.30 |

The [rate ledger](A32-B32/b32-enrich-samplers.tsv) also shows the mean per panel. Above the first purchase C averaged 16.552 × 10¹²⁶ additional trees and Y averaged 16.281 × 10¹²⁶. C led by 1.66% on this measure.

The [action ledger](A32-B32/b32-enrich-actions.tsv) aligns purchases with [before and after counts](A32-B32/b32-enrich-counts.tsv). Stages 0 and 6 are individual and cumulative first histories. Stages 1 and 2 add the corresponding second histories. Stages 3 and 4 use only the shared first block of the second history. Stages 5 and 7 measure how much the second grants would add to B31 alone. These last rows price the grants diagnostically. To generate C one still needs the first menu. Panel zero serves as the first cumulative entry for each sequence. Arm 0 is C and arm 1 is Y.

## Why the second draws differ

How much came from avoiding previously purchased trees? We priced the second grants alone, then counted their intersection and recombination with the first grants. The [pooled decomposition](A32-B32/b32-enrich-cross.tsv) gives a surprising result. **99.52% of C's advantage was already present when we counted the second grants alone.**

| Second history | Alone above B31 | Already present after first | Requires both histories | Net after first |
|---|---:|---:|---:|---:|
| C | 65.998 | 3.211 | 1.524 | 64.310 |
| Y | 64.913 | 3.201 | 1.508 | 63.221 |

All units are 10¹²⁶ winners. The [difference in net gain](A32-B32/b32-enrich-decomposition.tsv) is the difference in standalone gains, less the difference in duplication, plus the difference in recombination. C led by 1.08462 alone, duplicated 0.01036 more after pooling, and gained 0.01555 more from recombination. The net difference was 1.08981.

On their own first menus the four C continuations repeated 2,819 first rights and the Y continuations repeated 2,838. Pooled, C repeated 10,693 and Y repeated 10,543. A pooled overlap can involve a different panel's first menu. No sampler could use that information during a live draw.

The [two pooled strategies](A32-B32/b32-enrich-overlap.tsv) shared 224,007 rights and 29.764 × 10¹²⁶ winners above the first histories. C alone added 34.547 × 10¹²⁶, Y alone 33.457 × 10¹²⁶, and the union unlocked a further 0.459 × 10¹²⁶ by recombination. [Adding C after Y](A32-B32/b32-enrich-switches.tsv) still bought 185,944 permissions and 35.005 × 10¹²⁶ winners.

C changes two things. It can reward both rights in a double offer, and it filters rights already in the first menu. To isolate their effects, cross the one-credit and two-credit rules with filtering on and off on fresh paired seeds. Include the cost of each filter. These four panels support trying C on the next comparable menu. They leave the source of the advantage open.

## Independent checks

The [prespecified replay](../tests/topology_family/b32_enrich_control.txt) uses a [separate credit implementation](../tests/topology_family/b32_enrich_previous.cpp). It looks up each offer's named permissions again after sampling, searches sorted first-menu IDs, and maintains its own distinct marginal set and full credit vector. It uses the funded sampler's stopping rule. All [eight receipts](A32-B32/b32-enrich-replay.tsv) agreed byte for byte, including physical donors, grant identities, offers, block counts and work charges.

The [6,374,016 attempts](A32-B32/b32-enrich-draws.tsv) yielded 4,971,764 neutral rotations. Of these, 3,766,924 already had both permissions. An [independent pass](../tests/topology_family/b32_enrich_validate.cpp) checks all 1,150,342 single and 54,498 double offers. It reconstructs the source arcs, old and rotated scores, required named splits, donor multiplicities and exposure estimates. The [literal witnesses](A32-B32/b32-enrich-anchors.tsv) additionally reconstruct the first single and first double after attempt 50,000 in each of the twelve histories.

We retained [31,458,687 active and 144,246 dormant B31 permissions](A32-B32/b32-enrich-inventory.tsv), then added 997,398 distinct named splits. An independent pass removed each [packed permission](A32-B32/b32-enrich-packing.tsv) once from the expected set and checked the result was empty. Native repricing and verification used all 32,600,331 splits with the original observations on 297 named tips, unordered children and the charged reference edge. The native witness independently rescored 629.

The [native receipts](A32-B32/b32-enrich-result.tsv) record 49,909,690,673 work units to construct the grammar and 50,383,201,382 to verify it. Each peaked below 2.73 GB. The [verified chart](A32-B32/b32-enrich-scope.tsv) contains 415,859 accepting states and 32,812,180 products. A portfolio enables all physical placements of each purchased permission. There are 998,251 such placements for the 997,398 new permissions. The forward evaluator recovered the full B31 and B32 counts. Every intermediate portfolio lies between them at the same score.

The [86 forward scans](A32-B32/b32-enrich-prices.tsv) cover both boundary counts, 42 purchases, seven intersections, seven unions, fourteen matched-attempt counts and fourteen first-versus-second intersections. A winner in both portfolios must use only shared permissions. The [literal control](../tests/topology_family/b32_enrich_literal.py) tested these calculations against exhaustive enumeration on seven variable tips with a fixed exterior. All 42 counts, [seven overlap decompositions](A32-B32/b32-enrich-literal.tsv), fourteen matched counts and [fourteen comparisons of first and second grants](A32-B32/b32-enrich-literal-cross.tsv) agreed. Of the 10,395 named trees in the complete control, 1,305 required contributions from both arms.

The [endpoint audit](A32-B32/b32-enrich-incidence.tsv) attributes 96.838% of new winners to exactly one new permission, 0.020% to exactly the two additions in a submitted pair, and 3.142% to a different pair or more additions. Of the [permissions offered only in pairs](A32-B32/b32-enrich-standalone.tsv), 94,778 have positive individual gain and 322 have none.

The [combined reply control](A32-B32/b32-enrich-lookahead-index.tsv) found 50,643 distinct submitted pairs and 2,591 selected ties. Of these, [717 admitted both continuations](A32-B32/b32-enrich-support.tsv). The [positive-bound queue](A32-B32/b32-enrich-lookahead-counts.tsv) recovered every exhaustive choice using 37 of the 1,640 extra path prices. It improved 34 cases, raising the net gain of that portfolio by 0.1935%.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b32_enrich.sh --check \
    "$data/larch3-A32-B32.KvjqtxmH/enrichment" "$data"
bash tests/topology_family/b32_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command requires an existing parent directory and a fresh output directory. It uses C++20 with GMP, the campaign binary and Python for research checks. It reruns both samplers, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The read-only check validates the [sources](A32-B32/b32-enrich-sources.sha256), [deterministic receipts](A32-B32/b32-enrich-pins.tsv), pairings, charges, purchases, witnesses and price identities. Regenerating the chart and its full forward counts requires a rebuild.
