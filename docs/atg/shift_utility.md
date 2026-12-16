# Choosing a paths budget before the next eight jobs

## Prediction contract

The [confirmation design](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/utility/plan.json)
compares three actions on the same wide admission. Ordinary places paths
after five jobs. The other actions run it immediately with a per-call cap
of one or five million native work units. A successful generation can
invoke paths again. The clocks, prefixes and proof allowances are matched
to the confirmation experiment.

We assigned utility $U=G-W/5{,}000{,}000$, where $G$ is the verified score
reduction from the admission and $W$ is the native continuation charge.
This research choice values a score point at five million work units.
The previous panel paid 1.094 billion more units for 248 additional
points when increasing the immediate cap from one to five million, about
4.41 million per point. We rounded the exchange rate before validation.
Common hold and admission charges do not affect the arm ranking. The
secondary outcome uses completed checkpoints under a 64M total budget
including both common charges, with the original hold retained if wide
is unaffordable.

We trained [separate regressions](shift_utility.py) on the 64 founders
of seed 7719314. Inputs include the admission price, acquisition and
wide admission costs and the [compatible edit features](shift_spectral.md).
Clock uses each schedule's mean. The other four variants share their
context and differ only in reply weighting. The ridge penalty is 25
after centering and standardizing inputs. A separate linear fit for
each target gives the same utility forecast as subtracting the fitted
work charge from predicted savings. Pick the maximum, breaking ties in
one, five, ordinary order. An exploratory context-only ablation uses the
three acquisition values and excludes all edit geometry.

The fresh seed 7719315 supplied 64 founders. One ternary prefix
(test-033) had no supported binary transfer. Before dispatch we added
a fallback to the clock prediction for all variants on this founder,
retained the original fit in `utility/binary`, and asserted exact equality
of all fitted coefficients. The [launch](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/policy/launch.json)
pins the 960 predictions through digest
`e5e4618c63b39c677bdcdcdb047ffa5089ca7ca12893dbba32986c948d58af63`.

## What the exchange rate bought

The locked geometry models made **identical choices** on the primary
outcome. Each chose one million on 25 founders and five million on 39.
Clock chose five million throughout. The following totals charge the
common acquisition and the selected arm once. External replay and the
separate terminal proof are outside the charge. Regret is total utility
lost to the best observed schedule on each founder at the same rate.

| Choice | Final score | Work, billions | Utility per founder | Total regret |
|---|---:|---:|---:|---:|
| Ordinary | 20,024 | 3.646 | 0.848 | 777.12 |
| One million | 19,443 | 3.690 | 9.789 | 204.93 |
| Five million or clock | 19,091 | 4.807 | 11.797 | 76.38 |
| Direct, raw, spectral or shuffled | 19,155 | 4.396 | 12.083 | 58.13 |
| Acquisition only, exploratory | 19,152 | 4.388 | 12.156 | 53.43 |
| Best realized utility per founder | 19,111 | 4.325 | 12.991 | 0 |

Relative to five million, the mixed selection gained 0.285 utility
per founder with paired 95% interval −0.253 to +0.773. Relative to
one million it gained 2.294 (+0.947 to +3.709). Intervals use 5,000
whole-founder bootstrap samples, seed 7719315. The exploratory acquisition
control differed on just two founders. This small panel offers no
evidence for an incremental scheduling benefit from spectral filtering.

The mixed selection separates cohorts with different realized marginal
costs. On the 25 selected for one million, upgrading to five million
would have gained 64 points at an extra 411.25M work. On the other 39,
the same upgrade gained 288 points for 705.99M work. Holding the choices
fixed, the observed trade beats both fixed immediate schedules between
2.45M and 6.43M work units per score point. The endpoints describe the
realized sample and are sensitive to future prices.

## A hard envelope changes the decision

Under the independent 64M all-in objective, direct, raw and spectral
chose five million for every founder. Shuffle differed once, on a tie
in attained price. The score sum was 19,403 against 19,704 for fixed one,
20,229 for ordinary and 19,387 for a hindsight chooser. All 64 hold
checkpoints fit. Seven wide admissions exceeded the remaining budget.
Among the five-million runs, one additional founder reached wide but
could not afford the bootstrap. Seven more completed only some suffix
checkpoints and 49 could fund all eight jobs. This exercise reads
completed checkpoints from fully charged runs. It cannot guarantee that
the next in-flight producer will stay under budget.

## Forecast calibration

Mean squared errors use 192 matched branches with three alternatives per
founder. Work targets are in millions of native units.

| Target | Clock | Direct | Raw | Spectral | Shuffle | Acquisition only |
|---|---:|---:|---:|---:|---:|---:|
| Saving | 41.49 | 34.40 | 34.43 | 34.46 | 34.48 | 41.38 |
| Suffix work | 1262.94 | 315.09 | 315.45 | 315.58 | 318.24 | 285.29 |
| Paths work | 73.75 | 80.42 | 80.46 | 80.39 | 80.76 | 74.06 |
| Utility | 86.74 | 46.24 | 46.16 | 46.20 | 46.63 | 48.74 |
| Saving at 64M | 122.01 | 61.14 | 61.12 | 61.13 | 61.27 | 51.77 |

The spectral minus direct utility MSE difference was −0.044, with
paired 95% interval −0.329 to +0.229. The large improvement over the
clock mostly survives when only acquisition features are available.
Unconstrained regression produced negative paths-work predictions on
14 ordinary branches for the spectral model. We retained the frozen
outputs in grading. No total-work prediction was negative. A useful next
test would separate the chance of any paths call from its positive cost
and fit the *difference* in cost between the two caps, so the common
verification burden does not dominate the targeting signal.

## Reproduction

The [confirmation archive](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/utility)
holds the plans, fitted coefficients, inputs, schedules, per-founder
choices and grades. From the repository root run

~~~sh
Q=$(realpath ../ogi-phylo-results/atg-shift.vh99z6DD)
P=/tmp/larch-atg/env/bin/python
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
"$P" -B docs/atg/shift_utility_test.py
"$P" -B docs/atg/shift_utility.py "$Q" --check
"$P" -B docs/atg/shift_utility_grade.py "$Q" --check
~~~
