# When should Larch3 decline a donor?

**Holding the number of search jobs fixed gave a different answer from holding the search budget fixed.** Across 60 new founders the forecast chose 31 interventions and saved 115 points after two jobs each. Under equal search ceilings spanning the middle half of historical budgets, it cost 73 points on average. The next experiment should protect time for the next search checkpoint before spending it on a donor.

## A decision before the next arrival

The [earlier experiment](realize_geometry.md) supplied 140 founders, including its original test subset. Here all 140 are training data. The [new native comparison](survive_actions.md) supplied 60 disjoint founders with the same two-root grammar generator and a different seed. Every founder has eleven intervention choices and a hold. All receive the same subsequent external donor and two unguided search jobs. The grader opened results after the [nomination lock](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/freeze.json). All 720 fresh arms passed independent checks. The forecasts have no role in certification.

Let $B$ be the physical chart optimum at the decision, $P_a$ the optimum immediately after action $a$ and $Y_a$ the terminal checked TREE score of hold minus that of $a$. A strict immediate improvement has $B-P_a>0$. It survives if $Y_a>0$, disappears if $Y_a=0$ and reverses if $Y_a<0$. Changes are relative to the competing choice of holding. A reversal can occur even when both trajectories improve their incumbents.

The [predictor](survive_predict.py) uses the current and two preceding menus, prices and root margins, the donor's literal cost, packaging, genome matches and distances, additional support and the loss from requiring physically compatible parents. Each physical quote uses all 512 assignment scores in this small family. No future donor, continuation cost, search outcome or founder identity enters the features.

For immediately improving and flat offers separately, fit a three-class logistic model of win, loss and tie. Use sign-specific ridge regressions of the magnitude among wins and losses. Standardize on the training stratum and clip at four standard deviations. The penalty is 0.05 for logit and direct regression, 1 for magnitudes and 0.5 for incremental work, with free intercepts. Bound predicted magnitudes between one and the observed training maximum for that sign. Expected net gain is

$$
\widehat G_a=\widehat p_{+,a}\widehat m_{+,a}-\widehat p_{-,a}\widehat m_{-,a}.
$$

Take the largest estimate strictly above half a point, otherwise hold. Break ties by partner order, then packed, split and graft, with anchor alone and cross-root last. The [coefficients](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/coefficients.json) have an initial intercept, separate win and loss logits against a tie and separate magnitude vectors. Reconstructing from the rounded coefficients recovers the [decisions](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/choices.tsv).

## Two completed jobs

Positive savings favor the policy over holding. Win, tie and loss counts include abstentions. Native work is in millions and includes internal verification. The [full scores](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/policies.tsv) include intermediate prices, search costs and missed opportunities.

| Policy | Act | Win / tie / loss | Terminal | Saved | Work |
|---|---:|---:|---:|---:|---:|
| Hold | 0 | 0 / 60 / 0 | 20,562 | 0 | 670.3 |
| Random non-hold | 60 | 5 / 52 / 3 | 20,541 | 21 | 546.2 |
| Current partner, packed | 60 | 4 / 55 / 1 | 20,521 | 41 | 531.9 |
| Current partner, grafted | 60 | 13 / 37 / 10 | 20,468 | 94 | 663.7 |
| Cheapest immediate physical price | 60 | 18 / 26 / 16 | 20,467 | 95 | 530.9 |
| Fit using immediate gain alone | 42 | 18 / 26 / 16 | 20,467 | 95 | 588.0 |
| Direct ridge on terminal gain | 34 | 13 / 38 / 9 | 20,476 | 86 | 628.8 |
| **Forecast with hold** | **31** | **13 / 38 / 9** | **20,447** | **115** | **625.9** |
| Forecast forced to act | 60 | 14 / 36 / 10 | 20,463 | 99 | 458.1 |
| Require gain above 1 and loss risk below 25% | 14 | 5 / 53 / 2 | 20,546 | 16 | 666.3 |
| Require predicted work increment at most zero | 27 | 12 / 40 / 8 | 20,471 | 91 | 624.4 |

The primary [paired comparison](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/contrasts.tsv) against hold saved 115 points with a 95% percentile interval of 12 to 229 from 4,000 whole-founder resamples. Against immediate greedy it saved 20 [−93, 129]. Abstaining saved 16 [−15, 63] versus forced action, from a single win and a single loss. The estimates offer little evidence that either change is reliably better than its simpler alternative.

The forecast saved 70 on installation, 54 after the external arrival, 46 after one search and 115 after two. The common verified lower-bound sum stayed at 7,330. Retrospectively, 28 founders had some beneficial option worth 337 points in total. The [29 abstentions](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/cases.tsv) missed eight of these worth 98. Choosing a suboptimal action on other founders cost another 124.

## Does the reversal prediction discriminate?

The [frozen forecasts](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/forecast.tsv) projected 103.5 points and 9.18 losses across the 31 selections. All 31 improved immediately. Thirteen survived, nine tied and nine reversed. This close aggregate loss count hides poor individual predictions.

* Of 149 improving offers on 42 founders, 58 survived, 42 tied and 49 reversed. The model predicted 48.47 reversals. Its [loss Brier score](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/calibration.tsv) was 0.234 against 0.222 from immediate gain alone. Lower is better. The paired interval for the difference was −0.015 to 0.041. Among 18 offers rated at least 50% likely to reverse, only five reversed. The model predicted a 39-point loss for that group, which earned 69.
* Of 511 flat offers, four improved later, 507 tied and none lost. They earned 34 points altogether. This near-constant group makes pooled error look small.
* Three [historical five-fold splits](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/historical.tsv) kept whole founders together. Forecast savings were 130, 141 and 166 against 287 for greedy. The reversal Brier score was worse in all three splits. These are repeated diagnostics on the same founders.
* Permuting complete training outcome vectors across founders preserved action identity. Two of 32 shuffled fits matched or beat 115, with median 51.5. In a separate [permutation check](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/summary.json), shuffling the 60 selected action IDs including all 29 holds across founders gave a median 26 and central 95% range −23 to 88. This second control also breaks the link to immediate prices.

## What fits in the same budget?

For each policy we replayed [complete paid checkpoints](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/caps.tsv) at three historical quartiles. Search work covers chart, membership and producer increments since arrival. Its ceilings use the pooled costs of completing one or two jobs. The other ceilings use historical two-job costs. Non-proof work adds intake, preparation, file hashing, publication and tracing. Total work adds proof production and verification. Each ceiling applies to both arms on every founder. Search begins at arrival. For the other meters, if the arrival checkpoint is unaffordable, keep the known common prefix score. Partial jobs earn no credit.

| Meter | Lower / median / upper ceiling | Forecast saved at ceilings | Mean saved over middle half | Paired 95% interval |
|---|---|---|---:|---:|
| Search | 74,681 / 103,409 / 150,909 | −255 / −20 / −93 | −72.8 | [−157.7, 14.7] |
| Non-proof | 2,172,071 / 2,445,023 / 2,743,823 | −1,153 / −842 / −355 | −763.5 | [−1,108.1, −422.7] |
| Total | 4,580,916 / 5,374,553 / 7,861,331 | −35 / 27 / 109 | 80.6 | [−9.0, 175.3] |

The [area calculation](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/auc.tsv) integrates each score step function exactly between the lower and upper ceilings and divides by interval width. Under the search meter, equal-depth intervals contributed +44.5 and intervals where the donor arm completed fewer jobs contributed −117.4. When proof work counted, even random proposals gained 365.2, of which only 16.0 came at equal progress. Verification cost can dominate this comparison. These descriptive decompositions use retrospective job boundaries. They provide no guarantee of enforcing a live cutoff.

For a ceiling uniformly distributed on $[L,U]$, a completed step costing cumulative work $T$ contributes its score reduction multiplied by $q(T)=\min(1,\max(0,(U-T)/(U-L)))$. A prospective controller could estimate the joint expectation of this product for each next job under hold and under the proposed donor. It should reserve the work needed for a valuable next job and reckon the price of generating proposals. An [exploratory regression](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/explore.json) after opening results replaced terminal gain with integrated search savings in the direct model. It acted 17 times and reduced the integrated deficit to 18.7 points, still worse than holding. This comparison needs independent replication.

At two jobs, solving took 30.23 CPU seconds for the selected policy versus 28.86 holding. External checks took another 39.88 and 40.96 seconds. [Offline selection](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/cpu.json) added 2.64 seconds to reconstruct all menus, assignments and prices, plus 0.046 seconds for fresh features, fitting and prediction across 60 founders. This excludes generating the training archive and serializing proposals. CPU and native work have different units. Neither the work ceilings nor these generated small grammars establish a production speedup.

## Score a new slate without training or outcomes

The [standalone scorer](survive_predict_apply.py) needs only Python 3.10+ and the [coefficient file](survival-example/coefficients.json). Replace the [example feature table](survival-example/prefix.tsv) with pre-action rows for the new slate. The first command prints one decision per case. The second prints every offer's win, loss and tie probabilities and expected net saving. Loss means reversal only for a strictly improving offer.

```bash
D=docs/atg/survival-example
python3 -I -S -B docs/atg/survive_predict_apply.py "$D/coefficients.json" "$D/prefix.tsv"
python3 -I -S -B docs/atg/survive_predict_apply.py "$D/coefficients.json" "$D/prefix.tsv" --scores
```

The two included menus produce `hold` for `test-000` and `0-graft` for `test-003`. The [full archive](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/prefix.tsv) includes all 60 menus.

Use a tab-separated header with exactly the following fields. Give each nonempty `case` one or more distinct `candidate_id` values. Omit hold, which is implicit. Preserve preferred order for ties. All other fields must be finite numbers. The model was fit on the specific physical menu family below. Out-of-family probabilities require separate validation.

| Columns | Definition before the next external donor |
|---|---|
| `early`, `flat`, `before` | $B-P_a$, its zero indicator and $B$. The prior grammar remains available, so `early` must be nonnegative. |
| `initial_gap`, `after_gap` | Physical minus folded chart score before and after the hypothetical action. The folded chart merges parent genomes by top partition. |
| `literal_gap`, `literal_over_chart` | Lowest stored donor TREE score minus $B$ and minus $P_a$, respectively. |
| `current`, `prior`, `contacts` | Indicators for the best current folded partner and the preceding best among the remaining partners. Count all currently open named contacts. |
| `root_hamming`, `root_matches`, `donor_count` | For each proposed donor find the closest previous top genome under its top partition. Sum those distances, count zeros and count all donors. |
| `top_aliases`, `new_aliases`, `new_support` | Number of distinct top partition and genome keys after installation, its increment and the increment in distinct supported topologies. |
| `assignment_excess` | Sum over proposed donors of stored TREE cost minus free score on the same topology. |
| `graft`, `split`, `anchor`, `cross` | One-hot indicators for matched root, separate donors, anchor alone or cross-root. Packed has four zeros. |
| `margin`, `drift`, `coverage`, `single`, `pair`, each suffixed `0`, `1`, `2` | Use the first two, three and four prefix trees respectively. Margin is the folded anchor-root minimum above the stage minimum. Drift is stage minimum minus stage 2 minimum. Count proposed rights open then. Use the best folded singleton improvement on these rights and the additional gain from both together. Use zero for unavailable gains. |

The scorer emits no receipt. The [example decisions](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/applied.tsv) agree with all 60 frozen choices. Both coefficients and features are reproducible without opening the held labels. These reusable exports were added after the original nomination lock.

## Reproduction

From the repository root with the archived runs, use Python 3.14.10, NumPy 2.5.5 and SciPy 1.18.1 for the byte comparison.

```bash
export OPENBLAS_NUM_THREADS=1
PRE=../ogi-phylo-results/atg-realize.tKbsBRi2
Q=../ogi-phylo-results/atg-survive.CYM2Q0qV
python3 -B docs/atg/survive_predict.py "$PRE" "$Q" check
```

The [replay](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/predict/replay.log) recomputes the lock before reading held outcomes, checks serialized decisions and independently integrates the budgets two ways. CPU timings vary and are excluded from byte checks. For a fresh run, follow [native reproduction](survive_actions.md) and replace the copy of the archived nominations with `python3 -B docs/atg/survive_predict.py "$PRE" "$NEW" freeze` before grading. Use `score` after both native grading passes and `check` to verify.
