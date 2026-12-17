# When to buy the next opening

**The strongest evidence for spectral steering came after the openings had been purchased.** The residual rule saved 63 points over buying every prefix and retaining the two cheapest at 256M. A simple fixed policy came within eight points of it. When we crossed the locked rules after the trial, using the residual forecast for survivor selection helped under several different opening schedules. Under the tightest budget the residual rule opened too often and lost 30 points to linear ridge.

## Prospective contract

The [previous comparison](bundles_clock.md) acquired four starts before choosing a challenger. The new question is whether another start earns enough improvement to displace some of the incumbent's remaining work. No challenger can be priced from its future prefix when making this decision. The first opening always uses the shared labels. Later opportunities are compensation, no donor and independent labels, in that order. The policy may stop before each one. The order is fixed, so the value of jumping directly to the third opportunity is outside this comparison.

The [registration](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/plan.json) covers 64 unseen synthetic founders, seed 7719322. Historical examples come only from the [paid previous calendar](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/checkpoints.tsv), seed 7719321. The first [seal](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/opening.json) beginning `84c096e0` fixed the policy code and the 696 offers across the three learned rules after the shared starts and before buying the other prefixes. It produced 232 founder and cap combinations where the shared pair could be fully paid. The code replays those same offers byte for byte inside the second [seal](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/lock.json) beginning `b639efb7`. This covered 4,602 forecasts and 1,280 [decisions](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/decisions.tsv) before suffix dispatch. A decision row contains its ordered prefixes and survivors, along with its native budget in millions.

* Fixed pays the shared and compensation prefixes and extends both in that order.
* Price pays all four and continues the lowest two job-two prices, with lexical arm ties.
* Linear, residual and shuffle have identical observed inputs, thresholds and eligible action sets. If no additional offer passes, the lowest paid prefix price becomes the leader. A challenger is optional. The rule takes the highest positive forecast among qualifying candidates, using current price and arm order for ties.

The primary limit is 256M units including initialization, discarded branches, proofs and internal verification. Each sensitivity reruns the decision rule at 64M, 128M or 512M. Uncapped follow-through uses the 256M decisions. All branches came from paid native calls. This panel replays published checkpoints from those calls and does not simulate interruption within a job. The [live decision API](preserve_race_live.py) accepts only the current prefix records. It reads their committed physical witnesses and reconstructs the synthetic alignment from the seed. It takes no fresh outcomes from a directory of alternative trajectories. The panel purchased all four possibilities so that the counterfactuals could be measured as well.

## A target for an opening and a different target for a challenger

Let \(d\) be the number of bought prefixes and \(C\) the total allowance. Debit the bootstrap and each prefix. At each completed publication, keep the lowest scored tree and independently the highest verified lower endpoint, including those from discarded branches. A complete prefix uses two jobs. For any continuation, pay the leader through job 4, the challenger through job 4 if selected, then each in the same order through jobs 6 and 8. The four-job tail has two publication points.

Define \(V_d(C)\) as the cheapest tree attainable under that calendar by continuing the current leader alone or with any one other paid arm. Let \(S_d(C)\) be the leader-only result and \(B_{d,j}(C)\) the result with challenger \(j\). On **historical** trajectories train two separate estimators for

\[
\Delta_{\rm open}=V_d(C)-V_{d+1}(C),\qquad
\Delta_{\rm keep}(j)=S_d(C)-B_{d,j}(C).
\]

All sides use the same founder, absolute spending limit and physical paths. The term \(V_{d+1}\) charges the next prefix before either continuation. A positive forecast therefore includes the opportunity cost of publications that fall outside the allowance. Hindsight minimization in the historical opening target assumes the downstream selection will be good. It can overstate attainable value. On the fresh panel these minima enter only the evaluation. The stop policy never queries them.

A prefix decision forecasts the work until the next complete two-job prefix. A retention decision forecasts combined work through both job-four publications. The gate requires positive predicted margin, estimated publication probability at least one half and predicted work no greater than the remaining allowance. If the preceding prefix already exhausted the budget, the policy stops. Actual price and proof accounting still includes every earlier affordable publication within the segment.

## Models and information flow

There are 597 historical opening examples and 962 retention examples across the four limits, with equal total weight per training founder within each task. A 14-component physical state includes current price, both job gains, number, sum and maximum of strict degree-preserving swap gains by new rooted split, physical chart node and edge counts, log-one-plus work, verification and chart charges, standard deviation and maximum of six witness block prices, and paid producer count. A second 14-component vector subtracts this state from the candidate's state. When considering an unopened arm, that candidate is **the best already acquired runner-up**, or the leader itself if alone. Other inputs encode depth, remaining allowance, extrapolated work, affordability, price gap, proposed arm and whether shared leads. No later physical responses enter the 39 columns.

All fits forecast margin, log-one-plus incremental work in millions and the binary event of completing the purchase. Probabilities are clipped linear estimates. Linear uses ridge regression with an unpenalized intercept. Residual adds a spectral ridge filter fitted to the same training rows' linear errors. Its features are degree-normalized incidence and all 741 pairwise products of distinct standardized columns scaled by \(\sqrt{48/(39\cdot38)}\). This implements the exact off-diagonal kernel used in [the prior ablation](bundles_clock.md#holding-the-representation-constant). The three output channels share the same fitted basis. Shuffle permutes the triples of training errors within each founder before the residual fit. This breaks local action correspondence while preserving the founder-level error distribution. It is a single seeded placebo, so its score alone cannot establish significance.

The two forecast stages cost 4.792 CPU seconds in total on the registration host. This includes duplicate fitting and first-prefix recomputation for the locks. The planning sensitivity charges the models after the first prefix, plus separate menu cost. It excludes Python imports and offline analysis. See the [native schedule study](preserve_panel.md) for spending and external replay sensitivity.

## Fresh results

Lower total verified price is better. The final column extends the 256M decisions through all scheduled jobs. The policies have different job counts and spent different amounts within the cap.

| Policy | 64M | 128M | 256M | 512M | Uncapped |
|---|---:|---:|---:|---:|---:|
| Shared only | 20,335 | 19,179 | 19,005 | 18,937 | 18,932 |
| Fixed two | 20,449 | 19,211 | 18,944 | 18,893 | 18,862 |
| Price after all four | 20,473 | 19,332 | 18,999 | 18,905 | 18,875 |
| Linear | 20,335 | 19,165 | 18,946 | 18,853 | 18,873 |
| Residual | 20,365 | 19,151 | 18,936 | 18,846 | 18,857 |
| Shuffle | 20,335 | 19,161 | 18,956 | 18,865 | 18,883 |

At 256M the residual rule beat price by 63 [30, 100] with 19 wins and 3 losses. Its advantages over fixed, linear and shuffle were 8 [−24, 42], 10 [−21, 40] and 20 [−14, 57]. Intervals resample whole founders in pairs 5,000 times at seed 7719322. The same 64 founders supply every horizon and ablation. The residual advantage over linear at 128M and 512M was uncertain. At 64M it lost 30 [9, 56]. Among 15 extra purchases selected by the residual rule at that tight budget, 13 reached publication. Only one improved the best affordable continuation, while eight made it worse.

The [independent calendar check](preserve_race_validate.py) matched all 1,280 panel records on paid work, jobs, tree score, lower endpoint and both owner paths. At 256M the residual rule used 788 completed jobs and 10.367 billion units through the last credited publications across 64 founders. Linear used 770 and 9.726 billion. Price used 952 and 13.012 billion. Residual had a verified lower endpoint on 59 founders. On three the retained proof came from an opening whose search did not continue. This counts owner provenance and does not imply the three endpoints were unattainable on surviving arms.

### Which choices consumed the margin?

For the leader-first policies decompose loss against the best measured depth into the loss from the chosen depth and the extra loss from the chosen survivor. The identity is
\[
P-\min_k V_k=(V_d-\min_k V_k)+(P-V_d).
\]
The oracle uses only this menu and order. The best total at 256M was 18,899, or 18,898 if permitted to choose any first survivor.

| Rule | Number of founders stopping at depths 1 / 2 / 3 / 4 | Retaining two | Acquisition loss | Survivor loss |
|---|---:|---:|---:|---:|
| Price | 0 / 0 / 0 / 64 | 64 | 44 | 56 |
| Linear | 26 / 16 / 9 / 13 | 29 | 24 | 23 |
| Residual | 21 / 19 / 9 / 15 | 32 | 28 | 9 |
| Shuffle | 20 / 24 / 10 / 10 | 34 | 31 | 26 |

The 82 additional openings selected by the residual model at 256M all published. Of these, 22 improved the hindsight continuation margin and one worsened it. All 32 chosen challengers reached job four, 13 made a strict contribution, and none lowered the net saving. Their total incremental gain over extending their respective leaders alone was 43. The mean forecast was 1.36 against 1.34 realized per selected challenger.

This good agreement on selected actions does not extend to every candidate. Over all 170 eligible 256M opening decisions, linear and residual margin RMSEs were 2.19 and 2.46. On 317 retention alternatives they were 1.75 and 1.87. The repeated-prefix work estimate had smaller absolute errors for both decisions. For opening, extrapolating mean prefix cost erred by 2.83M against 5.71M linear and 6.59M residual. For keeping a second arm, adding both prior prefix costs erred by 7.73M against 8.49M and 15.21M. The forecasts have value for ranking in this trial while a simple cost extrapolation deserves separate evaluation for timing.

### Crossed policies and delayed improvements

The [crossed analysis](preserve_race_cross.py) is exploratory. It keeps existing forecasts unchanged and applies a different rule for survivor selection to the **same paid set**. Every row below uses the leader by current price first, including the two-opening row. The registered fixed control always continues shared first. At 256M the two schedules happened to have identical totals when both arms were retained.

| Openings at 256M | Leader only | Price runner-up | Linear retention | Residual retention | Shuffle retention |
|---|---:|---:|---:|---:|---:|
| Two | 18,986 | 18,944 | 18,958 | 18,949 | 18,965 |
| Three | 18,984 | 18,946 | 18,939 | 18,929 | 18,942 |
| Four | 19,009 | 18,999 | 18,980 | 18,971 | 18,980 |
| Linear stopping | 18,975 | 18,951 | 18,946 | 18,936 | 18,950 |
| Residual stopping | 18,979 | 18,943 | 18,946 | 18,936 | 18,951 |

Holding the residual openings fixed, changing linear to residual retention saved 10 points [1, 22] on four wins and no losses. With exactly three openings it saved 10 [1, 22] on five wins and one loss. Switching the opening rule between linear and residual gave zero aggregate difference with either learned survivor rule. These exploratory intervals are unadjusted for the many comparisons. The best row needs a new trial.

The sequence of hindsight values also shows why the opening gate can fail. At 256M moving from one to two openings saved 63, from two to three saved 34 and from three to four lost 35. Seven founders showed no strict immediate gain from opening compensation, yet could gain 32 points in total by going deeper. At 128M two residual-policy stops of this kind left 15 points. A new experiment should compare one and three starts, with explicit forecasts of the value of a sequence of purchases. Test residual selection only after matching the purchased sets. Retain the simple timing control and penalize the loss of the next incumbent publication before making another purchase.

## Reproduction

The following checks use absolute archived paths. Run from the repository root with the neighboring results archive present. The first seal needs only the earlier training runs and fresh shared prefixes. The second requires all four prefixes. The grading scripts additionally require the audited suffixes and panel schedules.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
T=$(realpath ../ogi-phylo-results/atg-preserve.NpNf9xFy)
python -B -m unittest discover -s docs/atg -p 'preserve_race_test.py'
python -B docs/atg/preserve_race_lock.py "$T" opening --check
python -B docs/atg/preserve_race_lock.py "$T" lock --check
python -B docs/atg/preserve_race_grade.py "$T" --check
python -B docs/atg/preserve_race_validate.py "$T" --check
python -B docs/atg/preserve_race_cross.py "$T" --check
```

The [archive](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/) includes `forecasts.tsv`, `margins.tsv`, `forecast_errors.tsv`, `envelopes.tsv`, `regret.tsv`, `totals.tsv`, `receipts.tsv`, `paid.tsv`, `intervals.tsv`, `crossed.tsv` and `crossed_intervals.tsv`.
