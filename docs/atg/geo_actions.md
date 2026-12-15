# E0 · Matched physical submissions through four search jobs

The [fresh panel](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh) continues the [two-job study](survive_actions.md) with a new seed, four unguided search jobs and a separate frozen prediction stage. The primary terminal response is the native checked TREE total. Each run also records the exact chart value at the action, on arrival of the next donor and after each job. Lower values are better. The global proof bracket is a distinct outcome.

**The value of a stored root genome changed sign twice.** Reusing an old assignment saved 114 points across the 180 matched comparisons when the next donor arrived. It cost 44 points after job one, then saved 25 after job two and 50 after jobs three and four. The [comparisons](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/pairs.tsv) show how often the early advantage survived. Of the 52 strict arrival wins, 26 remained wins by job four, three tied and 23 reversed. Only 16 stayed ahead through every job.

| Same two requested contacts | After action | At arrival | Job 1 | Job 2 | Job 3 | Job 4 | Final verified gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| Packed | 75,784 | 75,689 | 67,434 | 62,275 | 60,182 | 60,144 | 38,163 |
| Graft | 75,639 | 75,575 | 67,478 | 62,250 | 60,132 | 60,094 | 38,113 |
| Split | 75,757 | 75,677 | 67,543 | 62,393 | 60,241 | 60,216 | 38,235 |

These are sums over three partner choices for each of the 60 founders. At termination graft won 27 comparisons and lost 23. Summing over the three partners before counting gives 18 winning and 11 losing founders. Graft used 2,507,539 fewer local search units but 476,152,793 additional verification units. The overall increase was 469,290,186 work units. Split saved 154,868,239 overall units while losing 72 terminal points.

Two paired examples illustrate the effect of continuation. Both grafts submitted a more expensive donor. Both won at arrival and lost after one job. Their trajectories then diverged.

| Founder and intervention | Submitted TREE | At arrival | Job 1 | Job 2 | Job 3 | Job 4 |
|---|---:|---:|---:|---:|---:|---:|
| test-001 · 1-packed | 386 | 385 | 333 | 313 | 308 | 308 |
| test-001 · 1-graft | 395 | 384 | 334 | 304 | 292 | 292 |
| test-043 · 2-packed | 388 | 387 | 351 | 323 | 309 | 309 |
| test-043 · 2-graft | 391 | 386 | 356 | 329 | 320 | 320 |

Across all twelve arms each of the first three jobs strictly improved all 720 runs. They saved 32,570, 20,641 and 8,561 points respectively. Only 22 fourth jobs improved, saving 127 points across founders test-005, test-042 and test-054. This concentration makes fourth-job productivity a useful separate target for further experiments. The result applies to this finite family and schedule.

## Design

[Generation](geo_actions.py) uses seed 7719303 with the earlier [two-root generator](realize_trials.py). All 60 [named observation sets](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held/founders.json) are distinct and disjoint from the previous 204 founders. The fingerprint includes the reference and every named leaf state. Case IDs restart at `test-000`, so include the seed when joining across studies.

Every founder starts from four literal trees. One anchor contact and three alternative partners come from the prefix. Partner 0 minimizes the current optional pair price. Partner 1 minimizes the previous price among the remaining alternatives. Partner 2 is a seeded choice from the rest. The following interventions all run for every founder, independently of predictions.

| Intervention | Submitted trees |
|---|---|
| `hold` | None |
| `anchor` | One tree with the anchor |
| `cross` | Two trees on competing root partitions |
| `0/1/2-packed` | One optimized tree with both contacts |
| `0/1/2-graft` | The same topology with an existing root genome and descendants optimized conditional on it |
| `0/1/2-split` | One tree for the anchor, then one for its partner |

The clean label comparison is graft against packed at the same partner. Both submit one tree. Reusing an old root label may permit combinations with previously stored children. The chart remains free to reassign internal states. Split changes the count and content of the actual donors too. Three comparisons from a founder share data and a continuation.

The [precommitted slate](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held/PLAN.json) pins candidate bytes, executable and helper before launch. The prefix manifest SHA-256 is `91e7f448f8653e9b5d4dd62c84ae8d76ad2299334d26591c71a9ee8865f64d71`. The external continuation is in a separate file. The controller stages files in advance and commits the common continuation donor only after each action. Each job uses one slice with the same seed across arms. The seeds run from 788039 through 788042. Proof production receives 250,000 units per attempt with no extra proof candidates.

## Checks and interpretation

The [grader](geo_actions_grade.py) requires a balanced [forecast lock](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/predict/freeze.json) before it reads any result. It checks every input and snapshot pin, the order of admissions and the exact named additions. It compares stored-grammar DP with independent enumeration of choices sharing a physical parent, before and after the action and after the exogenous donor. These are checks on a restricted grammar. Only replayed certificates establish all-topology lower bounds.

Each native run has its own independent proof replay. The grader reconciles that receipt to the proof files and native bracket. It prices each committed witness after arrival and at all four job boundaries, including the reference edge, and checks the named observations and exported terminal TREE.

The [verification summary](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held/SUMMARY.json) covers all 2,880 jobs and 2,902 replayed proof attempts. The writer admitted all 900 action donors and all 1,260 requested contacts. Of 720 continuation submissions, eight left the grammar unchanged. Every recorded action price agreed with the two independent physical calculations. The fourth-job score, checked TREE total and verified upper bound agreed in every run. The verified lower bound stayed constant across the twelve actions within each founder.

The [held table](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held.tsv) retains the previous schema and appends `search2`, `search3` and `search4`. Its work sum is intake, session chart, membership, producer, publication, trace, price, recovery, proof production and verification. Native and external replay CPU are separate. The [search table](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/search.tsv) takes the difference between session counters at arrival and after the fourth job. Its `search_work` adds chart, membership and producer work, while `search_session` also includes publication and trace costs. Equal job counts can cost different amounts of work. Forecasting and generation are outside these counters.

## Reproduction

Use the original checkout and archive paths for read-only verification. The scripts use Python with NumPy. Select a CPU list allowed on the host.

```bash
export OPENBLAS_NUM_THREADS=1
A=../ogi-phylo-results/atg-realize.tKbsBRi2
B=../ogi-phylo-results/atg-survive.CYM2Q0qV
Q=../ogi-phylo-results/atg-geometry.ymScrxGV/fresh
CPU=5,6,7,8,9,10
python3 -B docs/atg/geo_actions_grade.py "$Q" --cpus "$CPU" --check
```

For a complete native rerun, set `NEW` to an empty directory. Use the same frozen choices only after checking that the prefix bytes agree.

```bash
python3 -B docs/atg/geo_actions.py "$NEW" --prior "$A" "$B" --install "$B/final/install" --cpus "$CPU"
cmp "$Q/physical/test.jsonl" "$NEW/physical/test.jsonl" && cp -r "$Q/predict" "$NEW/predict"
python3 -B docs/atg/geo_actions_grade.py "$NEW" --cpus "$CPU" --grade
```
