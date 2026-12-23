# A26 · What to do with the next proof operation on d10

[Campaign](A26-B26.md) · [A25 frontier](A25-proof.md) · [Integer cuts](A26-modes.md) · [Prior allocation experiment](../../ogi-phylo-results/larch3-strassen-xlii-xliii.QQbBzDMh/price/README.md) · [Replay](../tests/topology_family/a26_proof.sh)

## Two allocation problems

A25 left 2,761 disjoint physical regions at the unrestricted cap of 628. Each specifies required and forbidden clades on the 297 named tips. Almost all carry an additional signed indicator of allowed completions. A proof action must preserve every tree scoring at most 628. Each count is a sum over complete physical trees, even when individual terms have negative coefficients.

The [main experiment](../tests/topology_family/a26_queue.py) starts at this exact frontier. At each step choose an eligible original region by total remaining count. Inside the region take the largest living child. Use the [A25 marginal split and propagation](A25-proof.md) and pay for both sides including failed trials. One T operation trims a mandatory disjunction by arithmetic. One L operation prices successively larger omission sets with an LP. Every premise and multiplier is checked with integers. The fit proposes receipts. The integer replay decides what can be removed.

* **Live** reorders after each operation, allowing four visits per original region in the order TLTL. **Batch16** visits 16 distinct regions before refreshing. Equal counts are resolved by initial rank. **Breadth** buys one T on each of the top 192.
* **Trim** keeps the live order with only T. **Switch** follows a T by L if more than half of the regional count remains, otherwise it continues trimming. An L resets it to T.
* **Price** is an independent first L on each of the same top 96 regions as the lift experiment. Its 350 trials included 48 immediate pressure proofs and 302 LP solves with 40,014 pivots. There were 143 strict LP receipts.

[All five 192-operation trajectories](A26-B26/d10-queues.tsv) were identical. Each first trim reduced the count far enough that an untouched region came next. A single physical prefix could therefore serve all five schedules. The implementation uses the exact incoming region and entire instruction prefix as the cache key. [Physical work](A26-B26/d10-work.tsv) charges it once and the logical trajectories charge each policy separately. After 96 visits the first trim left 32.77% of the whole A25 count, against 36.00% for first price. At 192 visits it left 17.72%. This result says nothing about the choice between a second T and a first L after T, since that decision never occurred.

[Cost ceilings](A26-B26/d10-caps.tsv) truncate at the last complete operation within each reference bill, including pressure calls, LP solves, archived pivots and nonzero multipliers, requested marginal entries, trials, histograms, recounts and surviving terms at recount. These retrospective ceilings omit queue maintenance and cannot be read as wall times. The [allocation bound](A26-B26/d10-allocation.tsv) minimizes the surviving count at each operation budget over a single observed prefix per region, allowing unused operations. It includes the independent price receipts. This is hindsight on a finite menu.

## When a revisit is possible

After seeing the early queue behavior, we tried a cheaper way to split, first on ranks 1–32, then unchanged on 33–96. This follow-up tests the second step of the decision on disjoint addresses of the same alignment. We had already investigated this part of the alignment with the main policies. The second sample tests transfer of the additional split rule and its schedules. It is not a new alignment or a blind trial of the whole search.

The [arithmetic split](../tests/topology_family/a26_focus.py) orders site clades by their presence in positive terms, then anywhere in the old indicator, then by a cheap display count that ignores the bans. A preferred literal may be constant. Intersect each side with the full incoming predicate anyway and check that the counts add up. Run pressure separately. Prefer a compulsory union outside the old literal list on each surviving side. The ordering is approximate and every restriction is exact. The experiment evaluates four operations per region. We can reorder the resulting independent histories without changing any bases, because there are no numerical proposals.

| Panel and budget | Policy | Initial count divided by remainder | Closure calls | Trim tests | Terms at recount | Remainder / best allocation |
|---|---|---:|---:|---:|---:|---:|
| [First 32](A26-B26/d10-focus.tsv), 64 | Breadth | 70.49 | 122 | 3,738 | 1,906 | 1.393 |
| | Live | 86.43 | 123 | 3,815 | 2,040 | 1.136 |
| | Batch16 | 90.35 | 123 | 3,909 | 2,000 | 1.087 |
| [Next 64](A26-B26/d10-held.tsv), 128 | Breadth | 56.03 | 245 | 7,235 | 2,665 | 1.816 |
| | Live and Batch16 | 98.56 | 237 | 6,877 | 2,358 | 1.032 |

On the second panel the refreshed schedules left **1.76 times fewer** candidates with lower bills on all four recorded dimensions, including 475 count queries against 483. On the first panel they used more work on some dimensions. With all four operations bought the orders necessarily coincide. Across the 96 original regions the four arithmetic operations lowered the count 118.08 times. These gains include the change of pivot and the additional visits. Only comparisons within a panel at a fixed prefix budget measure allocation.

## A second compulsory display

The [wide search](../tests/topology_family/a26_outer.py) covers ranks 1–576 and every original region of every box with at most 32 regions. Its 671 unique regions include all 192 main targets. Prioritize a mandatory union of displays absent from the incoming signed expression. In 568 cases the entire new nonempty union lay outside that expression. Test the first four members in decreasing estimated cost and keep their cases disjoint by forbidding earlier members. For each member, first try omitting a cheap group of new displays, then allow the original displays back into the price menu. Unvisited cases stay in the cover through the exact indicator of the unvisited tail.

[All 671](A26-B26/d10-outer.tsv) improved, seven to zero. The surviving count on this cohort fell **13.70 times**. The procedure used 28,963 pressure calls including 2,613 trials. Of these, 473 closed by pressure and 1,638 of the 2,140 LP solves were strict. The fits took 276,815 pivots. The [small-box audit](A26-B26/d10-small.tsv) paid for a whole-region test before splitting each of 104 regions across eight boxes. Three closed directly, all in box 100. No complete box closed. Even the smallest box has two open cases. The objective of closing a whole box may require different purchases from reducing the aggregate count.

## Combining the receipts

Use [the same 96 regions](A26-B26/d10-paired.tsv) to compare T, L, the first cheap split, its fourth step, and the wide search. The [cut debit](A26-B26/d10-attribution.tsv) separates the original count at the excluded parents from the amount still present when their licences actually apply. Strict exclusions are inherited by all their descendants. None can be added twice.

The [assembly](../tests/topology_family/a26_assemble.py) discards a duplicate prefix or a shorter prefix of the same certified history. It orders the remaining covers by total surviving count and then term count. Keep the best physical partition and intersect each cell with the union of each other cover's disjoint siblings. Each attempted product is capped at 4,096 pairs and an installed intersection at 96 surviving terms. A skipped product keeps the previous proof. A separate second pass intersects the main result with the additional arithmetic histories. Counts of physical terms are reused only at identical required and forbidden sets from the pinned input or exact replays. Newly formed terms use both local counting recurrences. The complete result is a retrospective intersection of all the paid covers.

The [independent balance check](../tests/topology_family/a26_balance.py) reconstructs the totals from the physical leaves and signed terms, checks disjoint siblings and parent containment, and reconciles every excluded parent with the four stage ledgers. The [small controls](../tests/topology_family/a26_guards.py) exhaust 945 trees at each of four successive cuts, test an unvisited fifth alternative and compare the allocation recurrence with literal enumeration. Corruption tests alter the stage sequence, portfolio, licences, parentage and coefficient signs.

### Measured effect

A first T on the 96 original regions cut their total by a factor of 93.41, compared with 17.17 for L and 15.78 for the wide search. Yet L beat T on 40 of the 96 and the wide search beat T on 50. The intersection of the main covers cut the total on these regions by a factor of 548. Adding the cheap histories raised that factor to 1,999 before licensing any exclusions. These are cumulative proof results. None of the individual policies was given this combined budget.

| Whole frontier | Disjoint regions | Effective upper at 628 |
|---|---:|---:|
| A25 | 2,761 | 3.237357 × 10⁵²⁶ |
| [After intersecting the covers](A26-B26/d10-frontier.tsv) | 2,899 | 1.137548 × 10⁵²⁵ |
| After licensing 16 first-wave exclusions | 2,860 | 1.136817 × 10⁵²⁵ |
| After 13 further exclusions by integer branching | 2,839 | 1.135617 × 10⁵²⁵ |
| [After refreshing the arithmetic queue](A26-B26/d10-final.tsv) | 3,205 | **2.208276 × 10⁵²⁴** |

The 29 parents accounted for 15.60% of the incoming count. Their descendants accounted for only 0.170% of the count immediately after intersection. The two measurements answer different questions. A closure permanently settles a region even where it buys little additional volume. Measuring only the starting count would substantially overstate its incremental effect.

## Reopening the queue

The first 96 original regions now held 0.97% of the count immediately after intersection. The original ranks below the top 576 held 58.28%. We therefore added a [bounded follow-up](../tests/topology_family/a26_refresh.py) after seeing this redistribution. Its starting point includes all 29 exclusions. Restrict the arithmetic queue to indicators with at most 12 stored terms. The 2,125 eligible regions held 89.57% of the count. Leave everything outside the queue in the upper bound. Repeating an operation refines the largest surviving child of its parent up to depth four.

* Across the entire eligible set, buying 384 visits by remaining count touched 337 parents and left 21.09% of the full starting count. At 256 visits the remainder was 33.10%.
* On just the first 128 eligible regions, compare 256 visits under each [schedule](A26-B26/d10-refresh.tsv). Live left 47.96%, batch refresh left 47.97% and two full passes left 49.10%. A wider choice of parents made a larger difference here than updating priorities more often.
* The four trajectories shared 530 distinct operations. Charge each prefix once in the combined calculation and keep the deepest prefix per parent. It used 961 propagation calls, 31,754 screens and 1,956 count queries. The combined remainder was 19.45%. No parent closed in this pass.

The final upper is **146.60 times smaller than A25**. All 16 boxes remain open. The next campaign can load the [wave 19 leaves, origins and indicators](../../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/proof/refresh/) directly. [Boxes 46, 43 and 45](A26-B26/d10-final-boxes.tsv) now hold 74.69% of the remaining count. The [concentration profile](A26-B26/d10-concentration.tsv) shows that the 12-term cap now admits only 45.23% of it. Raising the cap to 24 admits 70.52%. Compare these choices at matched recount work before increasing depth. Even the full remaining count is only an upper bound on the number of trees that could attain 628.

## Verification

The standalone driver replays price proposals with integer arithmetic, rebuilds the covers and checks the signed totals against the published fingerprints. The lighter archive check rederives schedule order and costs from the receipts, recomputes both concentration profiles and verifies every parent budget. It relies on the pinned price and count receipts. [Eight deliberate corruptions](../tests/topology_family/a26_balance_test.py) were rejected, including a stale queue order, an extra operation and altered coefficients before and after the refresh.

~~~bash
bash tests/topology_family/a26_proof.sh --check "$campaign/proof" "$results"
python3 -B tests/topology_family/a26_balance_test.py "$campaign/proof" "$results"
~~~
