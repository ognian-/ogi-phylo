# A25 · Choosing the next constraint on d10

[Previous count](A24-proof.md) · [Frozen comparison](../tests/topology_family/a25_order_protocol.txt) · [Replay](../tests/topology_family/a25_proof.sh) · [Integer cuts](A25-modes.md) · [Campaign](A25-B25.md)

At the unrestricted score cap of 628, the upper count of possible named rooted binary trees falls from **9.459883 × 10⁵²⁷ to 3.237357 × 10⁵²⁶**, a factor of 29.221. A25 still leaves candidates in 16 boxes. Whether even one tree attains 628 is open. The constructed [trees scoring 629](B25-enrichment.md) answer a different question.

## Choose a physical question from an inclusion-exclusion expression

A24 ended with 2,667 disjoint addresses on 297 named tips, of which 2,660 have an additional signed indicator. The upper count for an address is the sum of that indicator over physical completions of its required and forbidden clades. An included tree has value one and an excluded tree has value zero. A negative summand cannot be priced on its own.

The [new search](../tests/topology_family/a25_search.py) asks how many surviving trees in a given address display clade $x$. Apply the [local refinement formula](../tests/topology_family/a24_volume.py) to every term and add with its sign. If the total in the address is $m$ and the marginal is $w_x$, choose a variable literal of its signed predicate maximizing $\min(w_x,m-w_x)$. Fall back to the original site clades when no such literal varies. Split the whole expression by requiring or banning that clade. Verify that the two masses are exactly $w_x$ and $m-w_x$. A cell with no available split still receives its scheduled operation.

On each side promote every tested clade with marginal $m$ to a requirement and every one with marginal zero to a ban, using the new side's own mass. Recount to verify equality. Run the fixed-point A19 pressure test on the physical signs, install any unconditional requirements and recompute the order if necessary. Only a proof valid on this side can drop trees here. For a strict price under the additional assumption that all clades in $Q$ are absent, multiply the indicator by

$$
  1-\mathbf{1}[\text{every clade in }Q\text{ is absent}].
$$

An empty successful $Q$ eliminates the side. A failed trial changes nothing. In particular we never install forced clades derived only under a failed temporary premise.

* **T** starts from all still-varying site clades. It uses only arithmetic to prove a mandatory disjunction, trying to remove intervals of expensive candidates first. A failed interval splits in half. The final union is retested.
* **L** buys increasingly large prefixes of the cheapest conditional marginals under sum limits $m/10000$, $m/100$ and $m/3$. It skips duplicates and stops at the first successful certificate. The arithmetic check precedes the LP. Numerical multipliers are proposals. Replay reconstructs the activated rows, fixed coordinates, integer loads and valid scale in the exact signed domain. A strict comparison with 628 is required.

## Matched schedules

The [sealed comparison](A25-B25/d10-orders.sha256) starts each arm independently on the same 96 largest A24 addresses, which carry 78.58% of its upper count. Each of four rounds selects the largest remaining child **within each address** after the last operation. Both sides are charged. The experiment matches depth and initial coverage. The [work ledger](A25-B25/d10-work.tsv) includes pressure calls, trials settled before optimization, actual LP solves, simplex pivots and nonzero multiplier counts. The [prefix table](A25-B25/d10-schedules.tsv) also counts histograms, term-by-target marginals and signed recounts. These are logical requests, some of which reuse cached values.

| Order | Remaining upper on the 96 | Reduction | Pressure calls | LPs | Pivots | Recounts | Terms recounted |
|---|---:|---:|---:|---:|---:|---:|---:|
| TTLL | 1.356299 × 10⁵²⁴ | 5,480.64× | 16,122 | 522 | 68,493 | 1,789 | 7,664 |
| LLTT | 3.833998 × 10⁵²⁴ | 1,938.81× | 14,480 | 612 | 73,572 | 1,631 | 7,076 |
| TLTL | 8.339573 × 10⁵²³ | 8,913.40× | 16,244 | 556 | 70,798 | 1,743 | 7,514 |
| TTTT | 1.093674 × 10⁵²⁵ | 679.67× | 29,346 | 0 | 0 | 1,750 | 7,689 |
| LLLL | 8.299875 × 10⁵²⁴ | 895.60× | 2,180 | 1,257 | 132,410 | 1,612 | 6,642 |

The first trim alone divided the count by 51.50. Opening with an LP gave a factor of 20.36. After four moves **TLTL left the smallest aggregate upper**, 1.63 times smaller than TTLL, 9.95 times smaller than LLLL and 13.11 times smaller than TTTT. It used fewer LPs than LLTT and LLLL, and more pressure calls than both. The two work measures count different operations.

The [sensitivity check](A25-B25/d10-stability.tsv) is retrospective. TLTL won on total remaining mass even after omitting any one of the 96 addresses or any one of the nine boxes. Yet it won only 17 addresses individually. It beat TTLL on 47 and lost on 49. Against LLTT the split was 36 to 60. Predicting how much will remain in the largest regions is a different target from winning the most comparisons. Removing all 23 independently excluded addresses kept TLTL first on the remaining 73, including each single omission. These are sensitivity tests on the same panel.

The [next-step comparison](A25-B25/d10-next.tsv) controls the entire first trim, the current physical branch and the next pivot. The next LP left 3.248436 × 10⁵²⁵ trees against 4.198233 × 10⁵²⁵ for the next trim. It won 74 of the 96 comparisons, including 24 of 34 in box 43 and 20 of 30 in box 46. The [paired endpoints](A25-B25/d10-paired.tsv) measure how often each complete schedule wins in the same address. Box zero in the small summary tables denotes the total.

## Additional work beyond the comparison

The [outer search](../tests/topology_family/a25_exterior.py) treats the next 384 A24 addresses separately. It first obtains a mandatory union by arithmetic. Take the members in decreasing estimated mass and give each of the first four a separate domain requiring that member and banning all earlier ones. On that domain propagate once to a fixed point and try two omission prefixes. Here scheduling uses counts with the bans relaxed, which are cheap. Necessity proofs and the surviving counts restore every ban. Preserve all remaining members in a single unpriced union conditional on having skipped the first four.

This improved **382 of 384** addresses and reduced the [combined exterior count](A25-B25/d10-exterior.tsv) by **7.79×**. None vanished entirely in this step. There were 13,881 pressure calls in total. Of 1,213 price trials, 162 were settled before an LP was required. The remaining 1,051 took 148,591 pivots and supplied 923 strict answers. These figures are separate from the five-arm comparison.

The [integer study](A25-modes.md) tests earlier conflicts, one-step integer cuts and their reuse as premises. It excluded 183, nine and five original A24 addresses respectively. Within the first 96, 23 were excluded. On their own the 197 closures account for 17.25% of the earlier count. A closure can overlap a substantial reduction from a different experiment.

## Reconcile the proofs

The [assembly](../tests/topology_family/a25_assemble.py) uses the complete replayed covers. Within each original address take the arm with the smallest total surviving count, breaking ties by total term count and then name. Keep its explicit children. For each other arm add its disjoint sibling indicators to obtain its whole cover, then intersect that cover with each surviving child. Cap a trial product at 4,096 pairs of terms and an installed intersection at 96 surviving terms. A skipped product keeps the previous upper. Use a smaller expression on a tie. The result is a retrospective intersection of all the paid proofs. It cannot be attributed to a single schedule.

Choosing retrospectively by address takes the 96-region count from TLTL's 8.339573 × 10⁵²³ to 2.893310 × 10⁵²³. Intersecting the schedules reduced it again to **3.516342 × 10⁵²²**, 8.23 times smaller than the per-address minimum and 23.72 times smaller than TLTL. All 96 improved over their own best single schedule. No parent vanished in this intersection. It considered 826,157 term pairs in attempted products. The caps caused 120 skips.

| Cumulative stage | Whole d10 upper at 628 | Removed at this step |
|---|---:|---:|
| A24 | 9.459883 × 10⁵²⁷ | |
| Intersected first 96 | 2.026526 × 10⁵²⁷ | 7.433356 × 10⁵²⁷ |
| Also search next 384 | 3.883428 × 10⁵²⁶ | 1.638184 × 10⁵²⁷ |
| Transfer 183 exclusions | 3.237359 × 10⁵²⁶ | 6.460691 × 10⁵²⁵ |
| Add nine one-step exclusions | 3.237358 × 10⁵²⁶ | 5.040077 × 10⁵¹⁹ |
| Add five chained exclusions | **3.237357 × 10⁵²⁶** | 1.639330 × 10⁵²⁰ |

Only **0.683%** of A24's original upper disappeared at the three exclusion steps after overlap. The original 96 parents now contribute 0.0108% of the final count. The next 384 contribute 66.04% and the rest supply 33.95%. The largest live addresses have changed substantially. The first 16 by the new count carry 42.36% and the first 96 carry 67.96%. Boxes 43 and 46 together still carry 80.05%.

**Where to stop repricing.** Holding the exterior search and the exclusion list fixed gives the [overall count after each prefix](A25-B25/d10-impact.tsv). Along TLTL the 96 original regions have 29.38%, 8.81%, 1.69% and 0.229% of the respective totals. The corresponding whole-dataset reduction factors are 20.64, 26.65, 28.73 and 29.16. Even deleting all 96 completely would give only 29.2242× at the same exterior count. This diagnostic uses the known endpoints of the other experiments. It neither reallocates saved work nor establishes an optimal stopping rule.

This suggests reranking **all** regions after a short initial pass. Freeze each schedule before testing it on the new ordering. Price gains in remaining tree count per unit of work. Keep separate budgets for removing many candidates and for closing the last surviving region of a box. Their priorities can disagree.

The [per-address portfolio](A25-B25/d10-portfolio.tsv) retains all 96 starting counts and five endpoints. The [panel summary](A25-B25/d10-panel.tsv) records product work, skipped intersections and post-exclusion volume. The [global ledger](A25-B25/d10-frontier.tsv) applies the panel, exterior and three disjoint sets of exclusions sequentially. Every exclusion is keyed by its original box, piece and path. The exact disjoint union of the three licensed lists must equal the supplied exclusion list. Remove only still-live descendants. We never subtract the same count twice. The [by-box](A25-B25/d10-boxes.tsv) and [concentration](A25-B25/d10-concentration.tsv) tables use the final signed counts.

The next round needs all three files in the local proof archive, `leaves-17.tsv`, `origins-17.tsv` and `filters.tsv`. Of the 2,761 final regions, 2,758 have signed expressions with a total of 19,371 terms. An origin names the A24 parent. Suffixes after a colon record the physical split path. A dash in the filter column indicates a complete physical cell. Every other row has a signed expression at its own address. The assembly reloads the files, compares the full expressions, independently counts physical resolutions and verifies the clipped counts. Cached results require exact equality of both the physical signs and the entire indicator.

## Computation and checks

The [optional C++ input path](../tests/topology_family/a25_bans.cpp) converts five 64-bit words per mask to ordered widths and containment and overlap relations. The two A23 recurrences depend only on this graph and the number of children. Separate caches compare the entire labelled graph, including edge directions, before reusing a result. The ordinary A23 library continues to work. A test on the first two starting addresses of TTTT gave identical full traces, leaves, origins and signed expressions with and without the new path.

[Literal controls](../tests/topology_family/a25_guards.py) embed all 945 six-tip trees as one mandatory clade in the 297-tip convention. They check physical splitting, promotion, the full signed intersection, a five-member compulsory union with its unpriced tail, and six invalid assemblies. Earlier controls additionally compared 512 hierarchies, 512 local counts, 12,288 ordinary marginals and 16,072 signed ones. The matched policy and integer studies require their respective receipt replays for proof authority. A digest check alone verifies correspondence with the recorded files.

The [independent balance check](../tests/topology_family/a25_balance.py) reads only the stored integers. It starts from the 2,667 A24 origin counts, applies the two ordered panels and the disjoint exclusions, and compares every stage. It then sums coefficient times term size per final signed address and groups the surviving counts by their original parents. This is a separate accounting check. Verifying each term size and licensing each exclusion require the respective proof replays.

The [mutation test](../tests/topology_family/a25_balance_test.py) rejected a missing stage, a duplicate panel entry, a missing exclusion, an exchange of two origin labels and a reversed coefficient. The exchange preserves the grand total.
