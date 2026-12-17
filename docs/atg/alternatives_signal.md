# Which rooted NNI positions transfer?

**Recomputing the three local branches and borrowing the incumbent exterior recovered every available point on both panels with two exchanges per nearby alternative.** This is an exploratory price result. Choosing a particular tied tree and assigning its internal labels can change subsequent search. The prospective spectral arm matched the unrestricted one-exchange oracle on the fresh panel. A direct score, a shuffled operator and a fixed ranking with aligned positions also did so with four exchanges.

## Independent source and price checks

Each of the 64 broad openings in each panel contains one nonbinary founder plus complete binary alternatives on 28 named tips. We used the **published opening witness**, before any restart. [Python enumeration](alternatives_signal.py) takes one child per required physical slot and expands the Cartesian products. The [source oracle](alternatives_signal_oracle.py) checks this against the permitted assignments of the independently coordinated triplet labels, taking the complete support on the declared scaffold. Ordered alternatives with identical rooted named topology count once in a scan. The derivations themselves remain intact.

The incumbent gets both rooted exchanges around each of 26 internal edges. Slack is the maximum permitted source cost above the incumbent. Ranked and random modes transfer four position indices to every eligible alternative in the order of its physical slots. Random keys are SplitMix64 of 788039 plus the zero-based exchange index. Ties in output price prefer the cheaper parent and then the first encounter. Novelty counts **distinct** rooted named trees that beat the starting witness and are absent from its own improving neighborhood. The unrestricted oracle checks every binary source and all 52 positions, with no truncation on these grammars. This is a finite neighborhood optimum.

[All 384 earlier receipts](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/native-prior.tsv) and [384 fresh receipts](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/native-fresh.tsv) agreed with the independent Python predictions. Checks cover the opening, selected parent price, winning position and topology, examination and novelty counts, cache hits, misses and merged sparse sites. We also checked that the written tree has the input observations, fixed reference and predicted literal and free-state prices. The parent digest in the audit tables identifies the predicted parent. The native receipt exposes its price and position. The second release adds [size-based ordering](alternatives_signal_aligned.py) of the moves. Every one of its 128 additional receipts passed the same comparisons.

| Rule | Prior prices | Prior cost | Prior novel | Fresh prices | Fresh cost | Fresh novel | Fresh native units |
|---|---:|---:|---:|---:|---:|---:|---:|
| Incumbent only | 3,328 | 20,013 | 0 | 3,328 | 19,792 | 0 | 9,344,458 |
| Random, slack 2 | 3,868 | 20,013 | 46 | 3,860 | 19,791 | 43 | 9,944,386 |
| Ranked, slack 2 | 3,868 | 20,001 | 242 | 3,860 | 19,781 | 214 | 9,950,480 |
| Ranked, slack 4 | 4,496 | 20,000 | 338 | 4,640 | 19,779 | 347 | 10,039,777 |
| Size order, slack 4 | 4,496 | 20,001 | 359 | 4,640 | 19,773 | 373 | 10,032,095 |
| All positions, slack 4 | 18,512 | 19,996 | 535 | 20,384 | 19,773 | 495 | 11,431,037 |
| Unrestricted | 89,232 | 19,996 | 607 | 111,280 | 19,773 | 589 | 17,907,827 |

Prices count exchange trials, cost sums the selected scores, and native units include source traversal and proposal construction. The size-order comparison used the final binary after the registered trials. It visits smaller child subtrees first and breaks equal sizes by minimum leaf rank. On fresh test-002, 012 and 020 this recovers two points each over the physical ordering. It loses one point on earlier test-034. The earlier improvement ceiling is 17 points on nine founders here. The [original analysis](preserve_results.md) used the restored representative and found 14 points on eight. The only incumbent price change is earlier test-044, where the best exchange moved from 277 to 274 after restoration. On the fresh panel 14 founders offered 19 points.

## Signed support and the spectral control

The [design](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/plan.json) and [sealed spectral proposals](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/lock.json) predate the fresh native comparisons and paid continuations. The [shortlist](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/shortlist.tsv) costs 4,640 explicit exchange prices and 3.54 CPU seconds in Python including preparation and delivery. The counter called `work` in the [menu](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/menu.tsv) counts Python cache misses. Native work is metered separately. Diagnostic rules and smaller quotas below were compared after the lock.

At each ordered exchange write the rooted neighborhood as ((a,b),c), with exterior d. A biallelic Fitch message forces the reference, forces the alternate allele, or permits both. A positive site for joining a and c requires a and c to force the same state and b and d to force the opposite one. A negative site analogously supports the old pair a and b. Counting positive minus negative sites gives the exact exchange gain, including the fixed reference edge at the root.

On an alternative tree, retain the first three conditions and temporarily omit d. Store four binary channels per position, one for each combination of sign and forced pair state. The **direct** estimate takes the new three-branch channels and intersects them with the required *incumbent* exterior state at the aligned position. This avoids calculating new outside messages. For the registered rule the supplied scaffold aligns the ten terminal blocks and the positions inside each block. It uses no suffix labels.

Let X concatenate the four channels, K = D⁻¹ᐟ²XXᵀD⁻¹ᐟ² with row sums D floored at one, b the exact incumbent gains, and r the direct estimates minus b. The priority vector is

    b + r/2 + (I − K/2)⁻¹ r/4.

This blends the change at the same position with a geometric average of changes at positions sharing signed site support. If K is the identity the result equals direct. The shuffled control conjugates K by a random permutation while keeping b and r fixed. For each alternative of slack at most four, the frozen operator repriced its four highest priorities. It used the whole parental topology and coherent ancestor reoptimization.

### Which reversals were found?

[Fresh comparisons](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/transfer-fresh.tsv) below use identical scaffold ordering and budgets within a column. A reversal is a distinct novel improvement on the starting witness reached at a position whose incumbent gain was zero or negative. The low-gain column also includes positions gaining one point. The [prior panel](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/transfer-prior.tsv) is a retrospective check.

| Ranker, slack 4 | Fresh savings with 1 / 2 / 4 picks | Prior savings with 1 / 2 / 4 picks | Fresh novel at 4 | Low gain | Reversals |
|---|---:|---:|---:|---:|---:|
| Fixed incumbent ordering | 7 / 11 / 19 | 9 / 9 / 13 | 369 | 29 | 4 |
| Direct | 18 / 19 / 19 | 15 / 17 / 17 | 436 | 100 | 56 |
| Spectral | 18 / 19 / 19 | 15 / 15 / 17 | 436 | 95 | 50 |
| Shuffled | 18 / 19 / 19 | 15 / 15 / 17 | 436 | 95 | 49 |
| Optimistic bound | 17 / 19 / 19 | 16 / 17 / 17 | 413 | 94 | 49 |
| Exact gains for ranking | 19 / 19 / 19 | 17 / 17 / 17 | 465 | 123 | 71 |
| All 52 positions | 19 | 17 | 495 | 142 | 81 |

The exact-ranking row spends the full menu to establish a ceiling. On all 17,056 eligible off-incumbent exchanges in the [fresh position audit](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/positions-fresh.tsv), gain RMSE was 1.634 for the fixed ranking, 0.919 for direct, 0.931 for spectral and 0.931 for shuffled. Only 16 exchanges beat the best incumbent move, two of them reversals. Spectral and direct chose the same parent and position for every founder at four picks on both panels. There is no measured reason to add the matrix solve for this objective.

The [simpler transfer](alternatives_signal_plain.py) dispenses with the supplied scaffold. Sort each tree by child size and minimum name, keep the incumbent exterior for each index, and update the alternative's three local branches. With **two** positions per eligible alternative, this recovered the unrestricted price on [all earlier founders](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/direct-prior.tsv) with 3,912 trials and [all fresh founders](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/direct-fresh.tsv) with 3,984 trials. It matched 60 of 64 winning topologies on each panel. Four positions raised fresh novelty from 322 to 437. The counts cover whole-neighbor prices. Ranking still inspects all 52 local supports per eligible parent and the Python implementation generates all positions. It has no native work comparison. The panels share triplet scaffolds and give no assurance on structurally unrelated sources.

## Exact exterior filter and cache cost

The [alternative filter](alternatives_signal_screen.py) takes the union of sites where a sibling message changed along the path from the root to the exchange. Outside this set the exterior is identical by induction. At marked sites the lower gain bound charges all possible negative sites and the upper gain bound credits all possible positive sites. This brackets the true gain even when the changed sibling is far above the exchange. Treat exact bounds as settled, order the other candidates by optimistic cost, and price only candidates whose bound can win, including the tie order. The final owner is explicitly checked. This proof assumes an aligned shape, the fixed reference, and the biallelic responses used here.

The [screened and full exterior calculations](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/screen-fresh.tsv) agreed on both cost and owner for slack four and unrestricted. At slack four, 8,259 of 17,056 fresh positions had singleton bounds. Only 54 uncertain exchanges needed explicit tree pricing. The screen still builds local supports for every position. It used 0.202 CPU seconds compared with 0.164 for exact packed exterior propagation. The corresponding unrestricted measurements were 71 uncertain prices, 0.846 and 0.574 seconds. These timings exclude acquisition, source enumeration, and publication. Use the complete outside pass as a control before investing in pruning.

The [cache comparison](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/oracle-fresh.tsv) runs identical unrestricted queries. The path version reuses unaffected subtrees of each parent. Persistent caching interns unordered pairs of complete named child IDs across all sources and edits. It preserves tip names even for identical observations. A hit has no additional sparse merge. One sparse visit means a site where the two children are not both forced to the reference.

| Evaluation | Joins requested | Profiles calculated | Sparse visits | [Python CPU seconds](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/cache-fresh.tsv) |
|---|---:|---:|---:|---:|
| Full | 3,064,068 | 3,064,068 | 117,532,347 | 3.003 |
| Full, persistent | 3,064,068 | 143,828 | 7,335,742 | 1.533 |
| Changed path | 536,820 | 536,820 | 24,507,851 | 0.650 |
| Changed path, persistent | 536,820 | 143,828 | 7,335,742 | 0.657 |

Persistent reuse cuts the number of calculated profiles by 21.3 times versus full reevaluation. Path-only reuse was already competitive in Python, where packed integer operations are cheap. The 1.366 seconds for separate source reconstruction, catalogue checks and source prices are outside these timing rows. The benchmark times fixed query evaluation only. Native counts agree on all cache hits and misses, but the native binary has no uncached timing arm.

## Labels, order and the actual suffixes

The prospective spectral rule and native slack-four exhaustive rule tied at 19,773 before admission. [Paid comparisons](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/owners.tsv) reached 18,612 and 18,622 respectively after eight jobs. One founder skipped both donors. Of the 63 remaining pairs, 60 offered identical named topology with different physical labels and order. The other three, tests 015, 048 and 060, chose different tied topologies. They alone accounted for gains of 1, 7 and 3 points. The same-topology subset lost one net point. This comparison combines distinct tie handling and physical encodings. It cannot identify a spectral effect.

On test-025 and test-035, identical donor topology led to different admitted winning topologies. We [crossed the two child orders and two state assignments](alternatives_signal_cross.py), retaining the complete label-specific physical edge set in each permutation. These are selected post hoc. Changing the supplied child order reproduced the same admitted witness bytes for either label assignment. Changing the labels switched which tied representative won. On test-025 the two terminal prices were 312 and 314. On test-035 they were 170 and 169. The [extra 12 native invocations](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/cross-receipts.tsv) used 242,683,180 work units including 117,050,246 internal verification units. The independent replays checked 21 proof records. The [four combinations per case](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/signal/cross.tsv) explain why a cache for scoring interchangeable named topologies must coexist with distinct physical production rights.

## Recheck

Use the archived release installations and the two sibling archives at their original paths. The original binary owns the first six comparisons and the crossover. The final binary owns the additional size-order validation. Rechecking the historical and size-ordered receipts invokes the binaries again in temporary directories. The fresh comparisons audit the sealed paid records. The timing tables preserve the first evaluation.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
V=$(realpath ../ogi-phylo-results/atg-alternatives.IorJGfXi)
python -B docs/atg/alternatives_signal_test.py
for name in alternatives_signal alternatives_signal_oracle alternatives_signal_transfer alternatives_signal_screen alternatives_signal_plain alternatives_signal_owners alternatives_signal_cross alternatives_signal_native; do
  taskset -c 15 python -B docs/atg/$name.py "$V" --check
done
taskset -c 15 python -B docs/atg/alternatives_signal_aligned.py "$V" "$V/release/final/bin/larch3" --check
~~~
