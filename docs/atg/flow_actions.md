# E3–E4 · Four-job intervention replication

The [120 new founders](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/held/founders.json) follow the [E0 physical intervention design](geo_actions.md). We changed the generator seed to 7719304 and retained all twelve submissions on each founder. The reference and named leaf states are distinct across the 120 cases and across the preceding 264 founders, including four pilots. Case names restart at `test-000`. Use both seed and case when comparing cohorts.

**After three jobs, the shape of the committed tree separated all 59 productive fourth jobs from 1,381 flat ones.** This result has a narrow scope. All four jobs in every run used the same pure refinement method. The more difficult initial decision is which physical donor to submit before that trajectory is known.

## What survives four jobs

The [matched contrasts](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/pairs.tsv) compare the same two requested contacts submitted as one optimized tree (packed), the same topology with an existing root genome (graft), or two separate trees (split). Each row sums over 360 comparisons, three correlated partner choices per founder. Lower scores and costs are better.

| Method | After action | At arrival | Job 1 | Job 2 | Job 3 | Job 4 | Search work | Whole run work |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Packed | 150,138 | 150,013 | 133,366 | 122,869 | 118,636 | 118,594 | 85,654,207 | 3,499,398,350 |
| Graft | 149,914 | 149,793 | 133,224 | 122,740 | 118,582 | 118,513 | 80,861,807 | 4,329,290,394 |
| Split | 150,121 | 150,010 | 133,348 | 122,766 | 118,559 | 118,495 | 90,253,989 | 3,022,508,102 |

Graft supplied a more expensive donor in 347 comparisons. It still won 106 immediate chart comparisons against packed and lost none. At arrival, 103 had a strict advantage. Of those, 51 won at termination, six tied and 46 reversed. Only 33 stayed strictly ahead through all four jobs. Across all 360 matched pairs, the final balance was 59 wins and 50 losses. Summing by founder gives 34 wins and 30 losses. The aggregate 81-point gain came with 4,792,400 fewer local search units but 843,381,191 additional verification units.

Split saved 99 terminal points against packed while spending 476,890,248 fewer total work units. In E0 it lost 72 terminal points over 180 matched pairs. That reversal across disjoint cohorts is a reason to retain separate controls for partner choice, packaging and verification cost. Even in this larger panel, summed split effects favored split on 24 founders and packed on 25.

## Matched interventions

[Generation and capture](flow_actions.py) reuse the previous generation and solver interfaces. Each case starts with four donors. The prefix fixes an anchor and three partners. Each pair can be submitted as a single optimized donor, as the same topology with an existing root genome and conditionally optimized descendants, or as two separate donors. The writer may expose new combinations when a root label is reused. Scoring can reassign internal states. Three controls submit nothing, only the anchor, or a pair across competing root partitions.

The [plan](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/held/PLAN.json) pins the inputs and executable. Its prefix manifest has SHA-256 `feb84c68bd9fa598719620127cf33f17730723b9a3f2a8009742fd13eec47846`. Each native branch admits its action before the same continuation donor and then receives four unguided search slices, one job per slice. The seeds are 788039 through 788042. Each proof production receives 250,000 work units. Every solve is paired with an independent proof replay.

The [grader](flow_actions_grade.py) checks a complete [decision lock](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/predict/freeze.json) before opening any response. It reuses E0 checks for donor order and pins, snapshots and TREE scores, independent stored-grammar DP, finite enumeration of accessible choices, and replay receipts. The scorer records both the terminal checked TREE and the global proof bracket. A local improvement in the grammar does not establish a higher global lower bound.

The [verification record](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/held/SUMMARY.json) covers all 1,440 branches and 5,819 proof attempts. The writer admitted all 1,800 action donors, installed all 2,520 requested contacts and accepted 1,424 of 1,440 subsequent submissions. Every proof replay succeeded. The fourth-job score, checked TREE total and verified upper bound agreed in every run. Each founder retained the same verified lower bound across its twelve actions.

The [main table](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/held.tsv) uses E0 columns. The `work` field includes intake, session counters, price and recovery work, proof production and verification. The [continuation table](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/search.tsv) measures changes in the session counters after the common donor. Its `search_work` adds chart, membership and producer work, and `search_session` also includes publication and trace costs. Native and external replay CPU are separate. Equal job counts can have different costs.

## An independent check on the fourth job

In [E0](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/productivity/previous.tsv), all 698 flat fourth jobs had fully resolved third-job witnesses. The 22 remaining runs each had one unresolved split and improved. This suggests an inexpensive baseline before attributing the opportunity to any learned ranker.

We [froze a rule](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/productivity/PLAN.json) before reading the fresh responses. Given the third committed witness, predict a strict fourth-job gain if any node has more than two children. This is a forecast at the third checkpoint. The initial intervention decisions cannot see the third witness.

| Job | Strict gains in 1,440 runs | Founders with gains | Score saved | Local search work |
|---|---:|---:|---:|---:|
| 1 | 1,440 | 120 | 66,622 | 107,994,514 |
| 2 | 1,440 | 120 | 42,164 | 110,682,335 |
| 3 | 1,440 | 120 | 16,774 | 112,049,295 |
| 4 | 59 | 13 | 234 | 10,303,180 |

In the [fresh job records](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/actions/productivity/fresh.tsv), all 59 positive predictions corresponded to exactly one remaining unresolved split. All 59 improved. All 1,381 negative predictions returned `pure_floor_closed`. Those calls spent 5,856,362 units, 56.8% of fourth-job search work. Their share shrinks to 1.72% of all search work and 0.040% of total work, before any cost of checking or using the freed slot.

The [job ledger analysis](flow_actions_jobs.py) assigns each job its actual kind, completion reason, score reduction and incremental work. The native [pure refinement producer](../../src/larch3_plateau_pure.cpp#L329) can group children at unresolved nodes. On an already binary tree whose states have been optimized, no new grouping can improve the score. A remaining unresolved node gives no guarantee of a strict gain. This observation concerns the pure producer only. Other [menu entries](../../src/larch3_plateau.cpp#L149) can change existing partitions.

The [scheduler](../../src/larch3_plateau.cpp#L672) restarts its menu after a successful admission changes the grammar generation. Thus a succession of improvements can keep spending its one-job slices on pure refinement. A scheduler could retain the unresolved-node count on the exact committed witness and consult it before the [per-column pass](../../src/larch3_plateau_pure.cpp#L81). A zero count and a verified fixed-topology optimum allow advancing past pure refinement. They supply no reason to skip other producers or stop global proof search. This experiment runs the unmodified schedule, so the recorded cost of a flat job is an opportunity estimate.

## Reproduction

Use the original checkout and archive paths for read-only checks. Python needs NumPy. Select a CPU list allowed on the host.

```bash
export OPENBLAS_NUM_THREADS=1
A=../ogi-phylo-results/atg-realize.tKbsBRi2
B=../ogi-phylo-results/atg-survive.CYM2Q0qV
C=../ogi-phylo-results/atg-geometry.ymScrxGV/fresh
Q=../ogi-phylo-results/atg-flow.32u9r9gL/fresh
CPU=5,6,7,8,9,10,11,12
python3 -B docs/atg/flow_actions_grade.py "$Q" --cpus "$CPU" --check
python3 -B docs/atg/flow_actions_jobs.py "$Q" --prior "$C" --cpus "$CPU" --check
```

For a full replay use an empty directory `NEW`. Only reuse decisions with identical prefix bytes.

```bash
python3 -B docs/atg/flow_actions.py "$NEW" --prior "$A" "$B" "$C" --install "$B/final/install" --cpus "$CPU"
python3 -B docs/atg/flow_actions_jobs.py "$NEW" --prior "$C" --cpus "$CPU" --calibrate
cmp "$Q/physical/test.jsonl" "$NEW/physical/test.jsonl" && cp -r "$Q/predict" "$NEW/predict"
python3 -B docs/atg/flow_actions_grade.py "$NEW" --cpus "$CPU" --grade
python3 -B docs/atg/flow_actions_jobs.py "$NEW" --prior "$C" --cpus "$CPU" --grade
```
