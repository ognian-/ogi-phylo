# B30 · Which permissions should steer the last part of a history?

24 December 2026 · [B29](B29-enrichment.md) · [Plan](A29-B29.md#recommended-a30-b30-t30-and-u30) · [Local receipts](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/enrichment/) · [Driver](../tests/topology_family/b30_enrich.sh)

**The enlarged d10 menu has [1.6844903050 × 10¹²⁹ named trees at 629](A30-B30/b30-enrich-result.tsv), up 10.3208% from B29.** The synchronized intersection retained every B29 winner. The difference contains 1.5758880094 × 10¹²⁸ new trees. The count is exact within the supplied menu. Whether d10 admits a tree at 628 remains open.

## A smaller complementary search

We [fixed the acquisition protocol](../tests/topology_family/b30_enrich_protocol.txt) on the B29 chart, then [sealed all offers](A30-B30/b30-enrich-holdout.sha256) before scoring the union. Four fresh adaptive histories of 500,000 attempts each add 423,737 permissions to B29. Their union forms the common base. All samplers keep using the same physical donors in B29.

For each of four new seeds, start an adaptive history with its own lifetime counts, using five random words per attempt. After 400,000 attempts, try two ways to spend the remaining quarter of a budget of **22 million acquisition units**.

* **Y** continues [B29's adaptive rule](B29-enrichment.md#spending-the-same-extension-budget). Credit a parent once per offer containing at least one right new to this history.
* **C** credits each right new to this history and absent from the common base. This can give the same parent zero, one or two credits for an offer that earns one under Y. Each right earns credit on its first appearance only.

Both rules weight a credit by the same B29 receiver exposure bonus. Each updates the parent sampling distribution every 50,000 attempts using its own cumulative credits and pulls. C tracks its alternative credits from the first draw, starts using them after the shared prefix, and pays for all the extra work out of the remaining budget. Neither rule sees any prices on the new chart. Both retain every submitted right.

The [sampler](../tests/topology_family/b30_enrich_draw.cpp) uses [B29's unit charges](A30-B30/b30-enrich-work.tsv) for attempts, random words, joins, distribution builds and writes, search comparisons, permission checks, offers, unpaid slots and first rights. C also pays for one credit cell per B29 state, three lookups per internally novel offer, one check per unpaid slot in these offers and one update per first right missing from the base. It reserves 45 units for a worst-case attempt plus a rebuild when due. Y reserves 38 plus the rebuild. The unused allowance ranged from 9 to 40 units per history.

The [audit](../tests/topology_family/b30_enrich_report.py) checks every common-prefix offer down to the physical donors, and recomputes [both credit totals](A30-B30/b30-enrich-credits.tsv) on the offers actually observed in each history. In the [four paired prefixes](A30-B30/b30-enrich-waves.tsv), 304,045 internally novel offers exposed 317,542 distinct rights summed across histories. Of these, 306,947 were absent from the base. C skipped 9,395 of the offers credited by Y and credited both rights on 12,297 offers. After exposure weighting that changed total credit from 441,847 to 446,900 on identical proposals.

The four C histories spent 3,743,251 extra units, including 3,198,381 before switching.

| Four histories | Attempts | Ordinary prefix cost | Remaining work including C tracking | Total work |
|---|---:|---:|---:|---:|
| C | 2,003,791 | 65,848,526 | 22,151,336 | 87,999,862 |
| Y | 2,116,488 | 65,848,526 | 22,151,383 | 87,999,909 |

These charges count operations with equal weights. They are a model of work. One exact forward scan of 30,924,097 products is an additional charge per evaluated menu. The shared native build and diagnostic scans are reported separately.

## Outcomes

**Continue Y at the same acquisition budget.** It won all four comparisons after the shared prefixes, by 25.62% in the mean and 25.73% when pooled. But C made better use of each proposal. The [prespecified control](../tests/topology_family/b30_enrich_control.txt) at the last complete block affordable by both arms gives each 100,000 attempts beyond the prefix. C won all four at that point, by 2.70% in the mean and 2.45% pooled.

| Seed | C at budget | Y at budget | C at 100k attempts | Y at 100k attempts |
|---|---:|---:|---:|---:|
| 4 | 4.789 | 6.063 | 4.753 | 4.632 |
| 5 | 4.935 | 6.135 | 4.895 | 4.706 |
| 6 | 4.810 | 6.106 | 4.766 | 4.705 |
| 7 | 4.880 | 6.084 | 4.822 | 4.687 |
| All four together | 18.935 | 23.808 | 18.760 | 18.311 |

Values are [additional winners](A30-B30/b30-enrich-paired.tsv) in 10¹²⁶ measured against each shared prefix on the common base. The last row uses the union of all four prefixes. Gains from different histories may overlap. The [fixed-attempt counts](A30-B30/b30-enrich-control.tsv) use the original draws, with no new proposals or selection feedback.

| Four pooled tails | Attempts | New rights | Per attempt in 10¹²⁰ | Per acquisition unit in 10¹¹⁷ | Including one scan in 10¹¹⁷ |
|---|---:|---:|---:|---:|---:|
| C at budget | 403,791 | 107,632 | 46.894 | 854.81 | 356.76 |
| Y at budget | 516,488 | 135,019 | 46.096 | 1,074.79 | 448.57 |
| C at fixed attempts | 400,000 | 106,555 | 46.901 | 921.42 | 365.81 |
| Y at fixed attempts | 400,000 | 103,748 | 45.778 | 1,102.13 | 385.19 |

The [rate ledger](A30-B30/b30-enrich-samplers.tsv) also shows the full-history comparison. The four-history base added 71.615 × 10¹²⁶ trees to B29. The four further shared prefixes added 50.818 × 10¹²⁶. Including these prefixes in the full extensions, C added 69.753 × 10¹²⁶ above the base and Y added 74.626 × 10¹²⁶.

The [action ledger](A30-B30/b30-enrich-actions.tsv) aligns purchases with the [exact before and after counts](A30-B30/b30-enrich-counts.tsv). Stage 0 builds the base. Stage 1 adds an individual extension on the base. Stage 2 accumulates same-arm extensions in seed order. Stages 3 and 4 do the same for the shared prefixes. Panel zero serves as the first cumulative entry for each sequence. Arm 0 is C and arm 1 is Y. The prefixes use the ordinary Y cost even when read from the paired C history.

## What C contributed

Beyond all four shared prefixes, the [pooled comparison](A30-B30/b30-enrich-overlap.tsv) found 51,889 shared rights and 7.669 × 10¹²⁶ shared winners. C alone added 11.267 × 10¹²⁶, Y alone 16.139 × 10¹²⁶, and their union unlocked another 0.082 × 10¹²⁶ by recombination. [Adding C after Y](A30-B30/b30-enrich-switches.tsv) still bought 55,743 distinct permissions and 11.349 × 10¹²⁶ winners.

Holding the matched-attempt menus fixed, [how cheap would C's extra tracking need to be](A30-B30/b30-enrich-thresholds.tsv)? With ordinary C cost $w_c$, Y cost $w_y$, recount charge $f$, and respective gains $g_c, g_y$, C matches Y's rate if the extra cost is at most
$\lfloor g_c(w_y+f)/g_y\rfloor-w_c-f$.
The pooled ceiling is 399,331 units for acquisition alone and 1,157,961 with one recount. C spent 3,737,794. With four separate recounts and summed gains the ceiling rises to 3,782,914, enough for a narrow C lead at fixed attempts.

A useful next test would compute both credits while the sampler checks each new right. The first-appearance flag and the common base's last right ID are already available. Compare the fused update against Y under fresh paired budgets. The ceilings above are a sensitivity analysis on four observed pairs. Changing the cost changes how far each history can run.

## Verification

The [6,120,279 attempts](A30-B30/b30-enrich-draws.tsv) yielded 4,804,609 neutral rotations. Of these, 3,538,631 already had both permissions. An [independent pass](../tests/topology_family/b30_enrich_validate.cpp) checks all 1,205,363 single and 60,615 double offers. It reconstructs the source arcs, old and rotated scores, required named splits, donor multiplicities and exposure estimates. The [literal witnesses](A30-B30/b30-enrich-anchors.tsv) additionally reconstruct the first single and first double after attempt 400,000 in each of the twelve histories.

We retained [29,650,901 active and 144,246 dormant B29 permissions](A30-B30/b30-enrich-inventory.tsv), then added 918,723 distinct named splits. An independent pass removed each [packed permission](A30-B30/b30-enrich-packing.tsv) once from the expected set and checked the result was empty. Native repricing and verification used all 30,713,870 splits with the original observations on 297 named tips, unordered children and the charged reference edge. The native witness independently rescored 629.

The [native receipts](A30-B30/b30-enrich-result.tsv) record 47,163,928,166 work units to construct the grammar and 47,612,677,202 to verify it. Each peaked below 2.71 GB. The [verified chart](A30-B30/b30-enrich-scope.tsv) contains 415,581 accepting states and 30,924,097 products. A portfolio enables all physical placements of each purchased permission. There are 919,633 such placements for the 918,723 new permissions. The forward evaluator recovered the full B29 and B30 counts. Every intermediate portfolio lies between them at the same score.

The [55 forward scans](A30-B30/b30-enrich-prices.tsv) cover both boundary counts, 25 purchases, seven intersections, seven unions and fourteen counts for the matched-attempt control. A winner in both portfolios must use only shared permissions. The [literal control](../tests/topology_family/b30_enrich_literal.py) tested these calculations against exhaustive enumeration on seven variable tips with a fixed exterior. All 25 counts, [seven overlap decompositions](A30-B30/b30-enrich-literal.tsv) and fourteen matched counts agreed. Of the 10,395 named trees in the complete control, 1,305 required contributions from both arms.

The [endpoint audit](A30-B30/b30-enrich-incidence.tsv) attributes 96.337% of new winners to exactly one new permission, 0.025% to exactly the two additions in a submitted pair, and 3.638% to a different pair or more additions. Of the [permissions offered only in pairs](A30-B30/b30-enrich-standalone.tsv), 84,775 have positive individual gain and 411 have none.

The [combined reply control](A30-B30/b30-enrich-lookahead-index.tsv) found 45,861 distinct submitted pairs and 2,148 selected ties. Of these, [526 admitted both continuations](A30-B30/b30-enrich-support.tsv). The [positive-bound queue](A30-B30/b30-enrich-lookahead-counts.tsv) recovered all exhaustive choices using 36 of the 1,183 extra path prices. It improved 34 cases, raising the net gain of that portfolio by 0.0871%.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b30_enrich.sh --check \
    "$data/larch3-A30-B30.H0IyfLus/enrichment" "$data"
bash tests/topology_family/b30_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command requires an existing parent directory and a fresh output directory. It uses C++20 with GMP, the campaign binary and Python for research checks. It reruns the sampler, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The read-only check validates the [sources](A30-B30/b30-enrich-sources.sha256), [deterministic receipts](A30-B30/b30-enrich-pins.tsv), pairings, charges, purchases, witnesses and price identities. Regenerating the chart and its full forward counts requires a rebuild.
