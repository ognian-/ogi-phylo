# R16 · Forecasting which inequalities survive repricing

**The d1 union has an exact packing optimum of 10,999.** Even admitting every distinct inequality in both R15 menus cannot improve its finite relaxation. In the compact d10 searches, direct disagreement on previous assignments was a useful predictor of subsequent disagreement. The spectrum helped occasionally when breaking ties on previously unseen violations. These experiments supply no production selection rule or new tree bound.

The [protocol](benchmark-r16-forecast-plan.md) was fixed at 15:16:01 UTC before reading the R16 outcomes. The [planner](benchmark-r16-forecast.cpp) was pinned at 15:18:39. The union fit ran during implementation. Its outcome was withheld from the planner. The d3 and d4 continuations were produced independently. These are familiar datasets and repeated branches from common parents. Repeated appearances of rows are correlated prediction opportunities. R15 scores are retrospective. All reported packing values are for finite banks. Tree lower bounds require independent proof verification.

## An exact counterexample to exclusion on d1

[R15](R15-contacts.md) established separate exact optima for the mixed and complementary menus. Each final bank contained 27,432 inequalities and cut many of the other arm's prices. We verified identical opening histories and extracted exactly 280 distinct complementary coefficient and right-hand-side vectors absent from the mixed bank. The new full union thus contains 27,712 rows. We mapped every old and new row back to its source. We held the opening R15 mixed checkpoint, basis, verification and work cap fixed for [four native append runs](../docs/atg/origins/r16-forecast-d1.tsv). Every run passed a separate source-and-proof replay. For each, the offline R15 proposer recovered rational prices with the exact charge of the checked feasible packing, 21,998/2. The [C++ audit](benchmark-r16-forecast-union.cpp) recomputed all nonnegative prices, signed constraints, objectives and cross-menu exclusions using integer arithmetic.

| Slate | Added | Work, billions | Of 280 remaining violated after fitting | Direct rows violated | Near rows violated |
|---|---:|---:|---:|---:|---:|
| Original mixed | 0 | – | 152 | 64 | 62 |
| Direct | 64 | 37.915 | 75 | 0 | 22 |
| Near-slack spectral | 64 | 35.654 | 82 | 27 | 0 |
| Near-slack spectral with targeted prices | 64 | 37.674 | 76 | 27 | 15 |
| Entire union | 280 | 59.017 | 0 | 0 | 0 |

Outer checking added 0.361 billion units per invocation. Thermal throttling and shared CPU time varied substantially. These costs measure the producer's work counter. The direct and near-slack lists each cut the other's newly fitted optimum, but the union cover escapes both. By inclusion, every intermediate subset has optimum exactly 10,999. This settles a stronger question than testing each subset separately. The [complete price cross-check](../docs/atg/origins/r16-forecast-exact.tsv) includes every shortlist.

The [targeted exchanges](../docs/atg/origins/r16-forecast-d1-attempts.tsv) reduced direct's 64 violations to one at the same repaired cost. The final obstruction was a three-site row on zero-based coordinates 3610, 5995 and 7453. The near-slack list fell from 62 violations to two. The numerical refits then found the exact escaping prices above. We reran nomination with the direct and near-slack covers appended, yielding [27 price columns](../docs/atg/origins/r16-forecast-d1-panels.tsv). This third panel used neither the 280-row fit nor the fit on the targeted near-slack list. Its near-slack list cut 27 rows against the direct cover and 19 against the first near-slack cover, but only two against the withheld targeted near-slack cover, and zero against the union cover. We assessed these reranked lists by the common exact optimum and did not spend another LP to identify their particular optimum prices.

## Matching policy and price construction

The input boundary is the previous history through a completed fit plus the pending row descriptions. The planner seals choices before outcome scoring. It starts with the R15 repaired price, at most 16 shuffled alternatives and exact checks of nonnegative coordinates and every signed inequality. The common site total is preserved. For each of four provisional lists it then tries two new directed exchanges. Each has two passes. Recompute the positive deficits, accumulate the pressure on each coordinate and direct a donor toward a higher-pressure coordinate permitted by a restrictive old row. Check every affected old signed inequality. An occurrence transfer can also transfer site price to keep the corresponding bridges feasible. Keep a distinct price only if the total positive deficit decreases or the same deficit is spread over fewer violations. An unsuccessful exchange gives no evidence that a better price cannot exist.

For decimal sibling prices we allow a fixed extra 10⁻⁷ over the opening repaired cover. We pad all vectors to that common cost on a site absent from every candidate and recheck all constraints. Padding leaves all menu deficits unchanged. The actual upper bounds use unpadded repaired covers. Exact d1 comparisons use separate rational witnesses, unpadded.

The 64 slots prioritize incidence, then shapes. Direct uses decreasing inherited signed deficit, with enumeration order for ties. All challengers preserve half of each family's direct list and use outsiders for the rest, preserving more if outsiders run out. The displacement control takes those next in direct order. Joint greedily maximizes the sum of positive deficits over prices, divided at each price by one plus the total selected positive deficit there. Spectral multiplies the same score by one plus bounded leverage. The columns for leverage are positive deficits, or signed margins clipped at ±0.25 for the near-slack variant. Center within each row and remove the contributions of a constant, opening deficit, family, width and mean log degree. Keep up to three leading residual modes with ties and map leverage to its ratio to leverage plus the row average. Each policy gets an ordinary and a targeted panel. The fixed displacement is deliberately strong. Poor results can reflect the cost of giving up half of a useful direct list.

## A new pair that the lists missed

The new d1 support menu was outside the initial roster. We checked it after learning of its improvement. Its R15 complementary parent has the same 10,999 optimum. The 2,514 new rows took the [finite optimum to exactly 11,000](../docs/atg/origins/r16-forecast-control.tsv). One new primitive, `p26361`, received payment. It pairs sites 432 and 560, carries right-hand side 1, and received weight 1. No inherited cut uses the incoming rows. The final packing thus transfers unchanged to the old bank plus just this pair. The exact final cover transfers as well, so the pair alone is sufficient. Necessity remains open. Both sites were saturated at the opening. The packing had to change earlier payments.

All eight frozen lists missed the pair. Among 2,492 shapes it ranked 1,225 by inherited deficit, with 1,208 strictly ahead and 501 tied. Even restricting to the 1,388 pairs it ranked 250. Its best rank across the 25 prices was 69 among pairs. Yet its deficit remained **exactly one** at every price, including the two R15 exact covers. Across all 27 prices, 485 pairs had strictly positive deficits but only 68 were identically one. This matters because the opening deficit and the stability of that deficit imply different rankings.

| Price filter applied to pairs | Pairs with deficit exactly one throughout | Position of the payee in enumeration order |
|---|---:|---:|
| Opening only | 500 | 16 |
| Opening plus 16 exchanged prices | 131 | 4 |
| Including targeted exchanges | 80 | 2 |
| Also including both exact optima | 68 | 2 |

This [stability filter](../docs/atg/origins/r16-forecast-rank.tsv) was chosen after learning the payee. Even the opening-only filter would have found the pair. Test a small prospective quota for these rows next, and investigate feasible rerouting of the old payments behind their zero-priced endpoints. Compare against pairs in ordinary menu order and the opening-only filter.

The separate portable run reached its limit. We used its **unpriced menu only**. All control rows are present along with 64 extra inequalities. The exact [complementary and union prices](../docs/atg/origins/r16-forecast-comparison.tsv) violate 31 and 32 of these, with 31 in common. The new exact 11,000 price still violates [30](../docs/atg/origins/r16-forecast-violating.tsv). These exclusions supply no positive lower bound on the benefit of the extra rows.

## The d4 shortlist with more payments bought less

After four separator calls on the same d4 opening, 21 of 512 new incidences received payments. Direct caught eight. The near-slack spectrum on the targeted panel caught ten, including eight from outside the direct list. It retained 1.44019060 of the 2.92470210 units of mass against 1.12938839 for direct. On the regular panel its counterpart found five. The best counterexample to direct in the targeted panel cut the number of direct violations from at least 59 to 20. The corresponding minimum for the targeted near-slack list was 34. This made a useful case for checking what those measurements actually bought.

Both [matched subset refits](../docs/atg/origins/r16-forecast-paired.tsv) used the same R15 d4 tail checkpoint and executable. Each restored its basis and appended the selected 64 entries from the same prospective batch. We chose the pair to reprice after seeing payment counts. We recomputed all signed packing capacities and dual inequalities at the resulting prices, and replayed each serialized proof with source and proof only.

| Selection | Paid on refit | Verified charge | Finite gain interval, rounded outward | Tree lower bound | Work, billions |
|---|---:|---:|---:|---:|---:|
| Direct | 7 | 11049.24411917 | [0.79609534, 0.79609768] | 11,050 | 20.026 |
| Targeted near-slack | 13 | 11048.72792450 | [0.27990067, 0.27990306] | 11,049 | 18.618 |

Outer checks added around 0.842 billion units each. The 400-billion work allowance and 4 GiB limit were common. Direct's feasible charge exceeds the entire other bank's checked price cap by **0.51619229182**. The second policy lost despite more positive payments, higher retained mass and more surviving violations. Conversely, on d3's four-call batch the targeted joint policy recovered 22 of 34 payees versus direct's 21. The targeted spectral policies both recovered 19. We did not reprice these d3 challenger slates.

### How expensive is omitting a payment?

[All lists](../docs/atg/origins/r16-forecast-scores.tsv) have a lower endpoint on the attainable gain. Delete omitted positive additions from the full solution, retain the stronger of this and the old packing, and subtract the repaired old upper bound, flooring at zero. This uses all signed capacities. It yields zero for both datasets' four-call menus even when repricing succeeds.

As an exploratory extension, the [occurrence transfer audit](../docs/atg/origins/r16-forecast-support.tsv) moved each omitted incidence payment to the strongest allowed row or pair of rows whose disjoint occurrence sets fit within the omitted set. Every incidence term must be positive with coefficient and scale one. We retain all old cuts, avoid introducing any omitted additions and recompute every signed capacity. This restored a positive gain on all eight d3 lists, including at least 0.45878 for direct and 0.67193 for the targeted joint list. It still failed to establish a positive gain for d4. This tests feasible transfers of one observed packing. It cannot order the optima of the lists.

## All prediction opportunities

The prospective comparison covers every new unfiltered batch at depths 1, 2 and 4, seven per dataset. Two d4 batches have at most 64 choices. Their policies coincide. The R15 comparison includes all 16 regular d3/d4 growth batches. Its mixtures of shapes and incidences differ from R16. The strong direct control prioritizes all incidences regardless of deficit before filling unused places with shapes.

| Selection | R15 hits / 114 | New d3 / 103 | New d4 / 56 | New total / 159 | New hits outside direct | New batches with a strict retained gain / 14 |
|---|---:|---:|---:|---:|---:|---:|
| Direct | 85 | 71 | 38 | 109 | 0 | 8 |
| Next in direct order | 70 | 67 | 35 | 102 | 15 | 5 |
| Joint | 71 | 66 | 36 | 102 | 15 | 5 |
| Spectral | 71 | 66 | 35 | 101 | 14 | 5 |
| Near-slack | 71 | 68 | 35 | 103 | 16 | 5 |
| Targeted joint | 71 | 69 | 39 | 108 | 21 | 5 |
| Targeted spectral | 71 | 66 | 36 | 102 | 15 | 5 |
| Targeted near-slack | 71 | 66 | 40 | 106 | 19 | 5 |

All [112 directed attempts](../docs/atg/origins/r16-forecast-attempt.tsv) produced distinct improved covers on the new panels. The [exchange ledger](../docs/atg/origins/r16-forecast-panels.tsv) records 1.212 billion coefficient visits during transfer attempts on the shuffled panels and 0.434 billion more on targeted panels, excluding setup, scoring and verification. Across 14 separate processes the planner took 71.6 wall seconds, including prefix loading and diagnostics. Every prospective list cut every sampled price. Binary exclusion still saturated. The closest challenger found 21 paying rows beyond direct but displaced 22. In the next test give those candidates a separate expansion allowance, and use feasible substitutions or a second pricing step to compare against the same allowance in direct order.

## Across sibling compact searches on d10

The [sibling protocol](benchmark-r16-forecast-branch.md) uses actual integer assignment slacks on a fixed bank. At rejection number s, the active mask is known. Each arm can use its own and its siblings' earlier rejections through s−1. This simulates a barrier across the four searches. We evaluate candidates only among currently omitted rows. Identical full signed columns count once. The method ignores the current target slacks until all orders are fixed. It cannot lower the proof standard or skip full survivor checks.

We compare physical order, last normalized margin, prior frequency of positive violation across distinct columns, and combinations of these. To break ties spectrally, regress out the constant, last margin, count, normalized right-hand side and log divisor. Compare positive violations and signed margins clipped at ±1. The [column audit](../docs/atg/origins/r16-forecast-columns.tsv) counts overlapping supports and the [event ledger](../docs/atg/origins/r16-forecast-prediction.tsv) records first positions and hits. A fresh row has never been violated in any earlier observed column. First-hit means and reciprocal ranks exclude targets with no eligible positives.

On the held bank, 18 predictions included 133 positive appearances. Only 16 were fresh. The distinct historical columns had 114 positive overlaps among 314 pair appearances, compared with 314 overlaps when also counting margins strictly above −1. These totals count pairs again at later decisions. Prior count followed by last margin found the first violation after 23.6 omitted rows on average, versus 223.7 in physical order. Last margin alone had the best mean reciprocal rank, 0.366. Adding near-slack leverage after count and margin found 119 positives in top-64 lists versus 118 without it, but worsened the mean first position to 98.8. Restricted to fresh candidates the tie-break found four of 16 at 64 versus two by last margin. The four targets with fresh positives all came from the all-violations and diverse arms at rejections two and three. These are too few to establish transfer.

On the assisted historical bank there were 16 predictions with 13,958 positive appearances. The last direct margin found a violation first on 15 predictions. Its sole miss was the second all-violations rejection, where the first hit came at 226. Across 610 pair appearances, 598 shared positive support and 610 shared near-tight support. This differs markedly from the diagonal Gram matrix for one search that admits every violation.

**The first few fresh hits are worth a follow-up.** The fresh-only historical evaluation had 15 targets with positives. Last margin followed by near-slack leverage found six fresh violations at eight, across four decisions. Three were at rejection four of the first-hit arm, then one each at rejections five and six there and at rejection six of the light arm. Last margin alone found none at eight. Both found 62 at 64. The mean reciprocal rank improved from 0.027 to 0.126. The [full breakdown](../docs/atg/origins/r16-forecast-summary.tsv) includes contrary evidence. Near-slack leverage without the last margin found only 49 at 64. With all candidates eligible, direct reuse of recent violations was very strong. No new assignment order was executed here. The next test should split a small repair batch between recurring and previously unseen violations, compare against the same split with physical tie-breaking and count the changed search through verification.

## Reproduction and limits

The [archive](../../ogi-phylo-results/larch3-r16.ukqoVen2/forecast/) includes the forecast sources' digests, frozen inputs and choices, the exact d1 witnesses, the paired native outputs and the replay records. Fixed-grid price numerators use 10¹¹. In the score table, payment and full charge numerators use `full_d`, the retained charge uses `feasible_d`, and the old charge uses `old_d`. Decimal gain columns are for convenience. Use integer columns for exact comparisons.

The [offline driver](benchmark-r16-forecast-replay.sh) rebuilds the C++20 programs, regenerates choices, recomputes all outcome tables and compares them with the published numbers. It uses Bash, coreutils and GNU awk with multiprecision support for the exploratory pair ranks. No new LP or price proposal is required. Choose an available core in place of 4. The archives supply the recorded native histories and proof files.

~~~bash
A=$HOME/github/ogi-phylo-results
E=$A/larch3-r15.yQd8R5mf
S=$A/larch3-r16.ukqoVen2
P=publication/benchmark-r16-forecast
D=$(mktemp -d)
"$P-replay.sh" "$E" "$S" 4 "$D/results"
~~~

The original experiments used the R15 installed native executable. To repeat the four d1 interventions and both d4 refits, use another scratch directory. The optional reconstruction step runs the archived R15 Node.js proposer. Only the integer checker decides whether a witness is valid. The row exporter's `offers.tsv` is a catalogue stream with an invalid-denominator frame separator for the proposed rows. It contains no union fit and is never read as a completed history.

~~~bash
W=$D/results
U=$D/native
mkdir "$U"
cp "$W/nominate" "$U/"
"$P-union.sh" "$E" "$U/union"
(cd "$U/union" && ../nominate OLD.tsv BATCH.tsv &&
 sha256sum ../nominate OLD.tsv BATCH.tsv *.txt prices.tsv panels.tsv attempt.tsv > choices.sha256)
for arm in all direct near attack-near; do
    "$P-fit.sh" "$E" 4 "$U/union" "$arm" "$U/$arm"
done
"$P-escape.sh" "$U" 4 "$U/escape" direct near
"$P-exact.sh" "$E" "$U" 4 "$U/audit" generate all direct near attack-near
"$P-refit.sh" "$E" "$W/cases/r16-d4-4-1" "$W/measure" 4 "$U/d4"
~~~

The test script reproduced every decision through event three with later records removed. It rejected a truncated trace, a positive deficit on an active row, a changed exact price, a missing complementary inequality and a negative panel coordinate. The prospective scores, native subset comparisons and sibling forecasts were run as separate commands. The combined replay driver packages those commands for convenience.
