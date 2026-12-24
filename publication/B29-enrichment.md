# B29 · Where should the next sampling budget go?

24 December 2026 · [B28](B28-enrichment.md) · [Plan](A28-B28.md#recommended-a29-b29-and-t29) · [Local receipts](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/enrichment/) · [Driver](../tests/topology_family/b29_enrich.sh)

**The enlarged d10 menu has [1.5269015041 × 10¹²⁹ named trees at 629](A29-B29/b29-enrich-result.tsv), up 16.0634% from B28.** The synchronized intersection retained every B28 winner, and the difference contains 2.1132581031 × 10¹²⁸ new trees. This is a lower bound from a restricted construction. The possibility of a tree scoring 628 remains open.

## Spending the same extension budget

We [fixed the acquisition protocol](../tests/topology_family/b29_enrich_protocol.txt) on the [B28 grammar](B28-enrichment.md) before drawing, then [sealed the menus](A29-B29/b29-enrich-holdout.sha256) before scoring the union. Four fresh adaptive histories of 500,000 attempts each form a common base. They add 515,979 named permissions to B28. All proposals use the same old physical donor grammar. The base is a collection of purchased permissions for comparing marginal yields. Donors and parent statistics stay independent of these purchases.

For each of four further seeds, start two histories from scratch. P keeps the B28 parent weights proportional to the product of each state's inside and outside counts. Y uses the same law for its first 50,000 attempts. At each subsequent block of 50,000 it revises its weights using [exposure-weighted novelty](B27-enrichment.md#finding-new-permissions) seen only in this history. A paired seed supplies the same five random words per attempt through the shorter history. We checked equal first-block offers down to the physical donors and compared [cumulative counts and work](A29-B29/b29-enrich-waves.tsv) in all 140 complete or partial blocks.

Each extension receives **22 million acquisition units**. We use [B28's uncapped charges](A29-B29/b29-enrich-work.tsv). Count one per attempt, word, Fitch join, cumulative distribution build, parent entry written, binary search comparison, permission check, offer, submitted unpaid slot and distinct permission in the history. We admit all offered rights, so there is no ranking or capacity screen. Before each draw the [sampler](../tests/topology_family/b29_enrich_draw.cpp) checks capacity for a table rebuild if due and 38 units for a worst-case attempt. The unused allowance ranged from 5 to 34 units per history.

| Four extra histories | Attempts | Parent tables | Entries written | Comparisons | Acquisition units |
|---|---:|---:|---:|---:|---:|
| P | 2,703,621 | 4 | 1,657,876 | 50,655,457 | 87,999,917 |
| Y | 2,110,617 | 44 | 18,236,636 | 39,290,503 | 87,999,896 |

These are explicit work counts with equal unit weights. Actual costs can differ by operation. An evaluated menu also pays one full forward scan of the same union chart. We report both rates and keep the shared native construction and diagnostic passes separate.

## Which extension brings more trees?

The common base alone added 99.089 × 10¹²⁶ winners to B28. **An additional adaptive history brought 6.36 times the mean gain of a proportional history at the same acquisition limit.** Y won all four paired comparisons on total gain, gain per acquisition unit and gain per unit including the recount. It did so with 21.9% fewer attempts.

| Extension | Added winners in 10¹²⁶ | Per attempt in 10¹²⁰ | Per acquisition unit in 10¹¹⁷ | Including recount in 10¹¹⁷ |
|---|---:|---:|---:|---:|
| P, mean | 3.975 | 5.881 | 180.69 | 76.44 |
| Y, mean | 25.269 | 47.890 | 1,148.61 | 485.91 |
| P, pooled | 15.846 | 5.861 | 180.07 | 134.29 |
| Y, pooled | 98.687 | 46.757 | 1,121.44 | 836.30 |

[Paired means](A29-B29/b29-enrich-samplers.tsv) compare each extension on the same base. Different histories can share winners. Rates divide summed gains by summed costs. In the pooled comparison each arm buys its four histories together and pays for one recount. Y led by 6.23× here. The ratio applies to this grammar, budget and sample of four paired seeds.

The [action ledger](A29-B29/b29-enrich-actions.tsv) prices each additional history on the previous menu. It pairs the work with the exact difference in named winners. Stage 0 builds the common base one history at a time. Stage 1 tests one extension on that base and stage 2 accumulates the extensions in seed order. The first stage 1 row for each arm is also its first prefix. Arm 0 is P and arm 1 is Y.

| Paired seed | P on base | Y on base | P after earlier P | Y after earlier Y |
|---|---:|---:|---:|---:|
| 4 | 4.030 | 25.021 | 4.030 | 25.021 |
| 5 | 3.995 | 25.315 | 3.994 | 24.923 |
| 6 | 3.944 | 25.298 | 3.921 | 24.515 |
| 7 | 3.932 | 25.444 | 3.902 | 24.228 |

Values are [additional winners](A29-B29/b29-enrich-counts.tsv) in 10¹²⁶. Even the fourth consecutive Y purchase still added over six times as many as the largest P purchase. [Paired yields](A29-B29/b29-enrich-paired.tsv) use the actual work spent, including the small balances left by the stopping rule.

## What proportional sampling still found

Beyond the base, the [pooled menus](A29-B29/b29-enrich-overlap.tsv) shared 11,561 permissions and 2.984 × 10¹²⁶ winners. P alone added another 12.862 × 10¹²⁶ and Y alone another 95.703 × 10¹²⁶. Combining their grants unlocked a further 0.688 × 10¹²⁶ through recombination.

[Adding P after all four Y histories](A29-B29/b29-enrich-switches.tsv) still supplied 63,605 unique permissions and 13.551 × 10¹²⁶ further winners. Use Y for the next comparable fixed budget. To test when to switch, measure the return of a new P and a new Y history on each of several progressively enlarged menus. The present comparison kept the donor grammar fixed throughout.

## Physical witnesses and verification

Across all twelve histories the [6,814,238 attempts](A29-B29/b29-enrich-draws.tsv) yielded 4,884,307 neutral moves. Of those, 3,763,991 already had both permissions. The [independent audit](../tests/topology_family/b29_enrich_validate.cpp) reconstructs all 1,062,337 single and 57,979 paired offers. Each offers a rotation from $((x,y),z)$ to $((x,z),y)$ using the same physical subtrees and exterior at every site. It checks both source arcs, the new split IDs, both scores and the donor and exposure counts. The [literal witnesses](A29-B29/b29-enrich-anchors.tsv) additionally reconstruct the first single and first double after the common initial block in each stream.

Starting with [28,548,391 active and 144,246 dormant B28 permissions](A29-B29/b29-enrich-inventory.tsv), the construction adds 1,102,510 distinct named splits. An independent pass removed each [packed permission](A29-B29/b29-enrich-packing.tsv) once from the expected set and checked the result was empty. Native repricing and verification used all 29,795,147 splits with the original observations on 297 named tips, unordered children and the charged reference edge. The native witness independently rescored 629.

The [native receipts](A29-B29/b29-enrich-result.tsv) record 45,804,493,195 work units to build the grammar and 46,241,186,824 to verify it. Each peaked below 2.55 GB. The [verified chart](A29-B29/b29-enrich-scope.tsv) contains 415,409 accepting states and 30,004,464 products. The forward evaluator enables every physical placement of a purchased permission and disables every unpurchased new permission. Both the B28 and full counts were recovered. Every portfolio lies between them at the same score.

The [34 forward scans](A29-B29/b29-enrich-prices.tsv) cover the two boundary counts, 18 purchases and seven comparisons with two extra scans apiece. A winner in both portfolios must use only shared permissions. A separate recount on their union can also find winners that need permissions from both sides. The [literal control](../tests/topology_family/b29_enrich_literal.py) tested these calculations against exhaustive enumeration on six variable tips with a fixed exterior. All 18 portfolio counts and [seven intersections, differences and recombination counts](A29-B29/b29-enrich-literal.tsv) agreed. Of the 945 named trees in the complete control, 129 required combining both extension menus.

The [endpoint audit](A29-B29/b29-enrich-incidence.tsv) counts 94.367% of new winners as requiring exactly one new permission. Another 0.029% require exactly the two additions in a submitted pair. The remaining 5.604% require a different pair or more additions. The [standalone ledger](A29-B29/b29-enrich-standalone.tsv) identifies 101,523 individually useful permissions offered only in pairs and 823 with no standalone gain. These diagnostic prices used the new chart after acquisition.

The [combined reply control](A29-B29/b29-enrich-lookahead-index.tsv) produced 57,186 distinct pairs and 3,330 tied middles. Of these, [1,087 admitted both continuations](A29-B29/b29-enrich-support.tsv). The [positive-bound queue](A29-B29/b29-enrich-lookahead-counts.tsv) recovered every exhaustive choice with 115 of the 2,583 extra path prices. It improved 103 cases, raising the net gain of that portfolio by 0.2484%.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b29_enrich.sh --check \
    "$data/larch3-A29-B29.mhdFDpuN/enrichment" "$data"
bash tests/topology_family/b29_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command requires an existing parent directory and a fresh output directory. It uses C++20 with GMP, the campaign binary and Python for research checks. It reruns the sampler, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The read-only check validates the [sources](A29-B29/b29-enrich-sources.sha256), [deterministic receipts](A29-B29/b29-enrich-pins.tsv), pairings, charges, purchases, witnesses and price identities. Regenerating the chart and its full forward counts requires a rebuild.
