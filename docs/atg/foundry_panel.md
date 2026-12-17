# Starting intervention before the first optimization job

**Start paths early.** Every founder benefited at job four, and 50 of 64 still benefited after four identical follow-up jobs. The best eight-job sum came from compensation-guided admissions. Its advantage over the two cheapest strict donors is uncertain. The spectral choice beat the direct forecast at a common native work allowance, with almost all its advantage coming from affordability and early admissions. Greedy still beat both forecasts.

## Results

Scores sum over 64 new founders, lower is better. Each row starts at 28,151. The job columns compare fully executed trajectories. The 64M column stops at the last affordable checkpoint per founder, and the next column adds the Python menu and model tariff. The last column gives total native work over full trajectories in billions of units.

| Opening | Admission | Job 2 | Job 4 | Job 8 | 64M | 64M with planning | Work |
|---|---:|---:|---:|---:|---:|---:|---:|
| Ordinary, late 5M | 28,151 | 23,030 | 22,244 | 20,102 | 22,829 | 22,829 | 9.17 |
| Path-first 5M | 28,151 | 20,441 | 19,996 | 19,869 | 21,826 | 21,826 | 9.23 |
| Wide first | 28,151 | 20,441 | 19,996 | 19,869 | 21,826 | 21,826 | 9.24 |
| Greedy | 21,498 | 20,271 | 19,894 | 19,766 | 20,943 | 21,072 | 8.54 |
| Diversity | 28,151 | 20,441 | 19,996 | 19,869 | 21,529 | 22,186 | 8.97 |
| Compensation | 21,502 | 20,250 | 19,884 | **19,755** | 21,032 | 21,177 | 8.58 |
| Minimax | 21,500 | 20,273 | 19,896 | 19,768 | **20,942** | **21,071** | 8.53 |
| Spectral | 21,995 | 20,416 | 20,024 | 19,857 | 21,058 | 21,293 | 8.55 |
| Adaptive | 22,647 | 20,435 | 20,286 | 19,894 | 21,172 | 21,524 | 8.68 |
| Direct forecast | 26,479 | 20,493 | 19,996 | 19,826 | 21,545 | 22,271 | 9.03 |
| Late 1M | 28,151 | 23,030 | 22,244 | 20,102 | 22,829 | 22,829 | 9.17 |
| Path-first 1M | 28,151 | 20,830 | 20,397 | 19,891 | 21,603 | 21,603 | 9.04 |
| Refine then wide, supplemental | 21,557 | 20,429 | 20,034 | 19,845 | 21,215 | 21,215 | 9.03 |

[Per-founder outcomes](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/results.tsv) · [Totals](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/totals.tsv) · [Paired contrasts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/contrasts.tsv) · [Reversals](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/reversals.tsv)

### Exposure and transfer

**The first large gain mostly evaporated.** Paths ran in 255 of the first 256 job slots under path-first and zero under ordinary. The lead of 2,248 after four jobs shrank to 233 at job eight, with a paired 95% interval of [157, 310], 50 wins, 3 ties and 11 losses. The 64M lead was 1,003 [465, 1,460]. At 32M the point estimate reversed to a loss of 389 [−991, 182] on the signed gain scale. A smaller early path allowance saved 223 at 64M over early 5M but lost 22 at eight jobs. Both intervals crossed zero.

In the 16-founder fork after job two, path-first led by 686 on entry and 84 after four common jobs. In the matched exposure experiment, paths then pure led the reverse order by 380 at job two, 58 at job four and 32 [−18, 83] at job eight, with 9 wins, 4 ties and 3 losses. From the independent job-two fork the final difference was 46 at job six. This supports a strong effect of earlier access. Evidence for an enduring order effect after forcing the same visits is weaker.

**The admission ranking changed after search.** Compensation saved 114 [21, 210] at eight jobs over path-first. Its admission improved every founder but 25 ended worse. Against greedy it saved 11 [−3, 29], with 4 wins, 59 ties and 1 loss. Minimax and greedy tied on 63 of 64 terminals. Binary wide skipped every unrefined source due to shape. Refinement supplied 64 actual donors, saving 24 [−76, 126] over path-first at eight jobs. The adaptive controller admitted both donors on all 64 founders. It improved the exact admission price on 54 and never exercised a delayed donor. At job two it chose the short allowance after one producer for 63 founders. It trailed path-first by 290 at job four and 25 [−123, 74] at job eight. This panel tests the schedule change and gives no evidence about the controller's unused delay rule.

**Affordable checkpoints explain much of the spectral result.** Spectral beat direct by 487 [76, 1,013] at 64M, or 978 [420, 1,609] with the planning tariff. At job eight it lost 31 [−131, 72]. The [post hoc decomposition](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/exposure.tsv) assigns only 8 of the 487 points to the 48 founders with the same positive job count. The eight with zero jobs contributed 217 through admission, seven with more jobs contributed 264, and one with fewer contributed −2. Those seven also consumed about 204M less verifier work across complete runs. These are outcome-dependent groups. They help locate a mechanism and cannot identify its causal effect. Greedy beat spectral by 115 [44, 196] at 64M and 91 [31, 158] at eight jobs. Diversity tied path-first on all 64 terminal prices. Its 297-point advantage at 64M came entirely from four founders that could fund additional jobs. Including menu cost changed that comparison to a loss of 360.

The next useful test is to forecast the cost of the next **verified publication** jointly with the gain at a common future horizon. Measure how well an admission predicts both the remaining producer work and whether a verifier can finish before the cap. Keep a producer-only readout alongside the end-to-end comparison so that a better fit to verifier expense is distinguishable from a better topology prediction.

### Proof coverage

The [2,433 continuation receipts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/segments.tsv) cover 722 distinct paid branches, [6,467 checkpoints](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/checkpoints.tsv), [6,588 producer jobs](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/jobs.tsv) and 4,334 verified proof records. There were 127 restarts without a verified proof. Six initial bootstraps alone exceeded 64M, so only their input scores are credited at that allowance. The starting proof has a lower endpoint on 60 founders, totaling 13,592. Missing endpoints stay missing in the row data. Gain comparisons use only matched owners.

Against those 60 matched initial owners, ordinary improved 11 for 13 points, path-first 13 for 15, greedy 13 for 16, compensation 12 for 15, spectral 15 for 19, and adaptive 17 for 21. Separately, ordinary, early and wide controls recovered an endpoint on test-051. Three other initial gaps in coverage persisted. These are synthetic within-branch improvements over the bootstrap. They establish no historical lower-bound record.


## What the comparison measures

The [new roster](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/roster.tsv) contains 64 synthetic 28-tip founders from seed 7719320. The [generator](foundry_panel_generate.py) checks observation identities against 2,176 historical founders and within the new cohort. Each start is the original physical `0.pb` only. A shared-grammar bootstrap, exact chart, proof attempt and independent replay precede all interventions. The `job4` column remains for schema compatibility and equals the initial score. The earlier cohort's four hold jobs and wide offer are absent. This tests early intervention on a designed family with a ten-way root. Extrapolation to natural datasets requires a separate study.

The [plan](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/plan.json), [proposal lock](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/lock.json), [forecast lock](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/lock.json) and [guided dispatch](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/guided-launch.json) bind inputs before each corresponding purchase. Although controls could run during fitting, the temporal lock finished before the first paid continuation. No fresh search outcome entered a nomination. Four [physical selectors](foundry_policy.md) nominate two donors per founder. [Direct and spectral forecasts](foundry_time.md) use the early5 nomination from the same eight-alternative menu. The [controller](foundry_control.py) chooses before jobs one and three using hybrid forecasts and its own completed history. Duplicated ordered donor pairs share one paid trial among fixed selectors, with the full cost restored to each policy. The [mapping](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/guided-map.tsv) identifies those shared observations. Actual assignments, including any optional second admission, are in [guided calls](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/guided-calls.tsv).

* In ordinary, paths become eligible after five jobs on the current plateau. In path-first they are eligible immediately. Both use a 5M path allowance. The late1 and early1 controls use 1M. Each restart and each strict change can reset the menu. In particular late eligibility cannot be reached in the first two pairs separated by a restart.
* All fixed donor treatments use path-first at 5M. The original binary wide control remains in the study even if the input shape prevents a move. Following those skips, we added [refine](foundry_panel_refine.py) on every founder. Native refine tests eight deterministic binary resolutions and wide two-step search, then offers the best strict witness once. This is a supplemental comparison.
* Each branch runs two jobs, restarts from that exact grammar checkpoint for two more, then restarts for the same four-job early5 continuation. The last four jobs share a process and have two publication barriers. The first 16 founders also fork after job two into a fresh four-job early5 continuation. That fork has a separate bill. Active decisions cannot read it.
* Two additional first-16 controls force exactly two paths and two pure visits by alternating singleton restarts, reversing their order, and appending the same four-job continuation. This isolates order under matched opportunity and restart costs. The two extra restarts carry their own proof budgets, so compare those two arms with each other.

## Payment and verification

Every restart uses the previous installed release, unguided seed 788039, 3M cumulative proof production, a 120M verifier ceiling per attempt, no optional proof candidates and proof preflight. The [audit](foundry_panel_audit.py) checks each import, owner binding, source identity, named observations, literal score including the reference edge, available endpoints and every producer settlement. It checks the realized cursor, including the case where a tied admission changes generation within a slice. Independent joint replay checks all published proofs and each final witness. The best replayed all-topology lower endpoint across the prefix and paid branch remains the owner even when a later local tree improves.

The [grade](foundry_panel_grade.py) compares completed jobs and the last affordable published checkpoint, including charge for the initial bootstrap. Native work includes import bytes, all profile and checkpoint acquisition, chart, membership, producer, publication, trace, wide construction, proof production and verification. Intermediate offers within an unfinished slice receive no credit. These are retrospective cuts through complete runs. Online hard-cap behavior remains untested. `score64` means 64M native units **per founder**. `funded64` also charges the complete Python menu cost per founder for each guided rule plus the full prior, fresh and fitting CPU amortized across 64 cases for direct, spectral and adaptive. `full64` further pays the external replay of each reached invocation. These two sensitivity scales use the [historical conversion](response_schedule_lock.py) of 12.5M units per CPU second. CPU frequency varied materially during the run, making these timing comparisons descriptive. The aggregation also exports 16M, 32M, 128M and 256M thresholds. Whole-founder intervals use 5,000 paired resamples at seed 7719320. They have no multiplicity correction.

## Reproduction

The sibling archive contains absolute input pins and invocation logs. From the repository root, validate the existing run as follows. The independent replayer receipts were generated during dispatch. The check commands re-read the archived calls and reconcile their outputs without spending the original search budgets again.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
F=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
python -B docs/atg/foundry_panel_tests.py
python -B docs/atg/foundry_panel_prefix.py "$F" --check
python -B docs/atg/foundry_panel_runs.py "$F" controls --check
python -B docs/atg/foundry_panel_runs.py "$F" guided --check
python -B docs/atg/foundry_panel_refine.py "$F" --cpus 0,1 --check
python -B docs/atg/foundry_panel_audit.py "$F" --check
python -B docs/atg/foundry_panel_grade.py "$F" --check
python -B docs/atg/foundry_panel_exposure.py "$F" --check
~~~

For a fresh purchase create a new sibling archive, run `foundry_panel_generate.py` and `foundry_panel_prefix.py`, then build the physical menu and temporal locks using the linked studies. Run controls, guided, refine, audit, grade and exposure in that order without `--check`. The optional [parallel worker](foundry_panel_lane.py) evaluates disjoint high-index shards of the same locked queue. This run used half-open ranges [49,64) and [37,49) on spare cores, waiting for them to finish before the main dispatcher reached them. Serial dispatch produces the same requested trajectories. The CPU timing fields will vary.
