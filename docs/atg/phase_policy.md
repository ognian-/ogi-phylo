# Proof-aware decisions among tied grammar actions

This study asks whether a score policy can obtain proof coverage with fewer extra purchases. The [native scheduler](../../src/larch3_joint_portfolio.cpp) uses one common donor scenario across the twelve actions of each founder. Forecasts determine the first action. After every purchase, measured score checkpoints and possibly new slot positions eliminate some scenarios. Only that purchased branch's independently verified proof can establish a lower endpoint.

## Forecast and comparison

The [policy lock](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/freeze.json) precedes [dispatch](../../../ogi-phylo-results/atg-directed.LnrCh2No/schedule/producer/start.json). We generated 64 fresh menus from seed 7719312. Each has 50 weighted donor scenarios, twelve actions including hold, and five forecast positions for the arrival, two, four, six and eight jobs. The [driver](phase_policy.py) uses the frozen temporal forecasts. The baseline uses the deeper fallback and the existing slot-aware Bellman pilot with at most two purchased branches. The prespecified challenger uses the same prices, feedback, call cap and tie order, with two extra decision inputs.

1. Estimate the amount of lower bound above the singleton floor that a branch can earn. Every reference column here is variable and biallelic, so the floor is the reference length. The [fit](phase_policy_fit.py) uses the previous two panels, 128 founders in total. Every positive lower endpoint on a given historical menu was identical. Variation in what could be earned came from proof availability. Fit a ridge logistic regression of proof success on branch features, using the historical realized donor with forecast prices through the fourth job. Fit the excess of the verified endpoint over the floor on one row per founder with a positive endpoint by ridge regression, using the numbers of sites and distinct patterns. Both fits standardize the features, penalize at four and leave the intercept free. For each new scenario and action multiply its predicted probability of success by the nonnegative predicted excess. Round to thousandths of a point. Failure earns zero excess. This convention computes an evaluation metric and does not issue a receipt.
2. Minimize predicted downside risk from the [residual study](phase_spectral.py). Controls include the same forecast with risk omitted, with proof omitted, and with direct, raw or shuffled risk. Additional proof controls use the empirical coverage rate per action or the fitted probability alone. Probability is rounded to units of one in 100,000. Since predicted conditional excess is constant across actions on a founder, the fitted probability and excess policies should differ only through rounding. This experiment has very little power to separate them.

In the Bellman pilot, first minimize expected terminal score across two calls, then expected calls. Among the remaining tied first actions prefer higher expected proof utility, then lower expected risk, then earlier menu order. A greedy pilot first minimizes the one-call expected score. All actions in the same comparison have identical remaining donor mass. Later turns maximize the expected positive saving over the measured incumbent, divided by historical cost for greedy and for turns beyond the second. Within a tie the same proof and risk keys apply. A purchased lower proof switches off the proof key. An optional final insurance call after predicted savings run out uses the new keys ahead of the historical rank. A three-call insurance policy can still pay for an improving third branch.

The [independent decision calculation](phase_policy_choice.py) minimizes over all replies using integer costs and exact ratios. The [feedback audit](phase_policy_feedback.py) reconstructs the founder, common physical donor, slot signal, per-stage checkpoints, proof identities and branch charges. Every model is replayed with the public binary. The grader compares every selected action, posterior mask, mass, fallback, checked score, proof flag, insurance flag and terminal selection to the independent calculation. The native policy work counter must increase with each purchase. The [grader](phase_policy_grade.py) also rejects joint steering on every legacy depth model.

## Transfer across earlier panels

The [cross-panel study](phase_policy_history.py) trained on one 64-founder panel and predicted the other, then reversed the folds. It used the archived five-position quartet forecasts and repeated every original baseline action sequence exactly. These results are retrospective. The [rows](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/history-comparison.tsv) count policy purchases of the 1,536 previously checked branches. They do not measure a new end-to-end execution.

| Policy across 128 earlier menus | Calls | Total score | Founders with lower proof | Total excess |
|---|---:|---:|---:|---:|
| Bellman, existing tie order | 142 | 40,879 | 118 | 4,867 |
| Bellman, fitted proof | 142 | 40,877 | 119 | 4,900 |
| Insurance, existing tie order | 152 | 40,879 | 122 | 5,020 |
| Insurance, fitted proof | 151 | 40,877 | 123 | 5,066 |

A lower proof was available somewhere on 123 of these 128 menus. The [mean Brier loss](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/history-predictions.tsv) fell from 0.07631 with the historical action rates to 0.07148 with the fitted probabilities. Only one founder contributed the extra proof in each Bellman comparison. The fit primarily influenced choices among tied responses.

## Held founder results

The [primary comparison](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/paired.tsv) earned **one additional proof-bearing founder** [0, 3]. The corresponding gain in earned excess was 34 [0, 102]. Total score and purchases were unchanged. All of that gain came from test-063. The intervals are paired whole-founder bootstrap percentiles from 5,000 draws with seed 27093. They are descriptive given the single informative gain. Empirical action coverage and the probability-only tie break obtained the same aggregate gain.

| Strategy | Calls | Total score | Founders with a lower proof | Total excess | Charged millions |
|---|---:|---:|---:|---:|---:|
| Hold | 64 | 20,549 | 50 | 2,160 | 1,234 |
| Depth, fixed single | 64 | 20,325 | 56 | 2,402 | 1,262 |
| Depth, fixed one or two | 106 | 20,296 | 56 | 2,402 | 2,093 |
| Depth, greedy | 77 | 20,296 | 56 | 2,402 | 1,524 |
| Depth, Bellman | 79 | 20,296 | 57 | 2,439 | 1,573 |
| Depth, Bellman and insurance | 86 | 20,296 | 61 | 2,580 | 1,723 |
| Bellman, spectral risk only | 79 | 20,296 | 56 | 2,402 | 1,570 |
| Bellman, empirical coverage | 79 | 20,296 | 58 | 2,473 | 1,562 |
| Bellman, predicted excess | 79 | 20,296 | 58 | 2,473 | 1,566 |
| Joint, greedy | 77 | 20,296 | 56 | 2,402 | 1,520 |
| Joint, Bellman | 79 | 20,296 | 58 | 2,473 | 1,566 |
| Joint, Bellman and insurance | 85 | 20,296 | 61 | 2,580 | 1,694 |

The [full results](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/summary.tsv) include 2,560 native policy replays. Every two-call strategy reached all 64 menu minima. The quartet baseline before enabling deeper moves and the depth baseline gave the same purchase sequences and scores. Native units include the branch meters, policy and slot observation. We also charge 12.5 million units per second of measured external check CPU. Static controls pay only their branches and external checks. The joint Bellman estimate of 7.45 million total units saved has a paired interval of −2.05 to 17.27 million. The run did not establish a speedup. Training, offline prediction and starting the policy executable are excluded from these charges.

The [allocation ledger](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/allocations.tsv) records action sequences for all policies. The first joint decision changed on 22 founders and the purchased set changed on 25. Of 44 tied Bellman decisions, proof utility removed at least one option on 35. Risk varied after the proof tie break on only three decisions. Against proof alone, spectral risk changed the second action on test-019 and test-046, without improving score or proof. Shuffled and raw risks selected the same joint sequences as spectral. A prior proof switches off utility, so a later tie can still expose a residual risk difference.

### Where separate proof purchases are necessary

The [retrospective opportunity audit](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/limits.tsv) checks which actions simultaneously attain the lowest observed score and the highest replayed lower endpoint of the full menu. Each proof stays with its own branch. These counts do not certify a synthetic combined interval.

* On 58 menus one branch could achieve both. Joint Bellman bought such a branch on 57. On test-063 it first bought 1-packed, then 2-split. It obtained the best score of 281 and lower proof of 103 from different branches. The unpurchased cross achieved both. The baseline bought 0-packed second, missing the proof.
* On test-043, test-047 and test-058 the only score winner lacked a proof. Insurance bought cross and recovered lower proofs of 107, 108 and 112 on those menus.
* On test-011, test-023 and test-035 no action provided any lower proof. Insurance bought cross on all three too. At this budget, forecasting when to abstain is as important as choosing the fallback.

On the [fresh proof predictions](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/calibration.tsv), the fitted probability's Brier loss of 0.10533 was worse than the action-rate control's 0.10131. Supplying the realized donor retrospectively yielded 0.09997. The comparable unconditional and retrospective mean squared errors for predicting excess were 193.45 and 184.45. No observed menu had two distinct positive lower endpoints, so forecasting *how much stronger* a positive proof will be still needs a more discriminating experimental design. One option is to vary proof construction and verification budgets independently of score production, and include at least two proof families that can reach distinct endpoints on the same observations.

## Verification

The [forecast inputs](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/freeze.json) and [verified replay ledger](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/replay.json) pin the relevant sources and evidence. From the repository root with the archived Python environment, run

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-directed.LnrCh2No
python3 -B docs/atg/phase_policy.py "$Q" --check
python3 -B docs/atg/next_slots_panel.py "$Q" "$Q/final/install/bin/larch3" | cmp - "$Q/slots/native.tsv"
python3 -B docs/atg/phase_policy_grade.py "$Q" --check
python3 -B docs/atg/phase_policy_history.py "$Q" --check
python3 -B docs/atg/phase_policy_limits.py "$Q" --check
python3 -B docs/atg/phase_policy_summary.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'phase_policy*test.py'
~~~
