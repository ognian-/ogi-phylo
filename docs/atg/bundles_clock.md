# When can a second branch publish a useful improvement?

A second branch often helped once all four prefixes had already been purchased. Choosing **which** branch to keep was harder. The strongest registered total came from the spectral model. Against current price, its advantage at the primary native work limit depended on two founders. The clearest forecasting result came from retaining the distribution of possible improvements and conditioning both sides of a comparison on the same historical founder.

## What was locked

The [archive](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/) contains the [registration](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/plan.json), a [primary lock](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/lock.json) beginning `4fc4eac3` and a [supplementary lock](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/supplement.json) beginning `9b0c7e7f`. The primary lock covered 256 sets of prefix features and predictions, 192 challenger forecasts and 320 decisions before suffix dispatch. The supplementary lock covered timing and marginal-value diagnostics after dispatch began and before viewing the fresh results. Products of marginals and comparisons between alternative rankings below are exploratory.

* Training used the [previous panel](foundry_time.md), seed 7719320, with 64 path-first controls and 242 distinct fixed donor trajectories. There were 596 pairs of arms from the same founder. We retained the two-job checkpoints at jobs 2, 4, 6 and 8. The clock includes search, proof and internal verification. The external replay is measured separately.
* On 64 new founders from seed 7719321 we paid the common initialization and four prefixes in order, first no donor, then compensation, natural and shared. Each prefix ran two jobs with paths available immediately at a requested 5M path budget. The cheapest publication became incumbent, with lexical arm ties. Each rule chose one other arm.
* Every arm subsequently ran all six remaining jobs. The accounting for a selection buys incumbent jobs 3–4, challenger jobs 3–4, incumbent jobs 5–8, then challenger jobs 5–8. Each paid pair can publish. This costs 20 jobs including the eight spent on prefixes. The [panel analysis](bundles_panel.md) compares alternate total allocations and proof owners. Here we isolate changes after the same prefixes. No forecast supplies a score witness or proves a global lower bound.

## How to forecast a publication

The immediate-price rule chooses the next cheapest arm. Random sorts by SHA256 of `7719321|case|arm`. Dynamic mode decomposition (DMD) uses pair gain, paths visits and paid visits. We fit the previous affine regularized transition to three steps of each old trajectory and feed the observed state plus first, fourth and mean of four projected states into a founder-weighted ridge regression for remaining gain. Both the latest-state and DMD controls use the [shared spectral filter](memory_shared.py), including normalized incidence and exact distinct products for the three latest-state columns or 24 fixed probes for DMD. This extrapolation has only one observed time point per fresh branch.

The structural control uses the same filter with 24 fixed probes on shape and cost features. Its 14 variables are score, nodes, edges, count, sum and maximum of strict gains by new rooted split under degree-preserving swaps, paths and paid counts, and log-one-plus of the two job gains, total work, verification, producer and chart work. The spectral model uses these variables, DMD features and six fixed block costs from the actual prefix witness. Both the whole alignment and swap costs are recomputed with free internal states. The [kernel](foundry_time_factors.py) adds degree-normalized incidence to the exact expected Gram of 24 off-diagonal probes. For standardized vectors the added kernel is

\[
\frac{24}{d(d-1)}\left[(x^\top y)^2 - (x\odot x)^\top(y\odot y)\right].
\]

This is an interaction model with regularized spectral filtering. The incidence implementation folds channels above 24 columns. The off-diagonal kernel is exact. Each old founder gets equal total weight in regression. Terminal gain estimates reduce the current score for ranking. Structural and spectral models differ in inputs as well as operator, so their contrast cannot isolate the effect of decomposition alone.

The verified-publication selector uses 64 nearby historical arm pairs. Order each pair by its two-job score. Add the two sidewise mean squared standardized distances and 0.4 times the squared difference in log-one-plus price gap. Clip standardized features at four and use exponentially decreasing weights over the top 64, scaling the distance spread by a floor of 0.1. The accompanying single-arm estimates use the same weighting on individual histories. This sampling gives founders with many nearby pairs more influence.

Let \(a,b\) denote cumulative native work **after** the prefixes through jobs 4, 6 and 8. Let \(g,h\) be the cumulative gains over the two starting prices and \(d\) the fresh challenger price deficit. Subtract the bootstrap and all four actual prefix bills from the limit. The two calendars for the remaining allowance are

\[
A=(a_4,a_6+b_4,a_8+b_4),\qquad
B=(b_4+a_4,b_6+a_8,b_8+a_8).
\]

Keep the largest affordable gain on each calendar, including zero. Call these \(L\) from \(g\) and \(E\) from \(h-d\). The registered selector maximizes the weighted expectation of \(\max(L,E)\) at 256M, breaking ties by unrestricted expectation, current score and arm. Its pair-conditioned forecast of the incumbent can vary with challenger identity.

For a supplementary diagnostic, let \(L_0\) be the gain from the incumbent alone on calendar \(a\). The exact balance

\[
\max(L,E)-L_0=\underbrace{(E-L)_+}_{\text{challenger contribution}}-\underbrace{(L_0-L)}_{\text{lost leader publication}}
\]

measures the value of buying the challenger after purchasing the same four prefixes. If these do not all fit, continuation value is zero. The complete panel retains earlier paid publications in that case.

## Prospective results

Each number is total additional saving over the leader-only continuation on the same prefix bill. Larger is better. The last column uses the unrestricted 20-job allocation. At 128M the spectral rule earned 12 and delayed 6 points of leader improvements. At 256M no observed challenger delayed a strict leader gain. The hindsight row permits either a challenger or abstention.

| Selector | 64M | 128M | 256M | 512M | Unrestricted |
|---|---:|---:|---:|---:|---:|
| Price | 0 | 1 | 45 | 47 | 60 |
| Random | 0 | 2 | 47 | 49 | 61 |
| DMD | 0 | 1 | 45 | 47 | 59 |
| Verified publication | 0 | 3 | 49 | 49 | 64 |
| Spectral | 0 | 6 | 52 | 53 | 68 |
| Hindsight | 0 | 10 | 64 | 69 | 99 |
| Founders funding four prefixes | 1 | 34 | 50 | 59 | 64 |

At 256M, spectral beat price by 7 with 2 wins and 0 losses, paired 95% interval [0, 19]. Verified beat price by 4 with 4 wins and 5 losses [−10, 20]. Unrestricted differences were +8 [−3, 21] and +4 [−12, 21]. All intervals use 5,000 paired whole-founder resamples, seed 7719321. The caps reuse founders. These comparisons do not support replacing the control by default.

All four prefixes and bootstrap cost 12,611.85M native units, averaging **197.06M per founder**. Of 11,346.50M arm-prefix units, internal verification used 8,149.35M. Under spectral selection the two discarded arms alone cost 5,678.55M including 4,471.33M for proof production and verification. The complete spectral allocation cost 21,897.64M. The forecast lock used 4.777 CPU seconds including 2.980 for historical features, 1.375 for fresh features and 0.422 for fitting and sealing, exclusive of Python imports, menu generation, native jobs and external replay. The supplementary analyses are offline. Use the panel's charged comparisons for deployment costs.

## Forecast quality on all 256 paid arms

The first two columns are root mean squared errors for remaining gain through job 8. Centering subtracts each founder's mean error across all four arms. The last columns remove the incumbent and compare challengers directly. Accuracy averages within-founder agreement on unequal terminal costs with half credit for a predicted tie, across 60 founders with an orderable pair. Regret sums the excess over the best challenger before credit for an incumbent that beats it.

| Input or estimator | RMSE | Centered | Agreement | Challenger regret | Choices differing from price |
|---|---:|---:|---:|---:|---:|
| Current score | 8.54 | 3.72 | .597 | 105 | 0 |
| Latest state with pair products | 5.12 | 3.53 | .617 | 105 | 2 |
| DMD | 5.14 | 3.56 | .617 | 105 | 2 |
| Structural with fixed probes | 3.97 | 2.94 | .647 | 82 | 27 |
| Spectral | 4.46 | 3.12 | .722 | 74 | 26 |
| Single-arm analogues | 4.38 | 3.10 | .706 | 71 | 19 |

The training mean of 8.70 exceeded the realized 6.92 remaining gain, with RMSE 5.31. DMD added little over the latest state. The structural control had the lowest remaining-gain RMSE among these frozen estimates. Spectral ordered more pairs correctly, but retaining the incumbent reduced its 31-point improvement in stand-alone challenger regret to 8. This distinction matters for model interpretation.

| Additional work through job | Observed mean, M | Analogue RMSE, M | Repeating prefix rate RMSE, M |
|---|---:|---:|---:|
| 4 | 40.51 | 19.15 | 12.19 |
| 6 | 73.02 | 41.34 | 30.09 |
| 8 | 74.96 | 41.60 | 73.92 |

At 32M after one prefix, 55.9% of arms published a strict improvement, versus 50.2% forecast, Brier .139. At 64M, 73.0% did, versus 88.8% forecast, Brier .152. After all four prefixes at 256M total, 71.9% of challenger pairs could publish job 4 and 65.6% job 8. Their forecasts were 70.9% and 61.8%. Strict overtake frequency was 15.6% versus 14.1% predicted. These pooled frequencies include cases unable to finance the prefixes.

Solver plus independent replay CPU through job 8 averaged 4.24 seconds per arm beyond the prefix, forecast 4.35. Wall time averaged 5.14, forecast 11.00. The historical wall clock transferred poorly. Timing targets for these processes use complete calls ending at jobs 4 and 8. Job 6 has a native publication but shares the final external replay.

## Holding the representation constant

These 30 exploratory fits reuse the old training labels and the fresh menu. They are separate from the preregistered primary selectors. All use the training 99th percentile as an upper clip on forecast gains. The complete [factor table](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/factors.tsv) crosses five representations with six decompositions. The following six use the full structural, block and DMD input. The residual model fits the pair kernel to old in-sample errors of linear ridge. The shuffle control permutes those errors within each training founder once.

| Operator on identical features | Gain RMSE | Agreement | Challenger regret | Saving at 256M | Unrestricted |
|---|---:|---:|---:|---:|---:|
| Linear ridge | 4.19 | .661 | 86 | 55 | 72 |
| Normalized incidence | 4.42 | .628 | 94 | 53 | 70 |
| Incidence and fixed pair probes | 4.47 | .678 | 99 | 51 | 65 |
| Incidence and exact pair Gram | 4.46 | .722 | 74 | 52 | 68 |
| Linear plus residual pair kernel | 4.45 | .728 | 76 | 52 | 75 |
| Linear plus shuffled residual kernel | 4.48 | .664 | 85 | 52 | 70 |

Removing just the three strict-swap channels from linear ridge on the 14 structural variables raised gain RMSE from 4.09 to 5.01 and reduced savings from 54 to 45 at 256M and from 70 to 60 unrestricted. A useful next test would ask the interaction kernel to forecast residual **margin beyond the incumbent**, with special attention to swaps and block costs. Its apparent ranking signal need not survive truncation at the incumbent price. The 30 fits share the same 64 founders and provide no independent winner confirmation.

## Which uncertainty matters?

An exploratory check retains the exact 64 forecast neighbors and their weights. The products below use every weighted combination of two draws. Independent clocks and gains separate the paired work trajectories from the paired gain trajectories. Independent branches separate the incumbent and challenger while preserving each arm's own work and gains. The plug-in uses mean trajectories before applying the publication thresholds. All choices here maximize predicted **net** contribution, so the joint row can differ from the primary rule.

| Net estimator at 256M | Mean forecast vs .578 observed | RMSE | MAE | Saving from selected challenger |
|---|---:|---:|---:|---:|
| Mean trajectories | .081 | 1.959 | .674 | 45 |
| Joint trajectories | .471 | 1.823 | .837 | 47 |
| Independent clocks and gains | .495 | 1.820 | .839 | 47 |
| Independent branches | .853 | 1.906 | 1.076 | 42 |

A plug-in is conservative with a lower absolute error and misses much of the upside. Even without a cap, independent branches forecast 1.470 versus .818 actual, while paired trajectories forecast .937. The corresponding selected savings were 56 and 65. Preserving founder dependence and the distribution of gains looks more promising here than adding a fine-grained model of gain–work dependence.

For another prospective test, reserve proof ownership independently, estimate the next verification charge from the previous paid pair, and forecast a separate distribution for later pairs conditional on the chance that expensive work stops. Before paying a fourth prefix, compare its incremental option value against the lost continuation of already promising branches. Use repeated physical changes for dynamics. A single observed pair cannot reveal whether disagreements are persisting or decaying within this founder.

## Reproduction

The following checks use the sibling archives with the original absolute paths. The locked predictor opens only earlier training runs and fresh prefixes. The graders use all measured continuations. The probability grader tolerates floating point normalization within 1e−12 and clips that roundoff at the endpoints.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../ogi-phylo-results/atg-bundles.I7Sm4FPE)
python -B -m unittest discover -s docs/atg -p 'bundles_clock_test.py'
for suffix in _data '' _marginal _grade _race _independence _compare _factors
do
  python -B "docs/atg/bundles_clock${suffix}.py" "$R" --check || exit 1
done
```

See `clock/selection.tsv` for paired intervals and discarded costs, `clock/calibration.tsv` for each publication horizon, `clock/errors.tsv` and `clock/concordance.tsv` for forecast checks, and `clock/independence.tsv` for the marginal products. The panel comparison checks all five registered rules at every cap against independently graded panel results.
