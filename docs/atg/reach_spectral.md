# Pricing neutral parents before choosing one

## What the forecast knew

[Registration](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/plan.json) · [Prediction lock](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/freeze.json) · [Launch](../../../ogi-phylo-results/atg-reach.AOhb4FEy/panel/launch.json) · [Decision table](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/decisions.tsv)

A neutral parent is a named tree one equal-score nearest-neighbor
interchange (NNI) away from the incumbent. [Enumeration](reach_temporal.md)
prices a strict move on each such parent, followed by a second strict
move when available. It keeps one deterministic cheapest publication
per parent. The decision is which parent and publication pair to admit
to the existing grammar. The [paid study](reach_panel.md) independently
restores the same grammar for every branch and runs eight jobs in four
two-job rounds.

Training used the [62 exploratory pairs](resume_spectral.md#where-the-extra-branches-helped)
on seed 7719316. Match by the neutral donor's exact digest within
founder. In 58 cases the published child also matches. The old screen
excluded six known proposals. That forced a different child in four
cases costing seven points together. Training keeps the original
paid quote and outcomes, with the full set of legal transitions
computed on the matched neutral parent. The [matches](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/discovery.tsv)
give **one selected observation per founder**.

The fresh experiment uses seed 7719317. Of 64 founders, 63 admitted
a comparison with three to fourteen eligible parents apiece. Test-034
was nonbinary and takes ordinary in every policy. It contributes
to policy totals and is absent from prediction errors. The model
lock `ce3c8c31…` contains 2,844 forecasts across 474 pairs and six
models, with 384 decisions at each horizon. The launch pins the
lock before the first held continuation. All selectors see the same
menu. Pay exactly the selected branch for a policy total.

### Directed incidence and conditional compatibility

For one founder let row $i$ be a neutral parent. Column $j$ names the
new clade of a strict first NNI. On a legal arc set $A_{ij}$ to that
move's saving plus its best strict reply saving on the actual first
child. If no reply exists, the second term is zero. All other entries
are zero. The [model](reach_spectral.py) computes four weight matrices.

| Operator | Weights before restoring the legal mask |
|---|---|
| Direct | Unit mass on each arc |
| Normalized | $B = D_r^{-1/2} A D_c^{-1/2}$ using row and column sums |
| Spectral | For $B=U S V^T$, use $U f(S)V^T$ with $f(s)=s/(1/4+s^2)$ |
| Shuffle | Permute both axes of the spectral matrix independently with a seed derived from $A$ |

The singular-value-preserving shuffle acts before clipping. For every
operator, clip negatives, add $10^{-6}$ mass per legal arc, mask out
every impossible edit and normalize rows to get $P$. The right and
left spaces name different objects. Off-diagonal support introduced
by filtering cannot authorize a move.

For each arc, read two bitsets of possible reference and alternative
states at the new clade on its actual child. At the same named clade
on another child's arc, count sites with disjoint possible-state
sets. A site with both states possible agrees with either singleton.
Average the count over other parents reaching the same clade. This
is a local Fitch statistic. It does not impose an equality on internal
labels of different trees.

Aggregate seven arc features using the same $P$ per variant. These
are joint saving, novelty relative to strict incumbent moves, legal
reply count, changed root sites, ambiguous clade sites, reply saving
and the disjoint-set count. Add the within-row variance of saving and
one measure of access shared with other parents, the mean dot product
of each row of $P$ with every other row. Shared base features are the
incumbent score, hold and wide bills, immediate quote saving, counts
of eligible parents, split columns and row support, and counts of
changed and ambiguous neutral root sites.

### Forecast and loss

Fit standardized ridge regressions with penalty 25 and an unpenalized
intercept. Targets are additional savings from the quote through jobs
two, four and eight, and total native work from the restart through
job eight in millions. Project the three savings onto nonnegative,
nondecreasing sequences by equal-weight isotonic regression and
truncate predicted work at zero. Price uses historical mean savings
and work, ranking by the cheapest quote. Context adds only the
incumbent score, hold and wide bills and immediate quote saving.
The four geometric variants use every common covariate and the
same nine aggregated scalars.

Choose the lowest predicted score at each horizon, breaking ties by
lexical parent ID. Primary decisions use the eight-job horizon. Also
price work at one score point per 5M units. The column named
`utility` is the resulting **penalized score**, lower is better.
Regret at each checkpoint compares the selected branch to the best
actual branch at that checkpoint. Each founder has weight one. For
squared error, average over the founder's available parents first.
Subtracting the founder mean error before squaring isolates prediction
of differences among its parents. Intervals use 5,000 resamples of
whole founders with seed 7719317. Comparisons are descriptive.

The common [fresh menu](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/fresh/cost.json)
cost 4.33 CPU seconds of enumeration and 91.85 of physical delivery
across two workers. [Fitting and locking](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/lock-run.log)
took 1.26 CPU seconds including reading, feature construction and
integrity checks. Those costs and independent replay are outside
the native branch charge. The common hold and wide acquisition is
also separate.

## Held results

**The filter changed nine of the direct model's 64 decisions.
It lost four, tied five and won none.** The 21-point difference
includes 12 on test-053 alone. The six selectors share the same
menu, so this comparison isolates forecasting and ranking once
all parent offers have been screened.

### Choosing once for eight jobs

The [primary trajectories](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/grade/summary.tsv)
follow the same nominated parent across checkpoints. A lower score
wins. The regrets in parentheses compare to each checkpoint's own
best observed parent. The row of minima can switch parents at each
checkpoint, hence it has no single work bill.

| Rule | Admission | Two jobs | Four jobs | Eight jobs | Native work, M |
|---|---:|---:|---:|---:|---:|
| Price or context | 19,811 (0) | 19,706 (15) | 19,641 (24) | 19,403 (121) | 2,461.52 |
| Direct | 19,812 (1) | 19,708 (17) | 19,642 (25) | 19,399 (117) | 2,462.72 |
| Normalized | 19,814 (3) | 19,714 (23) | 19,651 (34) | 19,406 (124) | 2,509.06 |
| Spectral | 19,815 (4) | 19,721 (30) | 19,657 (40) | 19,420 (138) | 2,475.19 |
| Shuffle | 19,820 (9) | 19,712 (21) | 19,646 (29) | 19,408 (126) | 2,458.47 |
| Per-checkpoint minimum | 19,811 | 19,691 | 19,617 | 19,282 | — |

The eight-job minimum uses 3,123.48M native units on the chosen
branches. Common acquisition and wide add 1,591.04M to every row.
A forecast targeting the actual stopping horizon can select differently.
At two jobs price, direct, normalized, spectral and shuffle incurred
regrets of 15, 20, 20, 18 and 18. At four jobs they incurred 24, 24,
24, 30 and 26. All models picked the cheapest admission at horizon zero.

When charging one point per 5M, the normalized selector achieved the
lowest penalized score among registered forecasts, 19,880.93 from
19,397 plus 2,419.66M units. Price achieved 19,895.30, direct
19,890.12, spectral 19,894.44 and shuffle 19,887.55. The best
penalized branch in hindsight sums to 19,797.55.

### Disagreements and opportunities

Eight of the nine [spectral versus direct changes](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/grade/disagreements.tsv)
changed the proposed strict child. Spectral lost five points on
test-007, two on test-021, twelve on test-053 and two on test-060.
The whole-founder 95% resampling interval for the mean saving over
direct was [−0.813, −0.031]. On this sparse support the direction
comes from four cases. Against price, spectral changed fifteen
choices and won three, tied six and lost six. Against shuffle, it
won six, tied six and lost six.

The [opportunity audit](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/grade/opportunity.tsv)
counts 469 distinct offered children among the 474 pairs. Five
children arose from two parents. All five pairs had different work
and identical terminal witness bytes. Different final scores occurred
on 57 of the 63 eligible founders.

The six terminal selectors between them nominated 95 parents giving
93 distinct strict children. Choosing the best among their nominees
in hindsight still missed 91 points on 23 founders. Permitting an
ideal tie-break among the cheapest admissions reduces price's regret
from 121 to 95. **On 22 founders the best terminal score requires
accepting a higher admission price.**

### Forecast errors

[Mean squared errors](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/grade/losses.tsv)
on 63 whole menus follow. No admission forecast was wrong. Scores
and savings have the same squared error on this panel.

| Target | Price | Context | Direct | Normalized | Spectral | Shuffle |
|---|---:|---:|---:|---:|---:|---:|
| Two jobs | 1.953 | 1.862 | 1.636 | 1.649 | 1.658 | 1.638 |
| Four jobs | 5.015 | 4.722 | 4.374 | 4.404 | 4.500 | 4.270 |
| Eight jobs | 14.834 | 15.582 | 16.670 | 16.543 | 16.498 | 16.180 |
| Eight jobs within founder | 6.462 | 6.483 | 6.723 | 6.767 | 6.839 | 6.786 |
| Work in millions | 1,449.45 | 470.16 | 507.92 | 516.93 | 549.03 | 527.24 |
| Work within founder | 146.06 | 145.08 | 159.91 | 168.32 | 196.03 | 166.29 |

Geometry helped estimate early savings. The effect reversed at eight
jobs. The interval for spectral minus price squared error then spans
[0.67, 2.75]. The context variables largely explain how much **different
founders** cost. They do little to identify the cheapest parent on a
given founder.
## Exploratory checks

The two extensions were designed during paid dispatch, after seeing
how often primary nominations differed and before reading test
responses. They are separate from the pre-dispatch comparison.

### Preserve each legal second split

The primary matrix reduces all legal replies to a maximum per first
split. [Unfold the three-way table](reach_spectral_paired.py) with
parent as row and the ordered pair of first and second named splits
as column. A path ending at the first split gets an explicit null
second index. Put its total two-step parsimony saving in that cell.
Filter exactly as before, restore support and sum mass back onto the
first split. Use the same nine weighted statistics and refit on the
same discovery labels. Direct now gives each legal path one vote.
This [supplemental design](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/paired-plan.json)
changes only the weights. The [supplemental forecasts](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/paired/manifest.json)
were fixed before reading continuation labels and took an additional
2.13 CPU seconds including historical reconstruction.

The [ordered pairs](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/paired/grade/summary.tsv)
yielded 19,403 direct, 19,405 normalized, 19,403 spectral and
19,395 shuffled. Spectral changed ten of its earlier choices,
won three, tied five and lost two. It recovered 17 points, the
entire earlier deficit against price. Shuffle recovered 13.
Under the cost penalty, ordered spectral improved its earlier
penalized score by 6.65 to 19,887.79. Its work error of 608.85
was higher than its original 549.03. Retaining ordered reply
identity yields no clear comparative advantage on this panel.

### Learn from differences within the same founder

To test the limitation of one discovery label per problem, the
[second design](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/secondary.json)
uses all paid branches of training founders on seed 7719317.
[Cross-fitting](reach_spectral_crossfit.py) keeps every offer on the
same founder together, in eight folds by numeric ID modulo eight.
In each training menu subtract mean covariates, mean saving beyond
quote and mean native work. Give each menu unit weight in total and
fit standardized ridge with penalty 25. In the held fold subtract
the menu mean only from pre-continuation covariates. The predicted
deviations compare choices within a founder. No forecast of the
absolute bill is possible from that fit.

The mask ablations omit the two neutral-root features, changed
first-child root sites, child ambiguity and conditional conflict.
A [published-child control](reach_spectral_published.py) scores the
best one and two further strict steps **from each selected strict
child** and counts reachable first moves, reply paths and second
split columns. Pricing these extra steps took another 5.88 CPU
seconds. That is a more expensive information set.

The [cross-fitted results](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/crossfit/summary.tsv)
separate ranking by terminal score and ranking by penalized score.
The within-founder mean squared error column uses the terminal score.

| Rule | Eight-job score | Within-founder error | Penalized score when targeting cost |
|---|---:|---:|---:|
| Price | 19,403 | 6.462 | 19,895.30 |
| Direct | 19,405 | 6.722 | 19,901.09 |
| Normalized | 19,411 | 6.781 | 19,906.57 |
| Spectral | 19,405 | 6.775 | 19,893.64 |
| Shuffle | 19,401 | 6.613 | 19,905.85 |
| Direct without masks | 19,412 | 6.611 | 19,902.10 |
| Spectral without masks | 19,404 | 6.601 | 19,897.13 |
| Published child | 19,399 | 6.408 | 19,885.57 |

Direct and spectral disagreed nine times and tied in aggregate.
Removing masks changed the rankings in both directions. The additional
child scan had the lowest error and penalized score here, with small
differences. Its cost-sensitive choices led to 19,392 and 2,467.84M
units. The overlap in the regression training sets and the evaluation
on a single panel call for a fresh test before deployment.

## Why a good quote can lose late

A large discrepancy suggested one more physical test. For each of
the eleven founders where price missed at least five terminal points,
the best branch selected in hindsight reached the depth-three paths
producer. The price branch reached it on only one. On test-040 the
cheaper offer led by five at admission and six after six jobs, yet
finished 14 behind. On test-053 spectral chose p004 at 429 and
finished at 428 without reaching paths. Direct chose p003 at 428
and reached 416 after a final paths job.

After inspecting the outcomes, [repeat the physical trajectories](reach_spectral_clock.py)
for the union of price, direct, spectral and the **previous** hindsight
choice on all 64 founders. This yields 117 unique branches. Keep both
donors, the restored grammar, seeds, proof settings and eight-job horizon.
Move paths to the start of each generation and cap each such call at
5M. This changes both timing and budget. It tests schedule dependence.
It cannot isolate the effect of visits to a particular producer.

All [117 new branches](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/clock/history.tsv)
replayed successfully. Each restored the same admission grammar and
witness bytes as its original run. The two schedules in the
[paired comparison](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/clock/grade/summary.tsv)
used unequal work. The complete extension cost 5.760B native units,
204.44 solver and 191.83 replay CPU seconds. Parent choices stay fixed.

| Choice | Ordinary | Early 5M | Early wins / ties / losses | Ordinary M | Early M |
|---|---:|---:|---:|---:|---:|
| Price | 19,403 | 18,839 | 56 / 5 / 3 | 2,461.52 | 3,092.13 |
| Direct | 19,399 | 18,825 | 56 / 6 / 2 | 2,462.72 | 3,087.84 |
| Spectral | 19,420 | 18,825 | 58 / 5 / 1 | 2,475.19 | 3,109.03 |
| Ordinary schedule's hindsight winner | 19,282 | 18,866 | 48 / 10 / 6 | 3,123.48 | 3,084.79 |

The previous hindsight advantage over price **reversed from 121 ahead
to 27 behind**. Its original 22 wins on founders where even the best
admission tie-break failed became eight wins, seven ties and seven
losses. On those founders the ordinary schedule reached paths in
three price branches and 19 hindsight branches. The 97-point lead
over lexical price on that subset became a one-point deficit. The
95-point gap calculated earlier uses perfect tie-breaking at the
cheapest price.

The two test-053 branches now both scored 415. Direct and spectral
differed by a single point on four founders, two wins each, and
tied on the other 60. The post-hoc test selected branches using
ordinary results, so it cannot identify the best parent under early
paths. It suggests first fixing the producer schedule and funding,
then testing whether neutral-parent ranking adds anything. A fresh
comparison should include the six-arm window and immediate paths
from the unchanged incumbent under the same end-to-end budget.

## Reproduction

The [primary grade](reach_spectral_grade.py) verifies the pre-dispatch
lock, selected menu, actual job prices and all saved native receipts.
Run from the checkout with the sibling archives and the pinned
Python environment. The schedule check uses the CPU numbers stored
on the original command lines.

~~~sh
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
P=/tmp/larch-atg/env/bin/python
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
"$P" -B docs/atg/reach_spectral_test.py
"$P" -B docs/atg/reach_spectral.py "$Q" --check
"$P" -B docs/atg/reach_spectral_grade.py "$Q" --check
"$P" -B docs/atg/reach_spectral_paired.py "$Q" --check
"$P" -B docs/atg/reach_spectral_paired_grade.py "$Q" --check
"$P" -B docs/atg/reach_spectral_published.py "$Q" --check
"$P" -B docs/atg/reach_spectral_crossfit.py "$Q" --check
"$P" -B docs/atg/reach_spectral_clock.py "$Q" --cpus 14,15 --check
"$P" -B docs/atg/reach_spectral_clock_grade.py "$Q" --check
~~~
