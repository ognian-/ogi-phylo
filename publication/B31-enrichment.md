# B31 · Pricing marginal rights during sampling

24 December 2026 · [B30](B30-enrichment.md) · [Plan](A30-B30.md#recommended-u31-a31-b31-and-t31) · [Local receipts](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/enrichment/) · [Driver](../tests/topology_family/b31_enrich.sh)

**The [d10 construction](A31-B31/b31-enrich-result.tsv) has 1.8305453814 × 10¹²⁹ named trees at 629, up 8.6706% from B30.** The synchronized intersection retained all B30 winners and the difference contains 1.4605507640 × 10¹²⁸ new trees. The count is exact within the supplied menu. Whether d10 admits a tree at 628 remains open.

## One first-appearance test

[B30](B30-enrichment.md) found that rewarding rights absent from a common base brought more winners per attempt, but tracking the extra credits left too little room for proposals. We changed how the [sampler](../tests/topology_family/b31_enrich_draw.cpp) computes those credits and checked it against the earlier implementation on the same fresh inputs.

We [fixed the protocol](../tests/topology_family/b31_enrich_protocol.txt) and [sealed the draws](A31-B31/b31-enrich-holdout.sha256) before scoring the union. All histories draw from the same B30 grammar. Four fresh adaptive histories of 500,000 attempts each supply the common base of 398,398 new rights. Each of four new seeds then supplies two histories using the same five random words per attempt through the shorter run.

* **Y** rewards an offer once when it includes any permission new to this history.
* **C** rewards each permission on its first appearance in this history, provided the common base lacks it. It can earn zero, one or two credits for an offer that earns one under Y.

Both rules weight each credit by the same exposure bonus computed from the B30 chart. Every 50,000 attempts the sampler updates the parent weights using cumulative credits and pulls. Both histories use Y for the first 400,000 attempts. C then switches rules, including the credits on the shared prefix. All submitted permissions are retained.

When the sampler inserts a first appearance into its local set, a single comparison between the permission ID and the final base ID tells C whether to award credit. During the shared prefix, the sampler records a signed correction only if C would award zero or two credits. It applies these corrections to the ordinary parent totals just before the switch. Later draws update each parent directly. This removes a second set of permissions, a second dense credit vector and repeated donor lookups.

Across the four shared prefixes, 288,901 internally novel offers exposed 301,357 distinct rights summed across histories. C skipped 7,475 offers, credited both rights on 11,565, and awarded 292,991 credits before exposure weighting. Only [19,040 signed corrections](A31-B31/b31-enrich-snapshots.tsv) were needed. The audit independently reconstructed every nonzero parent credit after every block using [both rules](A31-B31/b31-enrich-credits.tsv) on the recorded offers.

## Equal work and equal attempts

Each extension gets **22 million acquisition units**. We use [B30's ordinary charges](A31-B31/b31-enrich-work.tsv) for attempts, random words, joins, distribution builds and writes, search comparisons, permission checks, offers, unpaid slots and first rights. C now adds one comparison per first right plus two units per exceptional prefix offer to record and apply the correction. It reserves 42 units before each draw, plus a table rebuild when due. Y reserves 38 plus the rebuild. The unused allowance ranged from 9 to 40 units per history.

| Four histories | Attempts | Ordinary prefix cost | Remaining work including C tracking | Total work |
|---|---:|---:|---:|---:|
| C | 2,105,006 | 65,770,383 | 22,229,514 | 87,999,897 |
| Y | 2,119,631 | 65,770,383 | 22,229,559 | 87,999,942 |

These are explicit work counts with equal weights. We report the cost of a full forward recount separately. Building the shared chart, writing diagnostic snapshots and running the independent checks are outside the acquisition budgets.

**At equal work the two rules split the four comparisons.** Y had a 0.56% lead in the mean and 0.58% pooled. At fixed attempts C won all four by 1.43% in the mean and 1.43% pooled. The small gap and sample size give little reason to prefer either rule across other inputs.

| Seed | Previous C at budget | Fused C at budget | Y at budget | Fused C at 100k attempts | Y at 100k attempts |
|---|---:|---:|---:|---:|---:|
| 4 | 4.441 | 5.495 | 5.631 | 4.336 | 4.319 |
| 5 | 4.403 | 5.509 | 5.494 | 4.277 | 4.206 |
| 6 | 4.337 | 5.403 | 5.467 | 4.226 | 4.206 |
| 7 | 4.410 | 5.486 | 5.424 | 4.302 | 4.168 |
| All four together | 17.304 | 21.521 | 21.645 | 16.878 | 16.639 |

Values are [additional winners](A31-B31/b31-enrich-paired.tsv) in 10¹²⁶ measured against each shared prefix on the common base. The last row uses the union of all four prefixes. Gains from different histories may overlap. The [fixed-attempt counts](A31-B31/b31-enrich-control.tsv) use the original draws, with no new proposals or selection feedback.

| Four pooled tails | Attempts | New rights | Per attempt in 10¹²⁰ | Per acquisition unit in 10¹¹⁷ | Including one scan in 10¹¹⁷ |
|---|---:|---:|---:|---:|---:|
| C at budget | 505,006 | 130,394 | 42.615 | 968.13 | 398.22 |
| Y at budget | 519,631 | 130,849 | 41.655 | 973.72 | 400.52 |
| C at fixed attempts | 400,000 | 102,427 | 42.194 | 989.98 | 345.41 |
| Y at fixed attempts | 400,000 | 100,080 | 41.598 | 1,002.64 | 343.72 |

The [rate ledger](A31-B31/b31-enrich-samplers.tsv) also shows the full-history comparison. The four-history base added 64.467 × 10¹²⁶ trees to B30. The four further shared prefixes added 46.770 × 10¹²⁶. Including these prefixes in the full extensions, C added 68.291 × 10¹²⁶ above the base and Y added 68.416 × 10¹²⁶.

The [action ledger](A31-B31/b31-enrich-actions.tsv) aligns purchases with the [exact before and after counts](A31-B31/b31-enrich-counts.tsv). Stage 0 builds the common base. Stage 1 adds an individual extension on the base. Stage 2 accumulates same-arm extensions in seed order. Stages 3 and 4 do the same for the shared prefixes. Panel zero serves as the first cumulative entry for each sequence. Arm 0 is C and arm 1 is Y. The prefixes use the ordinary Y cost. All additional C tracking costs are charged to the remaining budget.

## Replaying the previous sampler

We [prespecified two controls](../tests/topology_family/b31_enrich_control.txt). One matches proposals at 100,000 attempts beyond the shared prefix. The other reruns the [B30 implementation](../tests/topology_family/b31_enrich_previous.cpp) with the B31 seeds, B30 grammar and equal limits. Since shorter histories change the global assignment of permission IDs, the [comparison](../tests/topology_family/b31_enrich_replay.py) matches named splits before checking probes, physical donors, exposures and both costs through the earlier stop.

The [replay](A31-B31/b31-enrich-replay.tsv) matched all 1,201,804 previous offers. Y reached identical endpoints. Through the previous C stops, tracking cost fell from 3,651,398 to 449,064 units, a reduction of 87.70%. The four C histories could therefore afford 95,486 additional proposals under their original limits. This raised the number of attempts after the switch from 409,520 to 505,006, up 23.32%.

Those proposals bought [25,499 additional permissions](A31-B31/b31-enrich-previous.tsv) beyond the earlier C cutoffs and gained 4.217 × 10¹²⁶ winners, a **24.37% increase in pooled return after the switch**. At the fixed-attempt cut the [B30 break-even calculation](A31-B31/b31-enrich-thresholds.tsv) allows C 231,211 extra units to match Y on acquisition rate, or 687,418 if both also pay for one scan. C spent 446,483 units. That explains why the better rate depends on whether the count is needed.

## Where the two rules differ

Beyond all four shared prefixes, the [pooled comparison](A31-B31/b31-enrich-overlap.tsv) found 61,325 shared rights and 8.420 × 10¹²⁶ shared winners. C alone added 13.101 × 10¹²⁶, Y alone 13.225 × 10¹²⁶, and their union unlocked another 0.072 × 10¹²⁶ by recombination. [Adding C after Y](A31-B31/b31-enrich-switches.tsv) still bought 69,069 permissions and 13.173 × 10¹²⁶ winners.

That last number leaves open how much a fresh Y history would have contributed instead. A useful next test would compare Y followed by another independent Y against Y followed by C. Give both second histories the same fresh seed, common prior purchases and total budget. Measure their added winners once per combined menu.

## Verification

The [6,224,637 attempts](A31-B31/b31-enrich-draws.tsv) yielded 4,862,990 neutral rotations. Of these, 3,635,812 already had both permissions. An [independent pass](../tests/topology_family/b31_enrich_validate.cpp) checks all 1,170,388 single and 56,790 double offers. It reconstructs the source arcs, old and rotated scores, required named splits, donor multiplicities and exposure estimates. The [literal witnesses](A31-B31/b31-enrich-anchors.tsv) additionally reconstruct the first single and first double after attempt 400,000 in each of the twelve histories.

We retained [30,569,624 active and 144,246 dormant B30 permissions](A31-B31/b31-enrich-inventory.tsv), then added 889,063 distinct named splits. An independent pass removed each [packed permission](A31-B31/b31-enrich-packing.tsv) once from the expected set and checked the result was empty. Native repricing and verification used all 31,602,933 splits with the original observations on 297 named tips, unordered children and the charged reference edge. The native witness independently rescored 629.

The [native receipts](A31-B31/b31-enrich-result.tsv) record 48,460,991,823 work units to construct the grammar and 48,921,403,865 to verify it. Each peaked below 2.72 GB. The [verified chart](A31-B31/b31-enrich-scope.tsv) contains 415,722 accepting states and 31,813,929 products. A portfolio enables all physical placements of each purchased permission. There are 889,832 such placements for the 889,063 new permissions. The forward evaluator recovered the full B30 and B31 counts. Every intermediate portfolio lies between them at the same score.

The [62 forward scans](A31-B31/b31-enrich-prices.tsv) cover both boundary counts, 25 purchases, seven intersections, seven unions, fourteen matched-attempt counts and seven previous-budget counts. A winner in both portfolios must use only shared permissions. The [literal control](../tests/topology_family/b31_enrich_literal.py) tested these calculations against exhaustive enumeration on seven variable tips with a fixed exterior. All 25 counts, [seven overlap decompositions](A31-B31/b31-enrich-literal.tsv) and 21 control counts agreed. Of the 10,395 named trees in the complete control, 1,305 required contributions from both arms.

The [endpoint audit](A31-B31/b31-enrich-incidence.tsv) attributes 96.920% of new winners to exactly one new permission, 0.023% to exactly the two additions in a submitted pair, and 3.057% to a different pair or more additions. Of the [permissions offered only in pairs](A31-B31/b31-enrich-standalone.tsv), 80,675 have positive individual gain and 329 have none.

The [combined reply control](A31-B31/b31-enrich-lookahead-index.tsv) found 43,172 distinct submitted pairs and 1,880 selected ties. Of these, [448 admitted both continuations](A31-B31/b31-enrich-support.tsv). The [positive-bound queue](A31-B31/b31-enrich-lookahead-counts.tsv) recovered every exhaustive choice using 31 of the 1,013 extra path prices. It improved 30 cases, raising the net gain of that portfolio by 0.1028%.

## Replay

~~~bash
data=../ogi-phylo-results
bash tests/topology_family/b31_enrich.sh --check \
    "$data/larch3-A31-B31.hrSfmI5A/enrichment" "$data"
bash tests/topology_family/b31_enrich.sh "$build/larch3" "$new_dir/enrichment" "$data"
~~~

The second command requires an existing parent directory and a fresh output directory. It uses C++20 with GMP, the campaign binary and Python for research checks. It reruns both samplers, packed construction, native verifier, portfolio counts, endpoint audit and reply controls. The archived run was acquired in stages. The read-only check validates the [sources](A31-B31/b31-enrich-sources.sha256), [deterministic receipts](A31-B31/b31-enrich-pins.tsv), [previous sampler receipts](A31-B31/b31-enrich-previous-pins.tsv), pairings, charges, purchases, witnesses and price identities. Regenerating the chart and its full forward counts requires a rebuild.
