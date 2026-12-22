# B20 · Joint split acquisition and incremental exterior repricing

22 December 2026 · [A19 baseline](A19-enrichment.md) · [Context audit](B19-contexts.md)

**The expanded menu contains $9.077030269966364\times 10^{123}$ distinct named trees at 629.** A19 third contained $5.115343870430189\times 10^{123}$. The objective includes the fixed reference and all 297 named d10 tips. This is a result about constructed trees. Unrestricted optimality at 629 and completeness of the family remain open.

## A paired purchase

The [research driver](../tests/topology_family/b20_enrich.cpp) draws separated rotations using A19’s physical path generator on third. It starts with raw states because a quotient class can include several physical Fitch responses. For each draw it prices the original, either endpoint alone and both edits simultaneously, with identical untouched subtrees and the same exterior. Each price includes a check on the old accepting context. No hypothetical cross-site combination can purchase a split.

The fixed seed and 1,800,000 draws produced 58,709 purchases. Each selected pair has prices at most 630, at least one unavailable split at each end and no split already purchased. Repeated use of an old split is allowed. A purchases the 80,763 new splits for the first endpoint and B the 90,112 for the second. The split sets are disjoint. Of the selected pairs, 19,163 have joint physical price 629 and 39,546 have joint price 630. Just 43 have both single prices and the joint price at 630. Both arm menus have complete operands even when the new intermediate span is absent in third. These arms deliberately separate endpoints. They do not form randomized equal-cost comparisons. [Proposal counts](A20-B20/b20-prices.tsv) include rejected draws among the physically evaluable proposals.

Repricing uses the much smaller [A19 third accepting quotient](A19-B19/b19-enrichment.tsv) as a proposal list. Whole-context minimization preserves each named split. The native loader discards state IDs after decoding, ignores the claimed multiplicities and makes every supplied child split available in every compatible context. Reprice the original, A alone, B alone and A plus B over exactly those menus. The full union has 4,490,396 named splits. Its cold restricted chart evaluates 5,100,666 child products and keeps 314,103 states with 4,507,003 accepting products.

## Distinguishing genuine joint gains

The [independent audit](../tests/topology_family/b20_enrich_audit.cpp) synchronizes old and new named splits to count the intersection. Its second calculation labels each product by membership in the original menu, A or B. At each product, combine left and right occurrence flags by Boolean OR with the local flag, multiply exact named inside counts and add into the resulting bin. The unique named split decomposition means each tree enters exactly one bin. Each bin sums over all accepting states before comparison. At equal optimum this also measures both omission controls directly.

A tree using both colours need not use the two ends of the **same** proposed edit. To test that stronger statement the auditor takes the first purchased pair with a physical price of 629 and tracks each missing split of this pair separately through all products. The corresponding witness contains them all. For conditional activation, compute Boolean outside reachability with only one arm enabled. An acquired split is activated by the opposite arm exactly when some complete joint winner contains it and no one-arm winner can contain it. This property is per split. Its counts cannot be added to obtain numbers of trees.

The [old-by-new product](A20-B20/b20-product.tsv) retains every prior tree. There are $3.96168640\times 10^{123}$ additional trees, **77.45% growth**. The [four bins](A20-B20/b20-attribution.tsv) give a more precise account of the effect.

| New split types required by a tree | Named trees | Share of gain |
|---|---:|---:|
| Neither | $5.11534387\times 10^{123}$ | — |
| A only | $1.02265907\times 10^{123}$ | 25.81% |
| B only | $2.43074188\times 10^{123}$ | 61.36% |
| Both | $5.08285455\times 10^{122}$ | 12.83% |

The [split test](A20-B20/b20-activation.tsv) gives a useful negative result. All 58,839 winning A splits and all 35,646 winning B splits can occur in their respective one-arm menus. **Zero** split types individually need the other arm for activation, yet 12.83% of the gain consists of trees requiring both. The [same-package test](A20-B20/b20-paired.tsv) requires the two fresh splits in purchase 2, using zero-based purchase order. Exactly $2.82717109\times 10^{114}$ winners contain both.

A multiplicative control helps interpret the scale. Let $n$ count the starting trees and $a,b$ count the two one-arm gains. Applying the same relative effects independently predicts joint-only mass $ab/n$. The observed joint-only mass exceeds this by **4.60%**. The full union is only 0.247% above the resulting prediction $n+a+b+ab/n$. This is an exploratory descriptive comparison, with no randomized independence premise. A future acquisition policy could test the residual above this control when choosing compatible partners. A binary test of whether a split ever appears would miss all of this movement.

Rebuilding the two omission menus from scratch gives $6.13800294\times 10^{123}$ winners for A and $7.54608575\times 10^{123}$ for B. These counts match the independently computed bins exactly. A [literal named tree](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/enrichment/same-package.pb) with both mandatory splits passed Sankoff and literal protobuf repricing. Independent grammar recognition accepts this tree in the union and rejects it in both one-arm charts and the original family.

### A split can outlive its original offer

Colour the new splits again by the quoted joint price of the exact path that bought them. This is well-defined because the purchases are disjoint in their new splits. The [cohort audit](A20-B20/b20-cohort.tsv) attributes 48.69% of growth to neutral offers alone, **36.94% to 630 offers alone**, and 14.37% to mixing both cohorts. In particular, deleting all splits introduced by the 630-priced paths would remove 51.31% of this gain. Many of those offers have a neutral individual endpoint. This calculation measures removing the paired purchase as a whole.

For each package ask whether its entire set of two to four missing splits co-occurs in at least one actual winner. Reject immediately if any required split is absent. Otherwise pass each unsatisfied obligation to the uniquely containing child or reject the production if neither child contains it. A match to the current production discharges that obligation. Every reached state has exactly the obligations whose parent spans it contains. This makes the memoization by state valid for a fixed query. If one required split encloses the others, start at all accepting states of that span. Any such state has a real exterior. Otherwise start at the root.

The [compatibility audit](A20-B20/b20-compatibility.tsv) confirms every one of the 19,163 neutral purchases can occur as a unit. Of the 39,546 bought at 630, 39,348 lose at least one split. The [individual queries](A20-B20/b20-uphill.tsv) cover all 198 remaining uphill offers. **190 can co-occur and 8 conflict despite every split appearing individually.** Every query finished within the work limit. The first successful case is [purchase 252](A20-B20/b20-uphill-paired.tsv). Its three missing splits occur together in $1.13560187\times 10^{117}$ accepting trees. A [reconstructed example](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/enrichment/uphill-package.pb) costs 629 and passes the same independent membership, Sankoff and literal pricing checks. A successful package query constrains the purchased splits. The winning tree may have a different exterior and different internal trees at unchanged subclades.

The [single endpoint controls](A20-B20/b20-endpoints.tsv) limit this interpretation. Every one of the 190 successful 630 offers has one neutral endpoint on the sampled path. Of those, 73 had the neutral endpoint on the left and 117 on the right. All 43 offers priced 630 individually on both sides lack at least one winning split. These data support admitting uphill partners to neutral proposals. They leave the usefulness of buying two uphill partners together unresolved.

## How to update a restricted chart

Use `symbolic-topologies --source TREE.pb --menus FILES --compact --update-menu --out DIR`. Check with `verify-symbolic` and `--result DIR`. A menu list starts with a complete named grammar. Each following file **adds** a grammar or a set of named splits. Every prefix must be priceable. The option remains separate from adaptive acquisition and accepts one iteration. The last prefix produces the usual restricted grammar and a physical tree. `menu-updates.tsv` records every prefix. To remove alternatives, rebuild from the corresponding list. No persistent cache is trusted across processes.

1. Propagate possible [site masks](../src/topology_family_restricted_menu.inc) before pruning by price. A newly attainable inside mask must arise on a new split or from a new child mask. An exterior mask can also arrive from an enlarged parent exterior or from a changed sibling. Visit spans in increasing order for insides, then decreasing order for exteriors. Use every new alternative, including those currently above the best price.
2. Rebuild the local restricted price signature whenever its exterior domain grows. Recompute all candidate products at each directly changed span, each changed exterior and every span whose child response list changed. This step starts from named splits. Old tied rows alone cannot recover candidates that a larger exterior can newly distinguish.
3. [Reuse IDs](../src/topology_family_reprice_update.inc) only when the entire ordered list of retained raw representative profiles and costs is identical. Reattach the newly priced child products and replace their restricted charges. A parent then receives exactly the same ordered vectors as on a full rebuild. An identical count or previously identical restricted signature is insufficient.
4. Redo the accepting traceback and exact inside multiplicities for all reachable rows. A stable ID can now point at an appended child, so traceback follows descending span order. Recompute counts in ascending order. This prevents a local reuse decision from hiding changed descendant languages.

The storage is append-only during a run. Superseded rows remain allocated. The guarded arena, arithmetic limits and work meter apply to the entire sequence. This implementation trades memory for reusing price computations. It still visits the menu and recomputes accepting counts.

The [five-tip control](../tests/topology_family/b20_enrich.cmake) uses A, A, C, C, C against a fixed A. Two resolutions of the first three leaves cost one and return different masks, A and AC. Initially their only exterior test is AC. Attaching the two C leaves in series makes an exterior C attainable. The previous quotient must split although the interior productions are unchanged. Exactly three trees now tie at two. A duplicate update performs zero price joins. [Seeded controls](../tests/topology_family/b20_enrich_controls.py) compare 96 edited prefixes to fresh ordinary and compact solutions. They cover 12 strict improvements, 19 same-price growth steps and 200 exterior-only invalidations. All restricted grammars and physical witnesses match the corresponding cold runs byte for byte.

| Prefix | Directly edited spans | Enlarged inside | Enlarged exterior | Exterior only | Repriced | Stable after repricing | Untouched |
|---|---:|---:|---:|---:|---:|---:|---:|
| A after third | 71,568 | 206,940 | 219,228 | 66,548 | 258,263 | 235,833 | 65,521 |
| B after A | 65,868 | 305,895 | 297,430 | 32,782 | 325,837 | 292,679 | 24,839 |

The domain columns are overlapping sets of internal clades. Exterior only means the exterior grew while the local production list and inside mask domain both stayed fixed. The large count makes invalidating only ancestors of edited productions unsafe. Stable means new backpointers can reuse the previous representative IDs. It does not imply the old and new named languages coincide.

The final menu update evaluates 5,039,449 child products, just 1.20% fewer than a cold union build. It still visits almost the entire pricing chart. There is a large gap between changed exterior **test domains** and changed **representative lists**. A follow-up should propagate site-level change masks and retain a checkable upper envelope of discarded response differences. Skip a price join only if that envelope proves all new exterior tests preserve the ordering and all ties.

Against three independent builds of third, third plus A, then third plus A and B, charged work falls **26.13%** from 32,904,072,764. Child products evaluated fall only **2.87%**, from 14,039,534 to 13,637,250. Shared input handling and final-only materialization contribute to the observed work reduction. A user who only wants the final chart can still do a single cold solve.

The entire sequence used 24,304,682,724 charged units and 1,821,809,122 peak bytes. Native replay used 24,399,368,904 units and 1,821,809,446 bytes. A single final cold solve used 11,515,188,750 units and 849,897,125 bytes. The sequence produces counts at each prefix and one final chart and witness. The work per prefix in the update ledger measures pricing, traceback and count checks. Whole-command meters additionally charge file loading, split insertion and artifact handling. Recalculation entries in the final batch row reflect only the last step. Wall time varied with shared-host contention and thermal throttling.

## Reproduction

The native path requires only the normal Larch3 build. The separate research checks use Python with assertions enabled and a C++20 compiler with GMP. Supply the executable and a new directory. The third argument defaults to the sibling results archive.

```bash
tests/topology_family/b20_enrich.sh /absolute/path/to/larch3 NEW_DIR "$HOME/github/ogi-phylo-results"
```

[Run directory](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/enrichment/) · [Artifact hashes](A20-B20/b20-pins.tsv) · [Native counters](A20-B20/b20-meters.tsv) · [Updates](A20-B20/b20-updates.tsv)
