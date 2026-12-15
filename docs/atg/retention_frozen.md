# When does retaining a neutral donor expose a cheaper tree?

**FH has one useful neutral contact. FHB has none through three further openings.** In FH, installing a checked tree with contact 7898 makes each of three other contacts worth one point. In FHB even a perfect ranker restricted to neutral singletons cannot expose a cheaper optional menu at this horizon. A live d4 run added three neutral donors and five grammar edges. The independently replayed interval and best tree stayed unchanged.

These conclusions concern the [frozen donor panel](temporal_frozen.md) and a single paired continuation. All prices include the fixed reference edge. Files with local contact numbers refer to the named partition grammar of the indicated donor set.

## Distinguishing a real tie from an unused option

Let \(C(U)\) be the optimum over trees allowed to use any subset of the missing contacts in \(U\). Write \(B=C(\varnothing)\), and let \(F(a)\) require contact \(a\) and forbid every other missing contact. A flat optional price \(C(\{a\})=B\) allows \(F(a)>B\). A neutral donor must attain \(F(a)=B\).

The [independent grader](retention_frozen.py) computes the unmarked and forced singleton prices together. At any parent the one required contact occurs either on an outgoing edge or inside one child cover. Sibling covers are disjoint. Combine the exact reply from that slot with unmarked replies from all other slots, reducing equivalent or dominated state masks only within a fixed obligation. Include the reference edge when minimizing across roots. The grader also parses each emitted tree, reconstructs the exact used contacts from named partitions, checks the observed leaf states and reference, and recomputes its parsimony score.

For a flat optional contact \(a\), consider partner sets \(U\) with

\[
C(U\cup\{a\}) < C(U),\qquad
C(V\cup\{a\})=C(V)\quad\text{for all }V\subsetneq U.
\]

The union beats **every** proper subset. Those omitting \(a\) cost at least \(C(U)\) by monotonicity. Those containing \(a\) cost \(C(V)\ge C(U)\) by minimality. Thus every such opportunity appears in the [historical strict support frontier](root_qualify.py) through size four when \(|U|\le3\). Every gain has an inclusion-minimal partner set. This lets us test coverage without enumerating all quartets or forcing every catalog entry. We price the forced singleton of each possible first contact independently.

| Donors | Partners | Directed opportunities | Distinct first contacts | Forced tie | Forced +1 | Forced +2 or higher |
|---|---:|---:|---:|---:|---:|---:|
| FH | 1 | 6 | 4 | 3 | 0 | 3 |
| FHB | 1 | 6 | 6 | 0 | 6 | 0 |
| FHB | 2 | 222 | 23 | 0 | 204 | 18 |
| FHB | 3 | 981 | 34 | 0 | 432 | 549 |

The three penalty columns count directed opportunities. Every saving in the [table of orientations](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/orientations.tsv) is one. Reversing H and B reproduces the FHB census. FH has no further minimal opportunities through size four. FB, the stronger Startmat pair and all twelve d-series panels have none at these sizes. The stronger cross panel lacks a full historical frontier and is excluded from that conclusion. The three-partner calculation is an offline extension beyond the native degree-three policy.

For FHB this proves \(C(U\cup\{a\})=C(U)\) for **every** forced tie and every menu of up to three other contacts on this fixed grammar. A donor could still change a bounded search order, make another forced obligation affordable, or help after new productions arrive. The proof makes no claim about those effects or global tree space.

## Automatic selections and a targeted control

The [18 primary runs](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/panel.tsv) used the 32 smallest seeded priorities over missing contact identities, or all contacts if fewer. The native policy ranked eligible contacts by best hidden triple saving, summed hidden triple savings, best pair saving, summed pair savings, then ascending contact number. A hidden triple requires two partners in the definition above.

* Thirteen runs emitted a checked neutral tree. Their completed panels plus the two empty panels contained [342 contacts](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/forced.tsv), 248 exact ties and 94 uphill obligations. No oriented saving was visible. The selected ID always matched the direct tie-break. d8 and d9 have no missing contacts.
* The stronger Startmat pair and both additional d4 orientations stopped at the chart width limit. Each returned a checked neutral tree in a separate retry with eight contacts. These retries contained 23 ties among 24 contacts, again with zero signal. A capped run supplies no eligibility count.
* For FH a uniform panel of 32 among 13,734 would contain 7898 and at least one of its three partners with probability about 0.0000157. This uses sampling without replacement as a reference model. The actual panel uses a deterministic hash. Sparse coverage alone can hide a real saving.

For a **post-hoc positive control**, we deliberately searched for a seed covering that known FH interaction. Seed 70896 included 7898 and 13705. Of 13 ties, the [native trace](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/posthoc/FH/run/trace.json) chose 7898 and emitted a checked 59,416 tree with reference cost 1. Forcing 13705 alone costs 59,418.

Adding that literal to the original FH union removed exactly contact 7898 from the missing catalog. A [fresh independent chart](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/reprice.tsv) repriced all eight subsets of 6042, 6183 and 13705. Each singleton fell from 59,416 to 59,415. Combining either of the first two with 13705 reached 59,414. This exposes an existing FH score with fewer remaining openings. The selected seed cannot estimate the success rate of automatic sampling.

## One live d4 fork

Both [arms](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/live.tsv) started from the same donor commit and independently replayed a proof on that commit. They each priced three panels of 16 before the first ordinary repair, request and one-job search slice. The skip arm explicitly withheld all three admissions. Both arms saw zero pair or hidden triple signal.

| Outcome | Skip | Triple order |
|---|---:|---:|
| Accepted neutral donors | 0 | 3 |
| Final generation | 1 | 4 |
| Grammar edges | 2,626 | 2,631 |
| Missing contacts at ordinary repair | 74 | 71 |
| Conditional actions | 138 | 153 |
| Conditional minimum | 3 | 3 |
| Retention work | 61,579,109 | 85,818,081 |
| Checked request total, screened | 14,349 | 14,349 |
| Replayed interval | [9,370, 14,240] | [9,370, 14,240] |

The [visits](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/visits.tsv) track local IDs 6, 9 and 10 back to original IDs 6, 10 and 12. Both runs retained the identical best literal at 14,240 with reference cost zero. The lower endpoint comes solely from the proof with a 500 million work cap. More grammar edges and more actions gave no score improvement here. A single tied decision sequence cannot establish a policy advantage.

## How much structure survives the eligibility test?

A simple matrix diagnostic explains why a change of ranker can be uninformative. Give each optional-flat contact a row, each partner set a column and enter its directed saving only for the inclusion-minimal opportunities above. With the forced-tie restriction **all FHB entries vanish**. No singular vector of that matrix can distinguish a useful direction.

For a separate retrospective analysis allow a forced cost of \(B+1\) in the proposal pool. With two partners the nonzero FHB matrix is \(11\times42\) with 204 ones. With three partners it is \(11\times81\) with 432 ones. Both have rational rank four, and identical rows partition the 11 contacts into the **same four classes** of sizes 2, 2, 2 and 5 across both matrices.

We [ranked rows](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/coverage.tsv) using only the two-partner matrix, then counted distinct columns touched in both matrices. A residual pivot maximizes squared row length after orthogonal projection away from previous pivots. The calculation uses exact fractions. Greedy coverage maximizes the number of additional columns. Ties use ascending contact ID.

| Three proposals | Selected contacts | Partner pairs covered | Partner triples covered |
|---|---|---:|---:|
| Sum of savings | 3371, 8117, 8280 | 38 / 42 | 75 / 81 |
| Sum after collapsing identical rows | 3371, 8117, 12271 | 42 / 42 | 81 / 81 |
| Residual pivots | 3371, 8117, 12271 | 42 / 42 | 81 / 81 |
| Greedy coverage | 3371, 8117, 10576 | 42 / 42 | 81 / 81 |

The cheap duplicate check captures the full measured benefit. This is coverage on one known grammar, with the same observations and correlated supports at both degrees. It measures neither search gain nor independent predictive accuracy.

## What to try next

Use sparse strict supports to nominate a small panel when a previous chart has already paid for them. Recheck the forced costs under the current grammar. On FHB, 210 of the 228 directed pair and hidden triple opportunities start at +1. For example, 3371 costs 59,417 alone, while adding it to 10572 reduces 59,415 to 59,414. A separate experimental arm could reserve a few +1 **proposals** for joint repricing, admitting only the finished checked tree. Compare against a wider direct search at identical work and against a shuffled partner assignment. Count later improvements that actually use the proposed contact, as in the [activation controls](retention_oracle.md). Neither synthetic expansion nor the frozen census establishes a search gain for this proposal.

## Reproduction

The [plan](../../../ogi-phylo-results/atg-retain.azY9KPvd/frozen/PLAN.json) pins inputs, executable and replay helper. Each run allowed 4,096 MiB and 120 seconds, with a work limit of five billion per retention. The ordinary seed was 799403361. CPU and elapsed times are descriptive measurements on a shared host. The retries were separate probes and overlapped other work. Each captured stage saved its driver. Use Python 3, Linux `taskset`, GNU `timeout` and the sibling results checkout. Adjust the two CPU IDs to the host.

```sh
Q=../ogi-phylo-results/atg-retain.azY9KPvd
OUT=$(mktemp -d)/frozen
for stage in run retry
do
  python3 -B docs/atg/retention_frozen.py "$stage" "$OUT" --binary "$Q/install/bin/larch3" --cpus 9,11
done
python3 -B docs/atg/retention_frozen.py grade "$OUT"
# Alternatively recompute the independent prices and compare the archived tables.
python3 -B docs/atg/retention_frozen.py grade "$Q/frozen"
# Repeat native proof replay for the archived live forks.
for arm in skip triple
do
  python3 -B tools/larch3_joint_replay.py "$Q/frozen/live/d4/$arm/run" --larch3 "$Q/install/bin/larch3"
done
```
