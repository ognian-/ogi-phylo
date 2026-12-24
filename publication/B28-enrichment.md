# B28 · What does a proportional reserve buy?

24 December 2026 · [B27](B27-enrichment.md) · [Plan](strassen-A28.md) · [Local receipts](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/enrichment/) · [Driver](../tests/topology_family/b28_enrich.sh)

**The enlarged d10 menu has [1.3155756938 × 10¹²⁹ named trees at 629](A28-B28/b28-enrich-result.tsv), up 14.7802% from B27.** The synchronized intersection retained every B27 winner. The increase was 1.6940571648 × 10¹²⁸. This counts unordered rooted trees on 297 named tips, with the reference edge charged. The global question at 628 remains open.

## A common witness for every offer

We [fixed the protocol](../tests/topology_family/b28_enrich_protocol.txt) on B27 and [sealed the draws and grants](A28-B28/b28-enrich-holdout.sha256) before scoring the union. At each attempt the sampler chooses a B27 parent state spanning at least three tips, then opens one child in a uniformly chosen product. It chooses the orientation and the product under that child uniformly among legal choices. It fixes one literal interior per subtree and one exterior for the parent using [B27's rule](B27-enrichment.md#counting-the-union). The rotation from $((x,y),z)$ to $((x,z),y)$ uses those same witnesses across all sites. A lower or upper named split that was already paid costs no slot. We keep every neutral rotation that needs at least one new split.

[Six million attempts](A28-B28/b28-enrich-draws.tsv) yielded 4,299,732 neutral rotations. Of these, 3,293,112 needed no new permission. The [independent audit](../tests/topology_family/b28_enrich_validate.cpp) recovered the physical donor arcs, scores, exposure and exact permission IDs for all 951,063 single and 55,557 paired offers. The [first single and first double after the common block](A28-B28/b28-enrich-anchors.tsv) in each history also passed a separate literal replay.

The [packed union](A28-B28/b28-enrich-packing.tsv) contains all [27,811,441 active and 144,246 dormant B27 splits](A28-B28/b28-enrich-inventory.tsv) plus 736,950 unique new ones. The audit removed each packed split once from an independently constructed set and found nothing left. Packing rewrites child IDs in descending order within each parent to shorten sorted insertion. Its placeholder counts have no use in scoring. The native builder and verifier used this same menu. They reconstructed [415,107 accepting states and 28,900,807 physical products](A28-B28/b28-enrich-scope.tsv) with the original observations. The emitted tree independently rescored 629. Native construction and verification used 44,183,395,110 and 44,605,710,737 work units and peaked below 2.53 GB each. This run measures the packed ingestion path only.

## Four paired seeds

Each fresh seed supplies the same five random words per attempt across three separately maintained histories of 500,000 attempts. After the first 50,000, Y and R update their own parent weights every 50,000 attempts. [Draws](A28-B28/b28-enrich-drawing.tsv) and [wave totals](A28-B28/b28-enrich-waves.tsv) are chronological.

| Arm | Sampling law | Capped purchase rule |
|---|---|---|
| 0 · P | B27 proportional mass | Exposure per unpaid split |
| 1 · Y | [B27 exposure-weighted novelty](B27-enrichment.md#finding-new-permissions) | Same |
| 2 · R | Y with every fourth attempt drawn proportionally, updating from the entire R history | Same |
| 3 · Q | Same R offers | First spend up to 2,048 slots on the scheduled proportional draws, then fill normally |

The common initial block and the scheduled proportional attempts in R agree with P down to the physical donors and probe offsets. Rank by the B27 exposure estimate per unpaid split, breaking ties by time. At 8,192 slots decline a whole packet on any overlap with a past purchase or if it would overrun the cap. A paired packet costs two slots. Without a cap take all offered splits. Pooled means one menu built from all four histories of an arm, with a single cap where applicable.

## Yield per unit of work

**Adaptive Y led all four paired seeds, with and without a cap.** This holds both for net additional named winners and for additional winners per recorded unit. At 8,192 slots, diverting one quarter of attempts to P cut the latter by 9.26%. Further reserving one quarter of the purchases cut it by 16.34% relative to Y.

| Policy | Mean capped gain | Capped gain per unit | Mean uncapped gain | Uncapped gain per unit |
|---|---:|---:|---:|---:|
| P | 3.233 | 71.09 | 3.421 | 75.53 |
| Y | 12.812 | 247.65 | 31.061 | 625.69 |
| R | 11.469 | 224.71 | 24.610 | 497.19 |
| Q | 10.586 | 207.19 | same as R | same as R |

[Mean gains](A28-B28/b28-enrich-samplers.tsv) are in 10¹²⁶ winners over B27. Yields are in 10¹¹⁷ new winners per unit, summed gains divided by summed work across four runs. These are separate counterfactuals whose winners overlap. [All 35 menus](A28-B28/b28-enrich-counts.tsv) have a separate exact forward count.

The [work ledger](A28-B28/b28-enrich-work.tsv) charges one unit each for an attempt, a random word, a Fitch join, a cumulative distribution build, a parent weight written, a search comparison, a permission check, an offer, an unpaid slot submitted, a ranking comparison, a selection visit, a purchase slot or a forward product. Each attempt uses five words and six joins. Each neutral rotation checks two permissions. Every menu pays for one scan of all 28,900,807 products. Equal unit weights are a convention for comparison. These yields do not measure elapsed time. The ledger exposes the components separately for reweighting.

The common cost of constructing the chart, checking donors and building the old inventory stays separate. The [87 forward scans](A28-B28/b28-enrich-prices.tsv) cover 35 portfolios, two baseline checks and 25 pairwise comparisons of two scans each. Reporting distinct packet counts, auditing endpoints and checking the role experiment are separate diagnostics.

## What the lower-yield policies still found

In the two-million-attempt pools Y retained the lead. At 8,192 slots it added 21.298 × 10¹²⁶ winners compared with R's 20.087. The gap per work unit narrowed to 3.29%. The Y lead survives even if we drop the common forward scan from each denominator, both pooled and in every individual seed.

To compare [named winners](A28-B28/b28-enrich-overlap.tsv), switch on all physical placements of the purchased rights. Since every portfolio extends B27 and lies inside the verified union at the same score, a winner in both uses only shared rights. The forward count on their intersection gives that common family. Remove it from each portfolio separately. Recounting the union of rights also finds trees that neither portfolio licenses alone. Each entry below excludes the B27 family and is in 10¹²⁶ winners.

| Pooled comparison | Common additions | Y alone | Other alone | Extra from recombination |
|---|---:|---:|---:|---:|
| Y and P, capped | 1.198 | 20.100 | 7.089 | 0.110 |
| Y and R, capped | 12.077 | 9.220 | 8.009 | 0.056 |
| Y and Q, capped | 11.629 | 9.669 | 6.910 | 0.051 |
| Y and P, uncapped | 3.632 | 114.483 | 9.987 | 0.804 |
| Y and R, uncapped | 53.045 | 65.069 | 41.599 | 1.743 |

The uncapped Y and R union added 161.456 × 10¹²⁶ winners on 701,634 rights. P supplied another **35,316 distinct permissions**, bringing 7.949 × 10¹²⁶ further winners including recombinations. A separate proportional stream can therefore extend coverage. The paired evidence favors spending the fixed individual budget on Y. A next comparison should test the marginal yield of adding P against spending that extra budget on fresh Y histories.

## Multiplicity at the named endpoint

The [endpoint audit](../tests/topology_family/b28_enrich_endpoints.cpp) labels every physical product by its named permission. Across the new permissions there are 737,888 placements. With the new permissions switched off, sum the parent exterior times both child interiors over placements of a single permission. This counts winners requiring exactly that one addition. For a lower and upper pair, match the **same physical state** at their interface before multiplying. This gives the winners requiring exactly that pair. Enabling all permissions instead counts every tree using the marked permission or pair. A tree can contribute to multiple marks.

The [exact partition](A28-B28/b28-enrich-incidence.tsv) puts **94.5862%** of new winners in the single-addition class. Another 0.0338% use exactly the two additions in a submitted double. The remaining 5.3800% use either a different pair or more than two additions. On average a new tree uses 1.05578 new permissions. The archive retains all per-permission and per-pair counts, first probe IDs and donor frequencies in `endpoints.tsv` and `interactions.tsv`. Three direct recounts checked both marginals and the joint price of the strongest interaction.

[84,391 individually productive permissions](A28-B28/b28-enrich-standalone.tsv) arrived only in pairs. They account for 11.0681% of the single-addition winners. A further 963 have zero standalone gain. A useful next test would compare intact purchase against paying separately for the productive side after charging the work of identifying it. These are retrospective prices on the enlarged grammar. They played no role in this acquisition.

The combined [B27 reply control](A28-B28/b28-enrich-lookahead-index.tsv) found 47,123 distinct doubles. All [2,526 tied middles](A28-B28/b28-enrich-support.tsv) had one accepting state. Of these, 773 admitted a balanced comparison. The [positive bound](A28-B28/b28-enrich-lookahead-counts.tsv) reproduced every exhaustive choice using 97 of 1,929 additional path prices. Both improved 86 cases, raising the net gain of that portfolio by 0.2147% over direct selection.

## Replay

~~~bash
results=../ogi-phylo-results
bash tests/topology_family/b28_enrich.sh --check \
    "$results/larch3-A28-B28.6yV6R34x/enrichment" "$results"
bash tests/topology_family/b28_enrich.sh "$build/larch3" "$new_dir/enrichment" "$results"
~~~

The second command requires an existing parent directory and a fresh output directory. It compiles the C++20 and GMP research controls, regenerates the sealed draws, rebuilds and verifies the native chart, reruns the physical and portfolio checks, and compares deterministic receipts. The archived run was acquired in stages. The read-only check validates the [source hashes](A28-B28/b28-enrich-sources.sha256), [artifact hashes](A28-B28/b28-enrich-pins.tsv), witnesses, pairings, purchases, work and count identities. Recomputing the native proof and every forward count requires the rebuild.
