# How many distinct continuations are worth buying?

**The fifty-response queue saved 48 points against the full queue with the same allowance on 120 new founders.** Nine founders gained, one lost and 110 tied. The paired 95% interval was [14, 92]. Fewer redundant calls helped, but the simpler current-topology grouping saved 49 points. These results establish that grouping can help here. They leave open how much distinguishing all fifty arrival responses adds under a tight budget.

[Per-founder charges](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/costs.tsv) · [Policy totals](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/summary.tsv) · [Class audit](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/groups.tsv) · [Deployment protocol](#design)

## Prospective results

Each queue had the same 120 million unit allowance per founder, including forecasting and an external evidence replay after every solve. A policy could retain a balance. The whole menu's hindsight minimum totaled 39,900. Smaller scores are better. The CPU column sums prediction, solve and external replay time over the 120 founders. The no-floor count indicates founders where the policy obtained no replayable lower bound under the proof caps.

| Queue | Calls | Final score | Missed founders | Charged billions | CPU seconds | No floor |
|---|---:|---:|---:|---:|---:|---:|
| Hold | 120 | 40,269 | 44 | 2.261 | 191.80 | 27 |
| Greedy | 120 | 40,175 | 44 | 2.314 | 206.81 | 20 |
| Full price order | 391 | 39,982 | 17 | 7.478 | 674.36 | 9 |
| Current topology | 277 | 39,933 | 7 | 5.439 | 486.26 | 16 |
| Ten sampled responses | 303 | 39,934 | 11 | 5.942 | 530.40 | 16 |
| Fifty responses | 329 | 39,934 | 11 | 6.473 | 576.32 | 16 |
| Cheap representative | 328 | 39,934 | 11 | 6.500 | 591.96 | 10 |
| Cheap plus reserve | 356 | 39,934 | 11 | 7.031 | 641.12 | 9 |

The fifty-response policy reduced joint charges by 13.4% and CPU by 14.5% relative to full price order while improving its score. Using the historically cheaper member reduced the native work slightly but cost extra external replay time. Its main advantage was finding lower bounds on six additional founders. The reserve recovered one more. There is a reason to consider a second class member when proof availability matters.

**Why did current grouping look so good?** It finished ahead of fifty responses on five founders by a combined 15 points. A queue can spend its balance distinguishing futures which never arrive. On [test-087](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/dispatch/test-087.json), the reverse happened. Cross cost 391, followed by eleven ties at 392. Current grouping chose cross and hold and ended at 312. The third choice of the full queue was 0-packed, ending at 314. Both donor-aware queues bought 0-graft as their third trial. It improved to 390 on arrival, then 333, 308 and 298. This one founder recovered 14 points.

### Changing the allowance

These three prospective comparisons charge native work and forecast time. External replay still runs but its CPU is reported separately. Each cell gives total shortfall from the twelve-action minimum, followed by the number of calls. The last row is a retrospective sum including otherwise unrequested trials.

| Allowance | Full | Current | Ten | Fifty |
|---|---:|---:|---:|---:|
| 32 million | 98 / 334 | 40 / 250 | 58 / 265 | 71 / 280 |
| 44 million | 52 / 547 | 20 / 306 | 14 / 354 | 21 / 400 |
| 64 million | 8 / 896 | 14 / 333 | 0 / 412 | 0 / 484 |
| Uncapped | 0 / 1,440 | 14 / 334 | 0 / 422 | 0 / 501 |

The uncapped fifty-response queue kept all 120 menu minima with 64.9% less native work. This comparison shares the [earlier audit's](diverge_labels.md) hindsight limitation. Here, the 64 million allocations also attained all minima during prospective dispatch. The ten-response policy achieved this despite combining 19 action pairs with unequal final scores. A coarser grouping can work if the missed trajectories rarely supply the best choice.

Among the 4,061 equal-response pairs in the full panel, every pair finished with the same score. All 4,061 differed in total native work. In 282 pairs only one branch supplied a lower proof. Treat equal predicted responses as a reason to share a queue position only.

## Exploratory allocation by shared future

After dispatch began we used the [locked refinement forecasts](response_intervene_pure.py) to ask a second question. If two actions attain their best results on different donors, how many actions are needed to obtain the best possible result for every donor in the model?

For selected actions S and predicted final cost c(a,d) under donor d, keep the minimum m(d) over S. Start with the action minimizing the expected terminal score. Choose the next action a maximizing the sum of p(d) max(0, m(d) − c(a,d)). Stop at zero marginal benefit. The weighted version divides the benefit by the historical native cost estimate for that action. The [implementation](response_schedule_envelope.py) uses common donor coordinates and integer probability masses. An independent shuffle within each probability stratum preserves action means while breaking the alignment.

An exact small-menu control gives each action a bit mask of the donors on which it attains the best score of all twelve. The DP stores the minimum estimated cost to cover a union of masks after considering each action once. The result is a minimum-cost cover of the **forecast** optima. It uses no realized donor. This DP is practical on a twelve-action menu. It does not certify parsimony or justify transferring receipts.

| Readout under 44 million | Calls | Score | Forecast CPU seconds | Native billions | Missed founders |
|---|---:|---:|---:|---:|---:|
| Full price order | 547 | 39,952 | 0.03 | 3.763 | 13 |
| Fifty responses | 400 | 39,921 | 12.72 | 2.827 | 7 |
| Sort response representatives by predicted mean | 401 | 39,900 | 14.75 | 2.837 | 0 |
| Greedy marginal benefit | 230 | 39,900 | 14.83 | 1.678 | 0 |
| Marginal benefit per estimated work | 231 | 39,900 | 14.84 | 1.680 | 0 |
| Independent shuffle | 329 | 39,901 | 15.15 | 2.332 | 1 |
| Minimum-cost cover | 228 | 39,900 | 15.12 | 1.648 | 0 |

Without a budget cutoff the marginal rule covered all 6,000 scenario minima with 235 trials. The exact cost cover used 233. Under the 32 million allowance both policies missed just one point. This specialized preview models four pure refinements. Its transfer to other producers requires checking.

These [additional queues](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/envelope.tsv) were scored retrospectively against identical physical executions. Forecast charges include prefix capture, classification, [packed score simulation](response_intervene_bits.py) and queue construction. During the oracle pass 27 external replays took over four CPU seconds. All of them ran after prospective admissions ended. The [120 million sensitivity](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/envelope_summary.tsv) overran on test-031 for marginal, shuffle and cover, invalidating those three equal-budget comparisons. Marginal benefit per estimated work stayed within budget on every founder and attained all 120 menu minima in 226 calls. A fresh prospective comparison is needed.

## Design

The [earlier audit](diverge_labels.md) saw a 65.2% reduction in retained native work after grouping action trajectories in hindsight. The [new experiment](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/) makes the decision to launch before seeing the action outcome. It asks whether that grouping helps when full evaluation is unaffordable.

* [Generate](response_fresh.py) 120 new menus with seed 7719307. Their reference and named leaf fingerprints are unique and disjoint from the [1,224 previous cases](../../../ogi-phylo-results/atg-response.ipIBLdJA/fresh/actions/held/founders.json). Each menu contains hold and eleven physical submissions. Every sibling action receives the same exogenous donor, followed by four search rounds with one job each.
* [Lock](response_schedule_lock.py) a queue per policy and menu, using the prefix only. The [forecast lock](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/freeze.json) pins inputs, timing, predictions, secondary samples, budgets and analysis. The [native launch record](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/start.json) also pins the [intervention decisions](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/freeze.json), dispatcher and native accounting helper.
* [Dispatch](response_schedule.py) one request at a time for each allocation. Write a request before starting the process. Stop when the next reserve would exceed the allowance or the queue runs out. The only feedback to a queue is its own spending. If several policies ask for precisely the same action on the same input with the same settings, execute it once and charge each of them in full. Every different action gets its own grammar and proof replay. No forecast authorizes transferring proofs, witnesses or membership between actions.
* [Check each branch](response_work.py) against the frozen executable, settings, physical input and independent verifier. The score is the independently checked minimum witness score at the last round. The lower bound or receipt upper can be unavailable after a proof stop. Such a branch still gets charged and evaluated on its checked tree. A certificate interval is a separate outcome.
* Once all policy logs in a panel are sealed, run the actions no policy requested. This second pass supplies [all twelve scores](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/actions/held.tsv) for oracle comparisons. [Grade](response_schedule_grade.py) the smallest final score of any admitted action against the best score of all twelve. The primary comparison is total saving of fifty-response grouping against the full queue at the joint cap. Use 5,000 paired whole-founder resamples and a 95% percentile interval with seed 839196. Other comparisons are descriptive.

### How to build a queue

Use ascending pre-arrival chart cost. On ties prefer hold, then the [published order](survive_predict.py). A full queue offers every action. Greedy stops after one. The hold control submits nothing.

Form a class when two actions select the same named topology at every coordinate of their response vector. Coordinate identity matters. Current uses one pre-arrival winner. Sample simulates ten hypothetical donors drawn without replacement with seed 396133. Response simulates all fifty. The [simulator](diverge_exact.py) keeps the donor index shared across actions and chooses a coherent chart product at each changed parent, permitting internal state reassignment. Use the first action in each class and keep the class order.

Cheap keeps that class order but takes the representative with lowest estimated native work. For each of the twelve action IDs, sum the native bills across the 240 previous founders after clipping their internal verification charges at seven million. Reserve appends one additional member where available, again in class order, choosing the next cheapest member. Under these policies a representative may have a different current price than the highest-ranked member.

### Work and reproducibility

Each founder receives a separate 120 million unit allowance per policy. The primary charge equals native work plus a conversion of forecast and external replay CPU at 12.5 million units per second, rounded up per charge. This is the aggregate throughput of the previous native solves rounded from 12.524 million. The common menu and its quotes are given. All policies pay to parse and order it. The grouped policies also pay to capture and validate the prefix and run their own classification. Training data generation, one-time historical summaries, Python import, orchestration and the extra oracle runs sit outside those charges. External replay is a distinct process tree and occurs after every solve.

Native work includes intake, publication, tracing, chart and membership checks, search, proof production and internal verification. Native proof production has a hard total of 1.25 million units, including a limit of 250,000 per proof. Internal replay has a hard total of seven million. The scheduler requires room for 16 million native units and four seconds of external replay before launching each action. These reservations are conservative admission rules. It settles the actual bill after each call, rejecting any native overrun or aggregate budget violation. The native process has no single cutoff across all producer and replay counters. Unspent work remains with its own founder.

Separate native sensitivities use 32, 44 and 64 million units with the same forecast charge and 16 million admission rule, tracking external CPU separately. The [post-run diagnostic](response_schedule_frontier.py) scans completed prefixes at seven cutoffs by CPU, the primary tariff and a fixed one-second replay proxy. It ignores the unfinished next call, so its points describe allocation sensitivity without the launch guard. Fresh CPU readings can change admission near a threshold. Check mode uses the original readings.

### Transfer checks

On the first 32 founders, keep the same predictions and vary one condition at a time. In the [three-flip panel](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple/), a donor changes three exposed slots instead of two. The root and top-state laws remain unchanged. The forecast still assumes two flips. In the [producer panel](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/producer/), restore the original donor and allow two jobs per round. This enables paid moves. Treat these as matched sensitivity checks on the same founder sample.

The [first three-flip attempt](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple-first/) failed its budget check. At a time of high host load two external replays took 6.86 and 7.16 CPU seconds. Cumulative charges reached 130,738,962 on test-029 and 135,613,319 on test-030. The [dispatcher rejected](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/run.log) the panel. We kept the partial run and restarted **all** three-flip founders with the same input, decisions, tariffs, reserves and budgets on four workers instead of eight. The [repeat audit](response_audit.md#the-transfer-run-that-exceeded-its-reservation) found identical witnesses, score trajectories and brackets on all 285 overlapping calls. Timing and verification charges varied, and 14 of the 30 complete first-pass logs changed which joint requests they could afford. The observed overrun is a deployment limitation. A strict service cap needs a process CPU limiter for external replay, with an explicit unfinished status when a check runs out of time.

[Under three flips](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple/summary.tsv), full and fifty-response queues tied on every founder under the joint allowance. They spent 111 and 87 calls, respectively, and each had 16 points of total loss against the 10,411 oracle. Current grouping missed by 14 in 68 calls. All 1,231 pairs grouped by the fifty scenarios had equal final scores.

The [terminal forecast cover](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple/envelope_costs.tsv) missed one optimum by four points even uncapped. On test-025, cross covered every two-flip optimum. Under three flips it reached 399. Either 1-packed or 1-graft attained 395. This example separates matching an entire family of forecast outcomes from protecting against a change to the family itself.

A [post-hoc union experiment](response_schedule_union.py) added all sixty three-flip coordinates from an [independent forecast](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/forecast.json). On each menu, solve the exact cover for 50, 60 and 110 coordinates, respectively. Check the result against all potentially cheaper subsets and evaluate the same choices under both actual donor laws. The [union cover](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/union.tsv) required 67 calls per panel across the 32 founders and preserved all 64 menu minima. The two-flip cover used 59 and missed test-025. The three-flip cover used 66 and happened to preserve every realized minimum on both panels. This comparison measures coverage only, outside the prospective budget experiment.

[Under the mixed producer](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/producer/summary.tsv), 384 branches executed 2,299 pure jobs, 768 paid jobs and five repairs. All 1,231 same-response pairs preserved terminal scores. Full and fifty-response queues tied again under the joint allowance. This time they spent 98 and 80 calls and each missed the 10,155 oracle by 13 points. Current grouping missed three points in 66 calls. By contrast, the terminal cover fitted to the pure producer lost 13 points on three founders even without a budget limit. Selecting actions by a shared predicted arrival was more portable here than dropping them by predicted terminal cost.

| First 32 founders, joint allowance | Oracle | Full loss / calls | Current loss / calls | Ten loss / calls | Fifty loss / calls |
|---|---:|---:|---:|---:|---:|
| Original | 10,434 | 14 / 116 | 4 / 71 | 10 / 85 | 10 / 89 |
| Three flips | 10,411 | 16 / 111 | 14 / 68 | 16 / 83 | 16 / 87 |
| Two jobs per round | 10,155 | 13 / 98 | 3 / 66 | 7 / 77 | 13 / 80 |

Across the three completed panels 2,208 unique executions supplied 7,322 independently replayed proofs. The primary panel requested 1,138 executions before opening the oracle pass. The three-flip and mixed panels requested 298 and 282. The 285 executions in the rejected attempt are excluded from all totals.

## Reproduction

Run from the checkout with NumPy and SciPy installed. Set the CPU list to cores allowed on the host. The archived pinned executable and verifier are in the sibling results repository. The checks use the recorded absolute archive paths.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-response.ipIBLdJA
CPU=0,1,2,3
python3 -B docs/atg/response_schedule_lock.py "$Q" --check
python3 -B docs/atg/response_schedule.py "$Q" --check --cpus "$CPU"
python3 -B docs/atg/response_schedule_grade.py "$Q" --check
python3 -B docs/atg/response_schedule_frontier.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'response_schedule_test.py'
~~~

For a fresh timed run, create a sibling directory and run both forecast locks before dispatch. Include the exploratory diagnostics after generating the independent preview timings.

~~~sh
N=$(mktemp -d ../ogi-phylo-results/atg-response.XXXXXXXX)
python3 -B docs/atg/response_fresh.py "$N"
python3 -B docs/atg/response_schedule_lock.py "$N"
python3 -B docs/atg/response_intervene.py "$N"
python3 -B docs/atg/response_schedule.py "$N" --cpus "$CPU"
python3 -B docs/atg/response_schedule_grade.py "$N"
python3 -B docs/atg/response_schedule_frontier.py "$N"
python3 -B docs/atg/response_intervene_speed.py "$N"
python3 -B docs/atg/response_schedule_envelope.py "$N" --forecast
python3 -B docs/atg/response_schedule_envelope.py "$N"
python3 -B docs/atg/response_audit_lock.py "$N"
python3 -B docs/atg/response_schedule_union.py "$N"
~~~

The four final commands accept `--check` when run against the original archive. The [timing sensitivity](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/frontier.tsv) includes fixed replay tariffs to isolate machine variability.
