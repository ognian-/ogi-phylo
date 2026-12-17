# Choosing a challenger after the same three openings

**The earlier spectral advantage reversed on new founders.** At the primary 256M allowance, adding the full spectral residual to linear ridge lost 11 points, with paired 95% interval [−30, 3] for the saving. The difference came from ranking two candidates. Changes in whether to keep a challenger contributed zero net points.

The more useful transfer was timing. A forecast specific to the next solver call reduced mean absolute error for completing both continuations from 101.82M to 21.35M. It made no difference to the first retention decisions. In a separate replay, applying the forecast again at each continuation call preserved every upper and lower endpoint for the two main learned policies at 256M and avoided all of their continuation overruns. Ten founders still overran during the openings.

## What was fixed before each purchase

The [previous exploratory comparison](preserve_race.md#crossed-policies-and-delayed-improvements) suggested that the spectral correction could improve retention once three prefixes were paid. The new [plan](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/race/plan.json) covers 64 fresh original founders, seed 7719323. The [opening seal](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/race/opening.json) beginning `16032179` fixed all predictors before the openings. The [decision seal](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/race/lock.json) beginning `72a0c1af` covered 2,816 decisions before the continuations. Both seals replay byte for byte.

* **One opening** uses the complementary donor pair with native shared labeling and extends this arm. Three openings use that pair, compensation and no donor in order. All begin on the same initial grammar. Each opening gets two jobs. The cheapest publication leads, with lexical arm ties. Each restart reserves 60M total verifier units and allows 59M on one attempt, preserving capacity for a cheap later check.
* **Three openings** give two eligible challengers once all three prefixes fit. One control extends only the leader, another extends the current runner-up too. Four selectors cross two publication clocks. Price takes the cheapest qualifying challenger. Linear ridge, spectral residual and the within-founder shuffled residual take the best qualifying predicted margin if strictly positive. All use the same published information. Only the forecasting rules use the candidate features.
* **Timing** charges the initialization and all three purchases, including discarded arms, before comparing the predicted work to the remaining allowance. First run the leader through job 4, then the optional challenger through job 4. In the same order, pay calls through job 8, publishing also at job 6. The gate tests affordability of the two job-four publications. The 256M comparison uses the repeated-cost gate. Other caps use their own locked decisions.
* **Accounting** credits the best affordable physical witness and independently the highest verified lower endpoint, including those from discarded branches. Each started call finishes and counts toward used work and overrun. A retrospective whole-call control admits only complete affordable calls and assumes advance knowledge of their costs. This gives a benchmark for stopping. It does not impose a live execution bound.

The learned rules reuse [coefficients fitted on seed 7719321](preserve_fit.py). The 39 observed inputs, within-founder paired target, degree normalization, exact off-diagonal kernel and shuffle are described in [the previous model](preserve_race.md#models-and-information-flow). The prediction target is leader-alone price minus the best price from extending the leader and this challenger on the same budget. It equals the challenger's contribution beyond the delayed leader minus any gain lost by delaying that leader. We measure both terms at each deadline.

## Prospective scores

Smaller totals are better. The clocks agreed on every retention choice at these caps. The last column finishes the scheduled jobs for the 256M choices. Different rows can have different job counts.

| Policy | 64M | 128M | 256M | 512M | Uncapped |
|---|---:|---:|---:|---:|---:|
| One shared opening | 18,990 | 18,868 | 18,631 | 18,619 | 18,619 |
| Three, leader alone | 19,131 | 18,884 | 18,614 | 18,567 | 18,567 |
| Three, always runner-up | 19,131 | 18,882 | 18,593 | 18,536 | 18,530 |
| Three, price with gate | 19,131 | 18,883 | 18,593 | 18,536 | 18,536 |
| Three, linear | 19,131 | 18,886 | **18,579** | **18,513** | **18,525** |
| Three, residual | 19,131 | 18,885 | 18,590 | 18,526 | 18,538 |
| Three, shuffle | 19,131 | 18,885 | 18,585 | 18,524 | 18,533 |

At 256M the residual rule beat linear on 3 founders and lost on 5. Against shuffle it lost 5 points [−27, 17], with 3 wins and 4 losses. Linear saved 14 [−7, 38] over always retaining the runner-up and 52 [−10, 120] over the single start. The intervals use 5,000 paired whole-founder resamples, seed 7719323. These data support keeping linear as the simpler learned control. The intervals leave considerable uncertainty about generalization. At 64M and 128M the single opening was preferable among the registered policies.

Only 54 founders could pay all three opening pairs at 256M. Among their 108 candidate comparisons, 23 had positive margins and four negative. Only 20 founders had different margins for the two candidates. Linear ordered 65% of these correctly, residual 50%, shuffle 65% and price 45%, with half credit for a predicted tie. Margin RMSE was 1.85 linear, 1.95 residual and 1.92 shuffle.

The optimal hindsight choice on this menu could save 60 points over continuing just the leader. The two gates each excluded 3 points of this opportunity. Linear retained 43 challengers, earned 46 points beyond the delayed leader and lost 11 to delay. Residual retained 45, earned 33 and lost 9. All of these selected challengers reached job 4. At 128M the residual rule earned one point but lost two to delay. Reaching a checkpoint does not ensure the purchase pays for itself.

| At 256M | Jobs published | Used work, billions | Overruns | Lower endpoints | Gain on initially covered cases |
|---|---:|---:|---:|---:|---:|
| Single | 472 | 6.469 | 10 | 56 | 19 |
| Three, leader alone | 688 | 9.971 | 10 | 58 | 18 |
| Three, linear | 926 | 12.135 | 13 | 58 | 23 |
| Three, residual | 946 | 12.016 | 12 | 58 | 21 |
| Three, shuffle | 980 | 12.105 | 12 | 58 | 22 |

The learned portfolios recovered four endpoints beyond the 54 initial owners. Linear and residual each retained three owners unavailable on their planned continuations, plus one further point on a matched owner. All three of those unique owners arose before the opening budget ran out, so no continuation decision was actually affordable there. These synthetic intervals do not change the historical global register. The independent [calendar checker](alternatives_race_guard.py) matched price, owner paths, lower bound, paid work, used work, jobs, calls and overruns on every soft and whole-call schedule.

**Matching published jobs changes the comparison.** On the locked 256M routes without the cap, [equal publication counts](alternatives_race_jobs.py) gave 18,619 for single and 18,608 for all three-opening rules at eight jobs per founder. The latter used 9.933B instead of 6.469B work and recovered 63 versus 56 proof owners. At ten jobs, linear and residual each lost 16 points to the leader alone. By twelve they saved just 5 [−3, 14] and 2 [−4, 9] respectively. The leader alone used 11.370B at twelve jobs, linear 12.551B and residual 12.529B. A tail can run two more jobs after the matched publication. We charged that whole call and credited only the matched checkpoint.

Calibration, physical feature extraction and sealing took 1.225 CPU seconds, including 0.059 for loading the existing model and preparing old timing records. This excludes original training, imports, menu generation and solver work. Charging menu and model CPU left both 256M prices unchanged. Also charging external replay at the historical tariff gave 18,618 for linear and 18,623 for residual. See the [complete panel](alternatives_panel.md) for all tariffs, controls and endpoint receipts.

## A better forecast for the last call

The repeated-cost baseline charges each new pair at the prefix rate. The alternative uses 149 observed job-four continuation costs and 137 tail costs from the earlier reserve experiment, seed 7719322. Historical repeated invocations on the same founder, arm and segment have equal scores. We kept the first and checked cost agreement within 100 work units. Earlier scheduling determined which calls were observed, so this is a selected calibration sample.

For each type of call we find 16 earlier observations. Distance adds the absolute difference in verification work in millions, half the absolute difference in total work excluding one-time coordination in millions, the absolute score gap divided by 100 and two for different arm types. We add the weighted median of old call cost minus old prefix cost excluding coordination to the fresh prefix cost excluding coordination. Weights decrease as \(\exp(-i/6)\) from nearest neighbor zero.

| Mean absolute work error, millions | Repeated | Route-specific |
|---|---:|---:|
| One arm through job 4 | 3.12 | 2.30 |
| One arm, jobs 5–8 | 47.09 | 11.42 |
| Two arms through job 4 | 6.61 | 4.73 |
| Two arms through job 8 | 101.82 | 21.35 |

At 256M, 106 of 108 candidate pairs reached job 4. Both gates predicted 104 with no false accepts. The larger gain appears at completion. Of 97 fully affordable pairs, repeated cost rejected 42 and accepted no unaffordable pair. The route forecast rejected 9 and accepted 3 unaffordable pairs.

**Exploratory call admission.** We held the original decisions fixed and tested the sealed estimates before every continuation call, stopping at the first estimated shortfall. No gate was added before a prefix, whose own price was still unknown. The linear and residual policies had respectively 3 and 2 suffix overruns at 256M. Both guards removed all of these. Repetition lost 14 upper points for linear and 10 for residual, and one lower point each. The route forecast preserved all these endpoints, cutting total used work to 12.018B and 11.938B. Ten prefix overruns still totaled 212.29M. At 128M the route guard allowed four suffix overruns for each rule. A strict implementation still needs a native budget covering both opening and continuation work.

The [combined follow-up](alternatives_panel.md#combining-the-two-diagnostics) changed the opening strategy for the ten founders whose initial verification had exhausted its allowance without publishing a proof. On the other 54 it used the same route guard. This gave 18,512 with proof coverage on all 64 and no observed overrun for linear. This separate experiment needs confirmation on new founders.

## Why did the earlier ranking advantage reverse?

We replayed both cohorts using the original learned timing gate and the new repeated gate. The residual advantage over linear at 256M stayed +10 on the earlier founders and −11 on these fresh ones. On 29 earlier founders with all three paid reserve trajectories, the matched comparison also stayed +10 under the earlier and revised verifier budgets. This subset reflects earlier policy selection and cannot isolate a population-wide effect of the reserve.

The fresh rules differed on 21 founders. On 13 they kept different challengers. Those switches account for the entire 11-point loss. On the other eight only one rule retained a challenger, with zero net difference. Previously ranking contributed +9 of the +10. Replaying only the normalized incidence correction on top of linear gave +4 earlier and +2 now. Adding only the quadratic term reproduced +10 and −11.

For a symmetric coefficient matrix \(Q\) and standardized challenger rows \(x,y\), the quadratic correction to their relative rank is

\[
x^\top Qx-y^\top Qy=(x-y)^\top Q(x+y).
\]

Products involving only shared incumbent coordinates cannot change the rank. They can still affect abstention. Mixed products modulate the challenger contrast by incumbent context. Adding only those mixed products to linear gave +16 earlier and −2 now. Adding only products of two challenger-dependent coordinates gave −1 earlier and −10 now. A quarter-strength correction gave +3 in each cohort, based on only four and two non-tied outcomes. These [diagnostics](alternatives_race_contrast.py) reuse frozen coefficients after examining outcomes and need independent confirmation.

A next test could separate the binary purchase decision from ranking. Train the ranker on differences of two measured challenger margins for one founder, include both orientations and constrain the rank correction to reverse sign when the candidates swap. Compare linear differences, mixed incumbent-by-difference interactions and a preselected damped residual. Keep the clock and the rule for abstaining identical across the ranking comparison. Test the call-admission guard separately, with explicit provision for a cheap initial proof.

## Reproduction

The original paths appear in the seals. From the repository with the sibling results archive present, run

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
V=$(realpath ../ogi-phylo-results/atg-alternatives.IorJGfXi)
python -B -m unittest discover -s docs/atg -p 'alternatives_race_test.py'
python -B docs/atg/alternatives_race_lock.py "$V" opening --check
python -B docs/atg/alternatives_race_lock.py "$V" lock --check
for part in grade guard transfer contrast jobs
do
  python -B "docs/atg/alternatives_race_${part}.py" "$V" --check || exit 1
done
```

The [archive](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/race/) contains the forecast and schedule tables, `values.tsv` and `contrasts.tsv` for the main comparisons, `job_totals.tsv` for matched publications, `times.tsv` and `deadlines.tsv` for timing accuracy, `guard_events.tsv` and `guards.tsv` for admission, and `transfer.tsv`, `ablations.tsv` and `attribution.tsv` for the retrospective checks.
