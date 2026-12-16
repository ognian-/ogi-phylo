# Buying the next action after an observed rollout

On 96 fresh synthetic founders, buying the next action by its marginal gain per estimated work reached **all 96 verified menu minima**. Conditioning that choice on the observed search path cut calls from 169 to 135 without losing score. This did not carry over to the longer producer. The adaptive policy repeated the same choices on the first 48 founders with longer continuations and missed four of those minima.

## Four-job results

The [complete menus](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/actions/held.tsv) contain 1,152 verified branches. The policies collectively requested 402 distinct runs before the remaining 750 ran for comparison. Each row of the [allocation summary](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/adapt_summary.tsv) reports what that policy would spend on its own. Scores sum the best purchased score per founder. Misses count founders above the minimum of the twelve verified outcomes. CPU time includes forecasting, deciding, solving and external verification.

| Policy | Calls | Final score | Missed founders | CPU seconds | No lower proof |
|---|---:|---:|---:|---:|---:|
| Full | 274 | 31,736 | 18 | 455.42 | 4 |
| Current | 198 | 31,685 | 10 | 340.97 | 11 |
| Response | 222 | 31,710 | 16 | 376.36 | 11 |
| Single | 96 | 31,690 | 11 | 170.21 | 13 |
| Pair | 148 | 31,651 | 1 | 253.70 | 13 |
| Independent | 162 | 31,664 | 3 | 276.99 | 13 |
| Per work | 169 | 31,641 | 0 | 289.02 | 12 |
| Adaptive | 135 | 31,641 | 0 | 231.15 | 13 |
| Insured | 148 | 31,641 | 0 | 251.98 | 2 |

The [primary comparison](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/adapt_paired.tsv) saved **44 verified points** over Current, with a paired 95% bootstrap interval of [15, 80.025]. Per work won on ten founders and tied on 86. Dropping any one founder left savings of 33 to 44. It spent 29 fewer calls and 51.95 fewer CPU seconds. These results concern this finite menu under a shared synthetic donor law. The interval quantifies variation across founders and excludes timing variation on repeated runs.

The [secondary comparison](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/adapt_costs.tsv) changed the purchased set on 29 founders. Adaptive matched Per work on every verified score while saving 34 calls [23, 46], 630.89 million charged units and 57.87 CPU seconds [39.03, 78.03]. Its 231.15 CPU seconds included 14.51 seconds of forecasting and 0.045 seconds of decision time. Shorter queues also missed one more lower proof. Insured spent 13 additional calls and 20.83 CPU seconds to recover eleven of the thirteen missing proofs. On test-024 no branch had a lower proof. On test-030 an unpurchased branch had one. Coverage here measures whether a checked bound was obtained. It says nothing about strengthening that bound.

[After the first observation](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/adapt_posterior.tsv), Adaptive ruled out at least one donor for 74 founders. It stopped after the first call for 60 founders and after a second for 33. Only three founders needed a third purchase. On 95 founders, no surviving donor predicted further gain. On test-078 the priority remained positive for one of the 38 surviving donors. The reserve blocked a third launch. The two purchases already attained the menu minimum of 289.

## Transfer to the longer producer

The [48 matched menus](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/producer/adapt_summary.tsv) had an oracle score of 15,575. Of 576 actions, the policies requested 209 distinct runs before the remaining 367 ran for comparison. Both horizon and producer change here.

| Policy | Calls | Final score | Missed founders | CPU seconds | No lower proof |
|---|---:|---:|---:|---:|---:|
| Full | 147 | 15,629 | 10 | 201.22 | 4 |
| Current | 95 | 15,579 | 3 | 135.14 | 8 |
| Response | 112 | 15,599 | 7 | 157.43 | 8 |
| Single | 48 | 15,601 | 8 | 70.36 | 8 |
| Pair | 68 | 15,583 | 4 | 97.32 | 8 |
| Independent | 77 | 15,582 | 4 | 109.74 | 8 |
| Per work | 80 | 15,583 | 4 | 113.84 | 8 |
| Adaptive | 65 | 15,583 | 4 | 92.40 | 8 |
| Insured | 73 | 15,583 | 4 | 102.85 | 2 |

Per work finished four points behind Current, with a descriptive [paired interval](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/producer/adapt_paired.tsv) for savings of [−12, 3]. Adaptive matched Per work on every founder. It saved 15 calls and 21.44 CPU seconds [10.33, 33.95]. Eight additional calls by Insured recovered six lower proofs for 10.45 CPU seconds. On one of the two remaining cases the whole menu lacked a replayable lower bound.

After its first purchase Adaptive ruled out at least one donor on 33 founders. It stopped after one, two and three calls on 33, 13 and two founders, respectively. All 48 [final conditional models](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/producer/adapt_posterior.tsv) gave zero remaining improvement at job four. The [actual job-eight losses](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/producer/adapt_costs.tsv) were two on test-024, one on test-027, two on test-033 and three on test-040. This is a risk when using a shorter forecast to decide when to stop.

Test-031 shows a separate risk. Adaptive first bought 1-graft, leaving four possible donors. After 2-packed it kept two possible donors with zero remaining modeled improvement. Both Adaptive and Insured stopped at the menu-best 254. Per work also purchased hold. The observed hold trajectory ruled out all retained donors. On the four-job panel the same two choices achieved the menu-best 259 and a lower bound of 112. Per work’s hold on this founder was the only purchase that left no supported donor in either panel. The [witness audit](adapt_spectrum.md#witness-audit) traced the mismatch to the chart preserving a profile’s position after replacement, which changed the winner of a later tie. The original model is used throughout this comparison, including the mismatch.

## What to observe after buying one action

The [observation diagnostic](adapt_grade_signals.py) was designed after dispatch began. Fix the best expected single action as the first purchase. Compare alternative observations of that same branch. For every hypothetical first observation, choose the second representative maximizing the conditional expected reduction in terminal cost. Stop if all gains are zero. This comparison permits up to two calls per founder and ignores cost. The [separate decision-tree experiment](adapt_value.py) also optimizes the first action.

Read the hypothetical donor as a partition, a physical root genome and eight child choices. The first intervention and the original prefix determine which choices are already available at that exact parent. A newly introduced parent starts with zero choices. Count the slots where the donor supplies a previously unavailable choice. A richer observation keeps their identities and the child alternative introduced at each. These are computed from the purchased input and the arrival. Unpurchased alternative outcomes have no role in the observation.

The scorer reconstructs the realized first donor from its physical bytes only after grading. The first trajectory and selected tree must match its frozen simulation. All post-hoc decisions use the same fixed menu, deterministic action order, positive integer donor weights and forecast horizon as the original allocation. Comparing one observation with a refinement of it must weakly reduce expected forecast loss. A finer observation can still increase realized loss when the terminal score model misses an outcome.

For these [96 four-job forecasts](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/adapt_signal_summary.tsv), the simulated columns sum expected loss and expected second calls over founders, weighting each founder’s 50 scenarios by masses summing to 120. The observed columns reflect one actual donor per founder. Observed calls include the 96 first purchases. The [individual choices](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/oracle/adapt_signals.tsv) are retrospective. The diagnostic has no timed implementation.

| First observation | Simulated loss | Simulated extra calls | Observed loss | Observed calls |
|---|---:|---:|---:|---:|
| None | 4.52 | 52.00 | 10 | 148 |
| Arrival price | 2.77 | 36.52 | 0 | 133 |
| Price trajectory | 1.53 | 34.78 | 0 | 132 |
| Donor partition and count of new slots | 2.88 | 28.28 | 17 | 128 |
| Donor partition and identities of new slots | 0.63 | 17.24 | 0 | 115 |
| Trajectory, partition and count | 1.01 | 17.79 | 0 | 113 |
| Trajectory, partition and slot identities | 0.13 | 12.41 | 0 | 108 |
| Complete donor | 0 | 8.37 | 0 | 107 |

The count discards which alternative positions can now recombine. Adding those positions to partition and trajectory cut the simulated loss from 121/120 to 15/120. It removed five purchases in the observed menus. Retaining the exact donor would have saved one further purchase. A prospective test should charge the cost of exposing and matching those slot changes and compare against just using the observed donor.

On the [48 longer runs](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/producer/adapt_signal_summary.tsv), the fourth-job model favored accumulating more information. With score trajectory alone it predicted a total loss of 49/120. Adding only partition reduced it to 27/120. Adding parent availability to that reduced it further to 11/120. Adding the count of new slots to partition and trajectory gave 7/120. Observing the slot identities kept that loss and reduced the projected number of extra calls from 916/120 to 662/120.

The eighth-job loss moved in the opposite direction. Trajectory alone missed eight points in 63 calls. Adding partition missed nine in 59. Adding the count of new slots as well missed eleven in 54. Even identifying the donor exactly missed eleven in 53. Information about *which* scenario applies does little to repair a wrong forecast of *how long* a preference persists.

## Design

[Generate](adapt_fresh.py) 96 disjoint founders with seed 7719309. The [roster](../../../ogi-phylo-results/atg-adapt.WyorJsxv/fresh/actions/held/founders.json) checks the named observations and reference against 1,440 prior cases. Every menu has the same twelve actions used in the [previous study](response_schedule.md). A submission can add up to two physical donors to a prefix of four. A common external donor arrives after the submission. All siblings of a founder face the same arrival and receive four search rounds. The main panel uses one refinement job per round. The transfer panel repeats the first 48 founders with two jobs per round, including paid moves. Neither panel changes the deployed optimizer.

The [prospective lock](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/freeze.json) specifies the policies and comparison before launch. The primary outcome is the sum of verified final scores saved by marginal gain per estimated work against current-topology grouping on all 96 main founders. Compare policies on the same founders. A 95% percentile interval resamples 96 entire founders with replacement 5,000 times using seed 27091. The secondary comparison considers work, CPU time and loss against the best menu score under adaptive and static selection. Other contrasts are exploratory.

### What the forecast can see

[Forecast](adapt_policy.py) all fifty hypothetical arrivals under the original donor law. The weighted trajectories use the [donor calculation](response_audit_bank.py) and [four-step refinement model](response_intervene_bits.py). Keep the input order aligned across actions. Initial quotes correspond to the chart price after the action, before the next arrival. Lower is better.

* **Full** considers every action in initial price order. Ties prefer hold, then published order.
* **Current** visits the first action per current winning topology. **Response** instead compares the complete ordered list of fifty predicted winner topologies.
* **Single** takes the response representative with lowest expected terminal score. **Pair** minimizes the expected minimum over one or two representatives, sharing the same donor across the two trials. **Independent** uses the product of donor distributions. Either pair method prefers a singleton in an exact tie.
* **Per work** starts with Single. On each donor, keep the lowest predicted score among the actions already queued. Add the action with largest expected improvement over this vector divided by historical cost. Stop at zero gain. This entire queue is fixed before observing a rollout.
* **Adaptive** starts with the same action. It retains only donors consistent with the results this policy has bought. Reprice the remaining representatives on that conditional distribution, using expected improvement per estimated work. An empty set falls back to the remaining static queue.
* **Insured** performs adaptive selection. If selection ends with no verified lower bound and budget remains, it can buy one additional action. Choose the first unused action in descending order of earlier proof successes divided by earlier spending. Stop unconditionally after that call.

The [training records](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/actions/held.tsv) cover all twelve actions on the previous 120 founders. The price estimate for each action sums its native work and external replay tariff across those founders. Historical cost and proof likelihood enter the scheduler only. Every scored witness and proof must pass its own native validation and external replay.

### Conditioning on trajectory observations

For each retained donor, the trajectory must match the observed price at arrival and after each available search round through job four. A pure round gives one job, so there are five observations. A two-job round gives prices at jobs zero, two and four. The transfer policy still minimizes the predicted cost at job four. We grade its actual output at job eight. This tests whether a policy can spend less by using these first observations while preserving later opportunities.

For a proposed action and each retained donor, compute the positive part of the lowest purchased forecast score minus the proposed terminal score. Multiply these gains by the original donor masses and sum. Normalization by remaining mass cancels when comparing alternatives. Dividing by the estimated cost gives the adaptive priority. The policy can restart with a smaller set of possible histories even when it cannot identify the actual donor.

### Metering and audit

The [dispatcher](adapt_run.py) allows 160 million units per policy per founder. Before each launch, it debits forecast and decision CPU and requires room for a 116 million unit branch plus one million for the next decision. Each branch has a 16 million native work reservation and eight seconds of external replay CPU. Native proof production and internal verification have hard totals of 1.25 million and seven million units. Other counters are checked at settlement. CPU outside the native solver costs 12.5 million units per second, rounded up per measured decision, forecast or external replay. Unused reservations return to that policy on the same founder. A budget violation invalidates the run. The reservations do not interrupt a running process.

Native work includes graph intake, publication, tracing, chart and membership checks, search, proof production and internal verification. CPU totals include forecast time, decisions, the native subprocess tree and the external replay subprocess tree. Menu generation, historical aggregation, scheduling infrastructure and completing the unselected actions for analysis fall outside these charges. An action requested by more than one policy runs once under identical settings. Each requesting policy pays in full. The second pass completes the other actions after closing all dispatch records in that panel.

The [grader](adapt_grade.py) rechecks the input and code digests, frozen forecasts, historical tariff and alternative orders. [Branch checks](adapt_grade_branch.py) reconcile the native ledgers, file and input pins, checked witness, proof owners, verified endpoint aggregation and timing records. [Decision checks](adapt_grade_choice.py) independently compute integer expectations and compare realized spending and decisions against each policy's own observed trajectory. The best **menu** score is the minimum over twelve checked witnesses at the declared horizon. It supplies no all-topology optimality proof.

## Reproduction

The following read-only checks use the original archive paths and metering results. Run them from the checkout with NumPy and SciPy installed.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-adapt.WyorJsxv
python3 -B docs/atg/adapt_policy.py "$Q" --workers 1 --check
python3 -B docs/atg/adapt_grade.py "$Q" --check
python3 -B docs/atg/adapt_grade_signals.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'adapt_grade_test.py'
~~~
