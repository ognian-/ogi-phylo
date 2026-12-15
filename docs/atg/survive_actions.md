# How long does a cheaper installation last?

This [validation run](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions) repeats the [physical submission study](realize_actions.md) with a new seed, the same native settings and all twelve actions per founder. Reusing an old root genome saved 107 points when the external donor arrived. It cost 18 points after one search job and saved 91 points after two. **A schedule that rewards the cheapest immediate chart can select a submission that loses by the intended stopping time.**

## What was held out

All 60 founders are synthetic. We retained the two competing partitions and the triplet choices of the earlier experiment. The [roster](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/held/founders.json) fingerprints the reference together with sorted named leaf states. All 60 fingerprints are distinct and disjoint from the 144 earlier founders, including four pilots. Case names restart at `test-000`. Use the pair of seed and case as the identifier. The new seed is 7719302 and the old one is 7719301.

The [runner](survive_actions.py) pins every input and launches the whole slate regardless of any forecast. Each run starts with four trees. One anchor contact and three alternative partners are selected from prefix information. For each partner, `packed` submits both contacts on one optimized tree and `graft` submits the same topology with an existing root genome and conditionally optimized descendants. The grammar can freely reassign those states. The `split` alternative submits two trees. Controls include no proposal, the anchor alone, and a cross-root pair.

The next donor is identical within a founder. The comparison uses the physical chart after each admission, because the command stages even the future donor file in advance. Each search then receives two unguided slices of one job each, with 250,000 production work units per proof attempt. Each solve has an independent native evidence replay. The grader checks the [forecast lock](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/freeze.json) before opening outcomes. It reconstructs the prices of the prefix, action and next donor by stored-grammar DP and independently by enumerating the choices sharing each stored root label.

The [720 runs](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/held/SUMMARY.json) admitted all 900 action donors and all 1,260 requested contacts. Five subsequent submissions left the grammar unchanged. All 2,160 proof attempts passed replay. Every exact prefix, action and arrival score matched both reconstructions. The terminal upper bound always equaled the checked TREE score. Paired lower bounds were unchanged.

The earlier study used executable `d7469a11…` and this one used the earlier study's final release `590c223a…`. A separate [cross-build check](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/parity/compare.tsv) repeated every action on the first and last founders of both earlier cohorts. All 48 endpoints, literal hashes and search meters agreed. Excluding timings, 35 rows differed only in verification work and hence total work, by −12 to +10 units.

## What survives

The [matched submissions](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/held/packing.tsv) have the same intended contact pair. Below are sums over 180 choices per method, three correlated choices for each of 60 founders. Smaller scores, gaps and work counts are better.

| Method | After action | At arrival | Job 1 | Job 2 | Verified gap | Search work | Whole run work |
|---|---:|---:|---:|---:|---:|---:|---:|
| Packed | 75,509 | 75,408 | 66,719 | 61,615 | 39,625 | 27,957,397 | 1,590,283,921 |
| Graft | 75,388 | 75,301 | 66,737 | 61,524 | 39,534 | 26,392,448 | 1,992,792,370 |
| Split | 75,493 | 75,400 | 66,779 | 61,629 | 39,639 | 29,491,288 | 1,362,444,168 |

Graft increased accessible support in 178 pairs and cost more on the submitted tree in 176. It won 55 immediate comparisons and lost none. At arrival, 45 grafts won and none lost. Only 22 of those 45 remained strict wins after two jobs, one tied and 22 reversed. Across all 180 choices the terminal balance was 24 wins and 26 losses. Summing by founder gives 14 wins and 15 losses. Split lost 14 terminal points in aggregate despite saving 227,839,753 units of whole-run work. Graft saved 1,564,949 units of search work but cost an additional 406,757,929 in verification. The two budgets give different incentives.

## Reading the counters

The [native table](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/held.tsv) separates checked terminal TREE, reference-edge cost, replayed lower and upper bounds, and cumulative work. Work includes intake, physical session counters, proof production and verification, price and recovery. Forecasting, experiment generation and external replay are outside this meter. Native and external replay CPU are separate fields.

The [search table](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/search.tsv) takes the difference between session counters at the final commit and at arrival. `search_work` adds chart, membership and producer work. `search_session` also includes publication and trace work. All routes are unguided here. These counters isolate continuation from donor preparation and proofs.

To assess unequal cost per job, the [work analysis](survive_actions_work.py) freezes three ceilings from all 1,680 earlier runs using the pooled cumulative search costs at jobs one and two. The [nearest-rank quartiles](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/caps.json) are 74,681, 103,409 and 150,909. For each new action the [budget table](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/budgets.tsv) retains the last complete commit at or below each ceiling, falling back to arrival when even one job costs too much. It checks the stored TREE and reference-edge score at each step. This retrospective comparison excludes incomplete jobs and overhead outside the search meter. A deployment that must predict job cost in advance may incur overrun or leave capacity idle.

The [paired comparisons](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/paths.tsv) separate the effect of getting another job from differences at the same job count. The first three count columns cover all 720 runs. The last three cover the 180 matched graft and packed submissions. Positive savings favor graft.

| Search ceiling | Zero jobs | One | Two | Graft saved | Different job counts | Saved in those pairs |
|---|---:|---:|---:|---:|---:|---:|
| 74,681 | 382 | 338 | 0 | 1,351 | 29 | 1,366 |
| 103,409 | 9 | 711 | 0 | 51 | 1 | 69 |
| 150,909 | 0 | 389 | 331 | 736 | 29 | 721 |

At the median ceiling one pair accounts for more than the entire net gain. A useful scheduling comparison would predict both the chance of finishing another job and the distribution of its incremental gain. A large aggregate advantage near a job boundary alone says little about topology quality at equal depth. This study measures behavior in a synthetic family under one scheduling policy.

## Reproduction

Run from the repository root with the archived directories at their original paths. Python needs NumPy and the CPU list must be allowed on the host.

```bash
PRE=../ogi-phylo-results/atg-realize.tKbsBRi2
Q=../ogi-phylo-results/atg-survive.CYM2Q0qV
CPU=7,8,9,10
python3 -B docs/atg/survive_actions.py "$Q" --cpus "$CPU" --check
python3 -B docs/atg/survive_actions_work.py "$Q" --check
```

For a new replay set `NEW` to an empty directory. The same seed reproduces the fresh validation slate. The archived choices are usable only with the identical prefix manifest.

```bash
python3 -B docs/atg/survive_actions.py "$NEW" --cpus "$CPU" --prior "$PRE" --install "$PRE/final/install" --launch
python3 -B docs/atg/survive_actions_work.py "$NEW" --calibrate
cmp "$Q/physical/test.jsonl" "$NEW/physical/test.jsonl" && cp -r "$Q/predict" "$NEW/predict"
python3 -B docs/atg/survive_actions.py "$NEW" --cpus "$CPU" --grade
python3 -B docs/atg/survive_actions_work.py "$NEW" --grade
```
