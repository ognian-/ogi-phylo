# Does an arriving donor change the tree or the decision?

**Neither locked comparison showed an improvement.** The [primary results](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/primary.json) use all 2,880 verified branches. Positive gains would favor the new method.

| Primary endpoint | Reference | Challenger | Gain | 97.5% interval |
|---|---:|---:|---:|---:|
| Brier loss on immediate ties | Current 0.009946 | Probe 0.011654 | −0.001708 | −0.003738 to +0.000236 |
| Checked total after four jobs | Partners 79,394 | Spectral 79,397 | −3 | −32 to +26 |

### Predicting separation

Of 10,835 immediate price ties, only 290 (2.68%) led to distinct trees after the common arrival. Before arrival, 10,589 of these pairs had equal topologies. Only 70 of those separated. Of 246 pairs already distinct, 220 remained distinct. Across all 15,840 pairs, **all 11,232 pairs with equal post-arrival topologies had equal checked terminal scores**. This observation is specific to the tested continuation.

| Forecast on tied pairs | Mean probability | Brier | AUC | ECE |
|---|---:|---:|---:|---:|
| Deterministic current topology | 0.0227 | 0.008860 | 0.8781 | 0.00886 |
| Current model | 0.0435 | 0.009946 | 0.9424 | 0.01935 |
| Donor probe model | 0.0399 | 0.011654 | 0.9725 | 0.01446 |
| Sticky race | 0.0331 | 0.010260 | 0.9824 | 0.00806 |
| Exact enumeration under the donor law | 0.0336 | 0.008590 | 0.9834 | 0.00859 |
| Partners | 0.0416 | 0.013593 | 0.9752 | 0.01518 |
| Spectral | 0.0396 | 0.013117 | 0.9732 | 0.01286 |
| Spectral with shuffled partner names | 0.0399 | 0.013000 | 0.9750 | 0.01312 |

The probe ranked pairs better than the current model but increased Brier loss both when initial topologies agreed and when they differed. Exact enumeration had the lowest Brier loss among these controls. The 290 divergent pairs came from only 75 founders. Their mean absolute terminal difference was 7.82. The partners and spectral models predicted mean absolute differences of 0.94 and 1.34. Among the 283 strict differences they got the direction right 58.0% and 55.1% of the time. Conditional mean absolute errors were 7.719 and 7.688. Marginal errors over all price ties were 0.230 and 0.234. A constant zero estimate would incur 0.209 marginal error.

### Where selection lost points

| Policy | Active | Total | Saved vs hold | Saved vs direct | Regret |
|---|---:|---:|---:|---:|---:|
| Hold | 0 | 79,683 | 0 | −273 | 1,106 |
| Direct ridge | 139 | 79,410 | 273 | 0 | 833 |
| Probe at direct price | 139 | 79,424 | 259 | −14 | 847 |
| Partners at direct price | 139 | 79,394 | 289 | 16 | 817 |
| Spectral at direct price | 139 | 79,397 | 286 | 13 | 820 |
| Shuffled spectral at direct price | 139 | 79,395 | 288 | 15 | 818 |
| Exact probability × partner effect at direct price | 139 | 79,390 | 293 | 20 | 813 |
| Partners unrestricted | 117 | 79,473 | 210 | −63 | 896 |
| Spectral unrestricted | 127 | 79,493 | 190 | −83 | 916 |
| Greedy immediate saving | 240 | 79,334 | 349 | 76 | 757 |
| Oracle at direct price | 139 | 79,345 | 338 | 65 | 768 |
| Unrestricted oracle | 113 | 78,577 | 1,106 | 833 | 0 |

Spectral tie-breaking changed 17 partner decisions. Only four affected score, with two wins and two losses. Removing a single founder gives totals from −11 to +5. The matched shuffle saved two points relative to spectral. No founder had a different verified lower bound among its actions. The summed lower bound was 29,442 under every policy.

**The next experiment should separate abstention from tie-breaking.** The greedy rule always submitted an action and beat even the direct-price oracle by 11 points. It saved 91 points against direct among the 101 founders where direct held. Among 132 where both submitted at the same price, it lost 17. Among the seven other founders it saved two. These differences come from grouping the decision rows by direct hold and immediate price equality. The descriptive 97.5% interval for greedy's overall saving of 76 against direct ran from −78 to +227. A fresh comparison could fix greedy's submit decision and immediate price before varying any geometry.

### Native cost

Across all 2,880 branches the solver took 2,174.6 CPU seconds and external replay took 2,592.9. The costs below sum each policy's selected branches.

| Policy | Metered work, billions | Search work, millions | Solver CPU seconds | Replay CPU seconds |
|---|---:|---:|---:|---:|
| Hold | 2.653 | 53.1 | 163.4 | 216.8 |
| Greedy | 2.284 | 58.4 | 180.0 | 217.1 |
| Direct | 2.616 | 55.4 | 173.1 | 219.1 |
| Partners at direct price | 2.614 | 55.3 | 172.2 | 218.0 |
| Spectral at direct price | 2.610 | 55.4 | 172.2 | 218.0 |

## What was locked

The [forecast lock](../../../ogi-phylo-results/atg-diverge.J37CS3H5/fresh/predict/freeze.json) specifies two primary comparisons. We fitted on 180 earlier founders with complete four-job runs and evaluated all 240 new founders (seed 7719306). Every founder supplied 11 interventions and hold, all with the same subsequent donor and search schedule. The [branch checks](diverge_actions.md) and [label checks](diverge_labels.md) cover the realized trajectories. The [grader](diverge_grade.py) checks their digests against the sealed choices and joins every row by founder and action.

1. **E4.1.** Across all immediately equal-price pairs, including hold, measure the reduction in pooled Brier loss for predicting different post-arrival topologies. Compare the [common-donor probes](diverge_donor.md) with the model using current observations. The separate [exact control](diverge_exact.py) integrates the deterministic tie rule over the specified arrival law. Neither model receives the realized arrival.
2. **E4.2.** Sum the reduction in checked four-job tree score when the [spectral readouts](diverge_spectrum.md) augment the same partner histories. Both policies respect the direct policy's hold decision and immediate price. With the same oracle on both sides, the score difference equals the reduction in regret.

Positive differences favor the challenger. We resampled 240 whole founders with replacement 4,000 times using NumPy's default generator with seed 703261. For E4.1 each replicate divides its summed loss difference by its own eligible pair count. For E4.2 each replicate sums 240 paired score differences. Intervals use percentiles 1.25 and 98.75, a two-sided Bonferroni adjustment for two primary endpoints. They hold the fitted models fixed. Other comparisons are descriptive.

## How to read the tables

[Probability metrics](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/probability.tsv) use pooled pairs unless marked founder averaged. AUC gives a half win to equal forecasts and is blank for a single observed class. Accuracy thresholds at 0.5. ECE weights absolute prediction errors in [ten fixed bins](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/calibration.tsv) by sample count. [Paired Brier differences](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/brier_pairs.tsv) include the matched shuffled operator.

For actions i and j, the [effect](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/effects.tsv) is checked final score j minus score i. Conditional metrics restrict evaluation to realized topology differences. Marginal metrics include every eligible pair. Directional accuracy uses only nonzero realized score differences and awards half credit for a predicted tie. [Paired errors](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/effect_pairs.tsv) compare mean absolute error. All pairs within a founder remain together during resampling.

[Policies](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/policies.tsv) sum the checked scores after each stage. The unrestricted oracle picks the lowest final score among all twelve outcomes. The tie oracle respects direct's immediate stratum and hold decision. Both use hindsight. [Paired totals](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/paired.tsv) include wins, losses and the range after omitting any one founder. [Decision rows](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/decisions.tsv) and [native costs](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/runtime.tsv) cover exactly one branch per founder per policy. CPU totals exclude forecast feature computation and fitting. Wall time is summed across branches, so it differs from elapsed time for the parallel study.

## Reproduction

Run from the repository root with NumPy and SciPy available.

```sh
export OPENBLAS_NUM_THREADS=1
Q=../ogi-phylo-results/atg-diverge.J37CS3H5
python -B docs/atg/diverge_grade_test.py
python -B docs/atg/diverge_grade.py "$Q" --verify
```

The [manifest](../../../ogi-phylo-results/atg-diverge.J37CS3H5/grades/manifest.json) pins inputs, analysis code and all outputs. Verification recomputes and compares the bytes.
