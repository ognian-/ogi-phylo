# When does enrichment reach a useful path?

**A short list of profitable edits predicts access to the expensive producer.**
Under ordinary scheduling, a successful first pair resets the job cursor.
With few improving nearest-neighbor interchanges (NNIs) left, the cursor
often reaches the paths job before another reset. The first-pair analysis
below is exploratory. In the pre-dispatch test, conditioning on compatible
replies improved score forecasts over the clock alone. The directed spectral
filter gave little further improvement and every model chose the same schedule.

## Locked comparison

The [design](../../../ogi-phylo-results/atg-shift.vh99z6DD/spectral/plan.json)
preceded acquisition. We used the fixed hold action for each of 64 new
founders at seed 7719314. Inputs end at the committed wide admission
following the fourth job. The [intervention launch](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/launch.json)
pins the prediction digest
`43e1d85a2cc75956a7093b000322bc86b1590d53adff6a0e8695f08c98b7c3c4`.
All 1,280 forecasts cover jobs 2, 4, 6 and 8. They compare four schedules
and five models. No subsequent score, proof or producer trace enters the
locked inputs. The unit of comparison is the founder. Each founder has
four runs, each independently replayed.

**Why direction matters.** A first edit changes the tree on which we can
buy the next edit. A second named split may be legal on only a subset
of those trees. Our [transfer matrix](shift_spectral_graph.py) keeps
first edits on one axis and second splits on another. An entry $A_{ij}$
is the positive gain of that exact reply, zero otherwise. For the two
highest-gain replies of each retained first choice, we also price the best
positive third edit on its actual child. Other replies carry only their
own gain. This replaces the earlier sum over potentially conflicting
siblings with a price attained on one path. The current NNI neighborhood
still omits edits available through other producers.

* Retain first moves within three of the best gain, plus up to two
  excluded probes, the closest and the farthest miss with deterministic
  bitset tie breaks. The exhaustive audit does not feed the predictor.
* Direct averages the compatible reply prices with uniform weights.
  Raw uses $B=D_r^{-1/2} A D_c^{-1/2}$ with row and column sums and
  zero-degree denominators set to one. For $B=U S V^T$, the spectral
  version uses $U [2S/(1+S^2)] V^T$, acting on the diagonal entries.
  Keep both singular bases so replies map back to first choices.
  The shuffle permutes whole filtered rows using a hash of the incidence
  matrix. This preserves singular values before masking.
* All four variants suppress negative weights, restore the physical
  feasibility mask and give each legal arc a uniform mass of $10^{-6}$.
  Row-normalize, add the first gain, and take the maximum and mean over
  first choices. The models share direct features counting legal edits
  and reachable replies, maximum compatible prices through each depth,
  admission improvement and newly displayed clades. Every admission
  introduces two new clades in the attaining literal, so that last count
  provides no discriminating signal. It does not measure new derivations
  in the full grammar.

The [clock model](shift_spectral.py) uses the actual schedule and remaining
jobs. We fit separate standardized ridge regressions with penalty 25 for
each producer, predicting the probability of strict improvement, expected
gain and producer work. Direct and transfer arms append the above features.
The historical data contain 256 wide histories from the four preceding
policy panels, selected by their original policy protocol. Across 2,048
jobs, pure and paid depth zero each occurred 813 times, repair depth zero
and paid depth one each occurred 161 times, repair depth one and paths each
occurred 50 times. All 50 paths calls improved. There was no immediate
or repeated paths treatment in training.

The forecast propagates probability over cursor and prior paths calls.
A strict improvement resets the cursor. Otherwise the next producer gets a
turn. Insert paths after 0, 5 or 7 other jobs on each fresh generation, or
omit it. With $k$ earlier paths calls we divide the fitted paths gain and
success probability by $1+k$, preserving the work prediction. This decay
is a heuristic. Unobserved regional and repair depth two jobs borrow the
repair depth one fit. Paid depth two borrows paid depth one. The work
forecast is cumulative producer work, separate from total native work,
proof and external replay. The model tracks eight remaining job slots
and holds the initial geometry fixed during rollout. The conditional
follow-up below updates geometry from the first observed pair.

## What held up

Founder-average mean squared error for saving from the admission price is
shown below. Mean over schedules is taken within founder. The paired
intervals resample 64 whole founders 5,000 times with seed 7719314.

| Jobs | Clock | Direct | Raw | Spectral | Shuffle |
|---|---:|---:|---:|---:|---:|
| 2 | 12.143 | 8.349 | 8.333 | 8.320 | 8.363 |
| 4 | 19.076 | 11.776 | 11.736 | 11.727 | 11.708 |
| 6 | 22.292 | 13.879 | 13.804 | 13.795 | 13.825 |
| 8 | 24.919 | 17.869 | 17.788 | 17.786 | 17.861 |

The eight-job spectral minus clock difference was −7.134 (95% interval
−12.829 to −2.390). Spectral minus direct was −0.083 (−0.185 to +0.009)
and spectral minus shuffle was −0.076 (−0.238 to +0.103). In ordinary
alone direct scored 13.175 and spectral 13.182. All models picked advance
for all 64 founders. It attained the best observed eight-job score on
every founder, including ties. There was no decision gain from the filter.

**The work model transferred poorly.** Eight-job producer work MSE in
millions of units squared was 1,364.83 for clock and 4,802.12 for spectral.
The latter projected 254.9 advance paths calls consuming, with other
producers, 13.71 billion units. The runs made 324 calls and consumed
7.78 billion. The exposure and cost errors point in opposite directions.
Of 2,048 fresh jobs, 366 were outside the declared training schedule
support, including every advance paths call and the previously unseen
producer kinds. Use the actual ledger for charging.

In a post-lock budget diagnostic, each model chose the largest predicted
gain at a completed pair whose predicted producer work fit 50 million.
All chose ordinary through eight jobs. Four exceeded the forecast budget.
Scoring only the last actually affordable pair gave 436 points of gain
versus 641 for a hindsight chooser over all affordable pairs. This is a
checkpoint calculation. It neither interrupts an in-flight call nor charges
other work. The separate policy analysis measures total native costs.

**Proof response remained distinct.** The 240 matched historical wide
histories showed no change in retained lower endpoint. The locked
forecast was therefore zero. In the fresh runs 240 of 256 comparisons
had both endpoints, spanning 60 founders. All retained changes were zero.
A separate terminal 3M proof compared with a 3M admission proof gave
26 increases, 36 decreases and 178 ties, zero-forecast MSE 0.317. Advance
alone gave six increases and 18 decreases. Sixteen comparisons lack a
matched endpoint. Only verified evidence can raise a lower bound.

## How the producer earns its gains

Every one of the 1,494 points gained under advance arrived on a paths
job. Later calls face a changing mix of founders and states. These are
conditional totals, with producer work in millions.

| Paths call in advance | Visits | Strict gains | Points | Work |
|---|---:|---:|---:|---:|
| 1 | 64 | 64 | 795 | 3317.74 |
| 2 | 64 | 62 | 368 | 1631.45 |
| 3 | 62 | 54 | 169 | 1060.23 |
| 4 | 54 | 37 | 98 | 791.23 |
| 5 | 37 | 24 | 37 | 492.36 |
| 6 | 24 | 13 | 18 | 296.51 |
| 7 | 13 | 6 | 9 | 126.98 |
| 8 | 6 | 0 | 0 | 53.11 |

Ordinary reached paths 12 times for 102 points and delay twice for 20.
The two wide admissions with no strictly improving NNI illustrate the
effect. In both, the first improvement arrived at pair one under advance,
pair three in ordinary and pair four under delay. Neither improved under
omission.

| Founder | Admission | Advance | Ordinary | Delay | Omit |
|---|---:|---:|---:|---:|---:|
| test-026 | 273 | 254 | 264 | 266 | 273 |
| test-049 | 383 | 365 | 368 | 370 | 383 |

**Reply-scan audit.** Historical wide admissions needed 1,213 parent
scans for exhaustive two-step pricing. The band used 1,013 and recovered
all 1,530 points. Adding 93 probes changed nothing. On the 64 fresh
admissions the band used 285 of 341 scans and recovered 410 of 412
points. Adding 27 probes missed the same two points on test-022. There,
the best first choice plus reply cost ten points less than the admission
within the band and twelve less unrestricted. The predictor also paid
595 third-step scans on the fresh panel. These scan counts do not measure
total work. The earlier recommendation came from a different distribution
of starting trees, before a wide donor was already installed.

## Updating after one observed pair

This [supplement](shift_spectral_late.py) is exploratory and separate
from the pre-dispatch forecasts. Test-000 was used to inspect the trace
schema and is excluded, leaving 63 fresh founders. The ordinary model
uses the 256 older wide histories for fitting. Only the admission and
pair-one witnesses and pair-one producer records contribute fresh
features. After advance there was no matching historical treatment,
so we report a separate leave-one-founder-out comparison within the
63 fresh advance runs.

Clock inputs are menu cursor, paths calls and the share still available
of 50M producer units. Trace adds first-pair gain, work and producer
counters including path nominations and joins. The direct model adds
current legal counts, compatible prices and changes in displayed clades.
For the spectral and shuffle variants, weight a feasible second edge by
its gain times one plus two indicators. One tests whether the first
new branch survives. The other tests whether the second new branch
intersects a clade added during the observed pair. Use the same rectangular
filter and final legal mask. This conditions the transfer on clade identity
even where a count is uninformative.

| Ordinary, next six jobs | Clock | Trace | Direct | Spectral | Shuffle |
|---|---:|---:|---:|---:|---:|
| Remaining gain MSE | 9.676 | 9.482 | 8.761 | 8.758 | 8.834 |
| Paths appearance Brier score | .1229 | .1197 | .0816 | .0824 | .0810 |
| Gain on paths jobs MSE, including zeros | 9.487 | 9.347 | 6.881 | 6.922 | 6.888 |
| Gain still affordable at 50M MSE | 9.726 | 9.606 | 8.966 | 8.950 | 8.896 |

Among the 53 ordinary first-pair successes, all had the same reset cursor.
Direct reduced paths-appearance Brier score from .0992 to .0565 here.
A descriptive split chosen after inspection isolates the signal.

| After a first-pair success | At most one profitable NNI | Two or more |
|---|---:|---:|
| Historical ordinary histories later reaching paths | 22/39 | 9/183 |
| Fresh ordinary histories later reaching paths | 6/7 | 0/46 |

Six of the ten first-pair stalls also reached paths. Four of those six
had more than one profitable NNI, so this split is conditional on a reset.
On advance the first pair displayed four to eleven new clades. Another
paths call occurred on 61 of 63 founders. Remaining gain MSE was 21.22
for clock, 19.85 direct, 19.84 filtered and 19.84 shuffled. The data
favor measuring the accessible edits before spending on the decomposition.

**Next test.** At the first reset, count the remaining profitable NNIs
and estimate work for one paths call from actual nominations and joins.
Reserve an early paths attempt when the small neighborhood predicts a
later automatic release anyway. Compare it to buying two early calls
unconditionally and to waiting under the same total-work allowance.
Record the cost of unsuccessful attempts and retain the prior proof owner.
The post-hoc threshold needs a new roster before it can guide a default.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-shift.vh99z6DD/spectral)
contains the pre-decision inputs, frozen predictions, independent
after-pair study and [graded tables](../../../ogi-phylo-results/atg-shift.vh99z6DD/spectral/grade).
The earlier grader copy in `grader-pilot` predates the support and
call-count summaries. Its six common output tables are byte-identical.
From the repository root with the archived interpreter, run

~~~sh
Q=$(realpath ../ogi-phylo-results/atg-shift.vh99z6DD)
P=/tmp/larch-atg/env/bin/python
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
"$P" -B docs/atg/shift_spectral_test.py
"$P" -B docs/atg/shift_spectral_prepare.py "$Q" --check
"$P" -B docs/atg/shift_spectral.py "$Q" --check
"$P" -B docs/atg/shift_spectral_late.py "$Q" --check
"$P" -B docs/atg/shift_spectral_grade.py "$Q" --check
~~~

These checks regenerate the predictions and scores from pinned files.
The policy component owns the native runs and independent proof replays.
