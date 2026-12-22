# A21 · Can a parent predict a strict triple exclusion on its child?

**Yes for many children. The spectral adjustment did not improve the sealed ranking.** On the 80 representatives left by an exhaustive indexed pair check, eight direct offers produced 29 strict exclusions. The spectral adjustment yielded 25, and its shuffled control yielded 30. At 32 slots, direct and modes closed exactly the same 32 addresses. The best two lists each closed 33. Their gains were partly complementary.

The pooled list closes 34 of the 80. Including the 16 earlier pair-control exclusions, the signed frontier shrinks from 1,095 cells to 1,045. The pool removes 49.84% of the eligible representatives' mass, yet these representatives initially hold only **0.002007% of the whole wave-ten count**. Across the complete ledger the combined reduction is about 10.54 parts per million. These figures measure just this forecasting experiment. Other campaign exclusions overlap.

[Grading table](A21-B21/d10-forecast-grades.tsv) · [Per-parent decisions](A21-B21/d10-forecast-parents.tsv) · [Exact counts](A21-B21/d10-forecast-mass.tsv) · [Solver work](A21-B21/d10-forecast-work.tsv) · [Evidence](../../ogi-phylo-results/larch3-A21-B21.zMYXFzug/forecast/)

## Population and charge

The [sealed protocol](../tests/topology_family/a21_modes_protocol.txt) freezes four lists on each of the 96 heaviest A20 parents before the wave-ten queue runs. Use the first eight or the first 32 offers from each list. Direct and primal are both informed by parent LP values. Modes adds a bounded spectral adjustment and shuffle reassigns it within bands of direct rank. All methods use the same event catalog and observe the same parent signs.

Wave ten replaces 96 of 1,015 signed domains with 176 descendants. Take one heaviest survivor per parent, breaking ties by the signed address. All 96 parents have representatives. The 80 other descendants and 919 outside domains remain unchanged in every whole-cover total. This selection favors large individual domains. Children from one box share observations, ancestry and previous price decisions.

First [price each representative](../tests/topology_family/a21_forecast_oracle.py) with the 6,007 rows from A19 and every indexed pair conflict from [A20](A20-proof.md). This control closes 16 domains. Each of the remaining 80 has a rational feasible witness at or below 628 for that entire relaxation. Only these 80 are opportunities for an incremental triple decision. The witness is a point in a relaxation, with no claim of a physical topology.

The 2,578 events comprise 180 individual patterns, 2,341 graph rows and 57 paid projection blocks. For each event, let its slack be the sum of its site excesses minus the joint distinct-state bound after restoring singleton floors. Exact equality needs one of its possible clade sets. Filter each set against the required and forbidden clades of the signed domain. Oversized graphs retain bridge requirements alone. An empty family requires at least one unit of slack. If every pair of options from two live families crosses, their two slacks sum to at least one.

All 3,321,753 unordered pairs are eligible. On a candidate point scaled by a billion, a violated pair must have smaller slack below half a billion and total below a billion. Iterate the separation until a strict price exists or a complete witness survives. The verifier checks a feasible point against every original inequality, every added row and [the A20 integer separator](../tests/topology_family/a20_allpairs.py), including ungenerated pairs. No time or iteration cutoff creates a negative label. The control needed 267 LP solves, 54,951 simplex pivots and 16,836 new pair rows.

## What counts as a successful offer

A parent obstruction may become redundant when signs tighten. If one family empties or two families lose all common options, the respective unary or binary charge suffices. The slot stays spent. Otherwise the three events retain pairwise support, but their options have no common laminar realization. This licenses a single unit of total slack across all three. Every paid triple undergoes a literal join test on decoded clades. A violated inequality on the control point is only a prediction target. Strict exclusion requires a new integer-checked dual price above 628.

Repeated site coefficients count in full, even across overlapping blocks. The verifier shifts by paid lower bounds and checks the common denominator against every remaining site's multiplicity. For strict receipts it rechecks the signed incompatibility of each positively weighted pair and the triple support. For negative labels the whole all-pairs check repeats with the purchased rows. This step matters because a new row may move the optimum into a different binary conflict.

To share computation, solve the pooled menu when needed. A feasible point can answer another menu only if it satisfies every offered inequality in that menu. A strict dual can answer another menu only when every triple with positive weight was also purchased there. All binary conflicts remain available to every policy. A reused certificate thus answers the same yes-or-no question as a separate exact fit. The work table counts actual fresh proposals. It does not estimate standalone runtime for each policy.

The pooled menu is an upper comparison over all distinct offers from the four 32-slot lists. It spends 3,871 slots in total across the 80 representatives, compared with 2,560 for each 32-slot policy. In the grading table, gains and losses compare each policy with direct at its own budget and the pool with direct at 32. The paid support columns count the triples used by the particular witnesses, including how often one was sufficient. They give no minimality guarantee.

## What survives repricing

| Parent list | Violations at 8 | Strict at 8 | Eligible mass retained at 8 | Violations at 32 | Strict at 32 | Eligible mass retained at 32 |
|---|---:|---:|---:|---:|---:|---:|
| Direct | 498 | 29 | 53.496% | 1,972 | 32 | 50.560% |
| Primal | 526 | 24 | 59.987% | 2,068 | 33 | 50.429% |
| Modes | 494 | 25 | 54.248% | 1,957 | 32 | 50.560% |
| Shuffle | 502 | 30 | 52.028% | 1,968 | 33 | 50.361% |

Primal finds 28 more violations than direct at eight seats and closes five fewer domains. The top eight direct list can also support 29 exclusions despite containing all paid terms of only three of the direct 32-slot receipts. Reoptimization on the smaller menu recovers many alternative proofs. Deleting low-ranked terms from a stored price would miss this flexibility.

All 34 pooled wins are available from at least one separate 32-slot list. The four lists together cover 31 wins at eight slots. The complete [accounting](A21-B21/d10-forecast-work.tsv) includes 354 actual models, 597 LP solves, 190,623 pivots and 28,972,410 priced candidate-pair comparisons across controls and forecasts. The comparison count charges generation on intermediate points. The separate complete checks on the final witnesses and the work of ranking the offers are additional. Costs depend on the order in which the verifier finds reusable evidence.

## Which missing row mattered on parent 62

The [exploratory rerank](A21-B21/d10-forecast-after.tsv) chooses 32 new offers after seeing each child's complete-pair point. Direct then closes 34 and modes 35. The extra child at box 45, piece 1, path `0N/0.2.2.0.0` accounts for about 1.19 × 10⁻¹¹ of the remaining mass. These results use information acquired after the forecast lock.

The modes price uses ranks 14, 17 and 32. Its margin above 628 is 12,870,145 / 10,000,000,003. Two [independent feasible points](A21-B21/d10-forecast-complements.tsv) reveal the role of the last slot.

* The earlier pooled point satisfies the first 31 reranked modes inequalities. The sum of the three slacks for rank 32, event IDs 4028, 5116 and 5773, is 0.591858272. This one row is indispensable to strictness on the reranked modes list.
* The reranked direct point satisfies paid ranks 14 and 32, yet its slack sum for paid rank 17 is only 0.043394167. This proves that rank 17 is also needed within the three-row proof support. This point misses 15 of the full 32 offers, so the second conclusion applies only to the smaller support.

For both points, the [integer cross-check](../tests/topology_family/a21_forecast_complements.py) recomputes all 32 slack sums and the aggregate weighted deficit from the archived site coefficients. The [retention experiment](A21-modes.md) checks which combinations of earlier and later offers can recover this proof.

## Reproduction

Run the [stage driver](../tests/topology_family/a21_forecast.sh) after acquiring the sealed wave-nine forecasts and wave-ten signed ledger. The input directory must contain `modes/lock.tsv` and `proof/leaves-10.tsv`.

~~~sh
tests/topology_family/a21_forecast.sh "$run/forecast" ../ogi-phylo-results
~~~

After the separate post-split diagnostic produces `modes/after.tsv`, run

~~~sh
tests/topology_family/a21_forecast.sh --after "$run/forecast" ../ogi-phylo-results
tests/topology_family/a21_forecast.sh --check --after "$run/forecast" ../ogi-phylo-results
~~~

The default path verifies the stored LP proposals with Python integers. The optional numerical producer uses `A21_REFIT=1` and `A21_FIT_PYTHON` for the SciPy 1.17.1 and NumPy 2.4.6 environment. Pinning includes numerical proposal bytes. Different bases can produce different receipts. The [primary manifest](A21-B21/d10-forecast.sha256) binds the signed prices, offers, full-pair witnesses and the primary exclusions. The [separate manifest](A21-B21/d10-forecast-adaptive.sha256) binds the exploratory increment. All upper covers concern named unordered binary topologies within the unrestricted signed ledger. They impose no construction grammar restriction. The d10 score interval remains 628–629.
