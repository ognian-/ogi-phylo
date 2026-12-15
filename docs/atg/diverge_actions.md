# E4.1–E4.2 · Four jobs on 240 new founders

The [replication panel](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions) restores the full twelve-action comparison after the [600-founder disagreement study](flow_confirm_actions.md). All twelve actions run on every founder regardless of the predictions. This permits measuring the absolute score and work of each fixed action, together with the paired differences between actions.

**Reusing a stored root genome saved 582 terminal points across 720 matched pairs.** Its local search cost was lower by 10,207,803 units, but its proof verification cost was higher by 1,252,951,923 units. The overall cost increased by 1,220,788,108 units. Which submission helps depends on how much of the budget is available for verification.

## What survives four jobs

These are sums over three partners per founder. Each comparison holds the requested contact pair fixed. Smaller numbers are better.

| Submission | After action | At arrival | Job 1 | Job 2 | Job 3 | Job 4 | Search work | Whole run work |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Packed | 302,645 | 302,297 | 269,161 | 247,743 | 239,276 | 239,056 | 174,517,437 | 6,590,639,167 |
| Graft | 302,067 | 301,830 | 268,530 | 247,067 | 238,660 | 238,474 | 164,309,634 | 7,811,427,275 |
| Split | 302,553 | 302,234 | 269,117 | 247,619 | 239,143 | 238,918 | 183,493,322 | 5,956,690,951 |

Graft supplied a more expensive donor than packed in 696 pairs. Yet its immediate chart was strictly cheaper in 257 pairs and more expensive in none. The [paired contrasts](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/pairs.tsv) show 214 wins after the next donor arrived. Of these, 120 won at termination, four tied and 90 reversed. Only 67 stayed strictly ahead at every search boundary. The terminal balance over all pairs was 139 wins and 100 losses. The three partner comparisons within each founder share observations and continuation. Summing first within each founder gives 76 wins and 51 losses.

Split saved 138 terminal points and 633,948,216 whole-run units relative to packed while spending 8,975,885 more local search units. This comparison changes the number and order of submissions, whereas graft changes the stored assignment on the same submitted topology.

## Design

[Generation](diverge_actions.py) uses seed 7719306. The [roster](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/held/founders.json) fingerprints the reference and every named leaf state. All 240 fingerprints are unique and disjoint from the five previous panels totaling 984 founders, including four pilots. Case names restart at `test-000`. Use seed and case together when joining archives.

Each founder has the [same menu as E0](geo_actions.md). Four trees define the prefix. One anchor and three same-root partners give nine submissions under three packaging rules. Packed supplies one optimized tree, graft supplies the same topology with the root genome of a prior donor, and split supplies two trees. Controls include no submission, the anchor alone and a cross-root pair. Stored labels affect which combinations enter the grammar. The chart may optimize the states again.

The [launch manifest](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/held/PLAN.json) pins inputs, scripts, executable and replay helper. The [prefix](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/physical/test.jsonl) digest is `608c59ac3bf60451e5b3a70c6626b12e37dedb71fb4eeae4e2de404cc5566fa4`. After each action the controller admits the same exogenous donor for that founder and attempts four unguided search jobs, one per slice. The seeds run from 788039 through 788042. Each proof production receives 250,000 units. The design disables extra proof candidates.

The launch records a separate independent proof replay per solve. Grading starts after the [forecast lock](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/predict/freeze.json). It reuses the [E3 grader](flow_actions_grade.py) and [branch checks](geo_actions_grade.py), including the exact prefix within each founder, every donor and snapshot pin, the installed contacts and the committed chart values around the intervention. Stored-grammar DP and finite enumeration give two checks of the physical prices. The grader also checks each committed TREE after arrival and after each job, including the reference edge, and reconciles the exported witness and proof bracket with the replay.

All [2,880 branches](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/held/SUMMARY.json) passed. The writer admitted all 3,600 action donors and all 5,040 requested contacts. Of 2,880 external donor submissions, 28 left the grammar unchanged. Every one of the 11,658 proof attempts passed replay. The final job score, exported TREE and verified upper bound agreed in all runs. The global lower bound stayed constant across the twelve choices on each founder.

The [native table](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/held.tsv) reports checked TREE totals, proof endpoints and total work. Work includes intake, session counters, price and recovery, proof production and verification. The [continuation table](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/search.tsv) measures changes in the session counters since arrival. Its `search_work` adds chart, membership and producer work, and `search_session` also includes publication and trace costs. Native and external replay CPU are separate. Equal job counts do not guarantee equal work.

## Checking the fourth job

The [rule fixed in E3](flow_actions.md) predicts a strict fourth-job gain if the witness committed after job three contains a node with more than two children. We reconstructed the E0 calibration and matched the original [rule and calibration digest](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/productivity/PLAN.json) before opening these responses. The [diagnostic](flow_actions_jobs.py) uses only the third witness topology for this decision. That information becomes available during continuation, after the initial intervention decision.

The [pure refinement producer](../../src/larch3_plateau_pure.cpp#L329) groups children at unresolved nodes. A binary tree with optimal state assignments has no further pure refinement. Unresolved nodes do not in general guarantee an improvement. The [scheduler](../../src/larch3_plateau.cpp#L672) restarts its menu when a successful admission changes the grammar generation. A run of successful refinements can therefore keep spending one-job slices on this same producer. Skipping a provably flat pure job would leave other menu entries available and convey no all-topology lower bound.

All [11,520 jobs](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/actions/productivity/fresh.tsv) ran pure refinement. The third witness was binary in 2,742 branches and all their fourth jobs were flat. Each remaining branch had exactly one unresolved split. All 138 improved at job four, saving 858 points across 26 founders. The flat calls spent 11,713,589 local units, 52.2% of fourth-job search work but only 1.69% of all search work and 0.043% of total work. These are measured costs before allowing for the expense of checking or using the freed slot.

| Job | Strict gains | Founders with gains | Score saved | Local search work |
|---|---:|---:|---:|---:|
| 1 | 2,880 | 240 | 132,864 | 219,127,499 |
| 2 | 2,880 | 240 | 85,826 | 224,468,123 |
| 3 | 2,880 | 240 | 33,813 | 227,814,032 |
| 4 | 138 | 26 | 858 | 22,445,725 |

## Reproduction

Use the original checkout and archive paths for read-only checks. Python needs NumPy. Select a CPU list allowed on the host.

```bash
export OPENBLAS_NUM_THREADS=1
A=../ogi-phylo-results/atg-realize.tKbsBRi2
B=../ogi-phylo-results/atg-survive.CYM2Q0qV
C=../ogi-phylo-results/atg-geometry.ymScrxGV/fresh
D=../ogi-phylo-results/atg-flow.32u9r9gL/fresh
E=../ogi-phylo-results/atg-flow.32u9r9gL/confirm
Q=../ogi-phylo-results/atg-diverge.J37CS3H5/fresh
CPU=5,6,7,8,9,10,11,12
RUN=docs/atg/diverge_actions.py
JOBS=docs/atg/flow_actions_jobs.py
python3 -B "$RUN" "$Q" --cpus "$CPU" --check
python3 -B "$JOBS" "$Q" --prior "$C" --cpus "$CPU" --check
```

For a native rerun, set `NEW` to an empty directory and reuse the decisions only if the prefix bytes agree.

```bash
python3 -B "$RUN" "$NEW" --prior "$A" "$B" "$C" "$D" "$E" --install "$B/final/install" --cpus "$CPU" --launch
python3 -B "$JOBS" "$NEW" --prior "$C" --cpus "$CPU" --calibrate
cmp "$Q/physical/test.jsonl" "$NEW/physical/test.jsonl" && cp -r "$Q/predict" "$NEW/predict"
python3 -B "$RUN" "$NEW" --cpus "$CPU" --grade
python3 -B "$JOBS" "$NEW" --prior "$C" --cpus "$CPU" --grade
```
