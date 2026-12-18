# R14 · Forecasting the first payment during bank growth

We ask what a solver could have prioritized *before* generating the next batch. A forecast may point to a known inequality or to a coordinate on which to look for an unknown inequality. The outcomes are payments in the returned checked packing. An alternative optimum may select different rows. None of the forecasts adds proof credit.

## Where a spectral shortlist helped

The residual model found **18 first payments in twelve lists of 50 candidates**. Fifteen fell outside the entire direct shortlist, including its boundary ties. Direct ranking found an expected 15.525 first payments. At 200 places direct recovered more. **The advantage at 50 disappeared in four further steps with basis reuse.** The most useful next experiment is to test the incremental value of each model's unique nominations under exact refits.

The [primary comparison](../docs/atg/origins/forecast-r14-summary.tsv) trains on R13 from other datasets and scores R14. The table averages six steps apiece for d3 and d4. d1 supplied no positive events. The [individual forecasts](../docs/atg/origins/forecast-r14-detail.tsv) retain its zero-event step. All data here are from the ordinary growth path, with the separate basis-reuse experiments below.

| First payment | AUC | Average precision | Hits at 50 | Outside direct at 50 | Paid mass at 50 | Hits at 200 |
|---|---:|---:|---:|---:|---:|---:|
| Random order | 0.500 | 0.0009 | 0.046 | 0.044 | 0.14% | 0.18 |
| Margin only | 0.909 | 0.0052 | 0.261 | 0.246 | 0.88% | 1.04 |
| Direct | 0.928 | 0.0192 | 1.294 | 0 | 1.94% | 5.42 |
| Local fit | 0.937 | 0.0207 | 1.250 | 1.167 | 2.44% | 4.33 |
| Temporal fit | 0.937 | 0.0241 | 1.250 | 1.000 | 6.29% | 4.08 |
| Residual fit | 0.939 | 0.0194 | 1.500 | 1.250 | 6.75% | 3.92 |
| Walk fit | 0.941 | 0.0181 | 1.250 | 1.000 | 4.90% | 3.58 |

The 389 first payments include 140 on rows with observed births after the opening bank. Only 35 of those 140 paid on the very next batch. Restricting the ranking to observed births preserves a small hit advantage for residual over direct (1.50 versus 1.27), while mass recovery reverses (15.95% versus 18.82%). Requiring an unused column support left the overall first-payment metrics unchanged.

**The apparent benefit depends on phase and training set.** On the four pilot decisions residual trailed direct 1.00 to 1.60 hits. On the next eight, residual found 14 first payments, temporal 13 and direct an expected 9.125. Twelve of the 14 residual hits were outside direct. The corresponding mass fractions were 9.07%, 9.33% and 1.57%. On d4, steps 7 and 8 alone account for 98% of that dataset's total residual mass fraction. In each of those two steps the certified ceiling stayed flat. Mass here is the fraction of total first-payment row weights selected per transition. The objective also depends on each row's right-hand side and displaced payments.

The exploratory 40 direct plus 10 residual shortlist earned 1.125 hits on those eight later steps versus 1.25 for ordered direct. The simple quota discards too many useful direct candidates. Retrospectively fitting on both releases from the other datasets also reduces residual hits on R14 to 1.00. With this same pooled training protocol, R13's best of the fitted first-payment shortlists was local at 2.25 hits versus 1.35 direct and 1.17 residual. These reversals argue for another independent test before deploying any of the policies.

## What should remain separate?

* **Returning payments.** There were 235 returns. Direct recovered 8.17 per list of 50 at AUC 0.704, versus 7.97 from previous mass alone and 4.08 for residual at AUC 0.544. The old payment is a strong feature for a return and is constant for a first payment.
* **Discovery of new supports.** There were 137 previously unseen supports that paid immediately. Residual raised coordinate AUC from 0.960 direct to 0.978, yet 50 coordinates touched only 44.4% of new paid supports versus 71.3% for direct. On the eight later decisions, spreading nominations over blocks raised walk reach from 48.0% to 71.2%. Direct reached 76.0% and block-diversified degree reached 78.8%. A wide support can supply many easy positive coordinates but only one distinct discovery.

## Data and holdouts

The [input ledger](../docs/atg/origins/forecast-r14-sources.tsv) records parent proof and price-history digests. The [reader](benchmark-r14-forecast-reader.hpp) reconstructs each growing catalogue, keeps primitive and cut ordinals separate and checks every inherited coefficient and cut dependency. It recomputes each fit's charge and signed column loads using integer arithmetic, and checks its reported unused capacities. Numeric prices are predictive data only.

* **d3** starts from the [R13 repricing study](R13-prices.md). We use its opening fit and first three independently repriced prefixes. For those prefixes, the target payment is the original incoming slate. The fresh fit must preserve its positive support. The original `d3-tail` history starts at prefix four, followed by two growth rounds. The next R14 refit continues from that final proof.
* **d4** starts from the four-round R13 long fit, continuing from the same block partition in R14. Both d3 and d4 have a two-round R14 continuation followed by the longer continuation. A new transaction can reprice its starting slate. The incoming payments must agree with the prior endpoint. We retain all prior use, replace the prices at the same step and never count this as an extra growth prediction.
* **d1** uses the R13 projection path and the R14 contact treatment on the same initial bank. The R14 control reproduces the R13 projection history byte for byte. It appears as a replay in the ledger and contributes no duplicate observations. The two-round treatment reached its resource limit. Only its separately completed one-round rerun enters the ledger. Neither partial files nor extrapolation supply its missing second round.

Every fit withholds **the whole test dataset** including all siblings, previous releases and alternative operations. The primary `r13_only` protocol trains on R13 growth in the other datasets, then tests R14. The retrospective `pooled` protocol also trains on R14 transitions from other datasets. No post-decision label can affect feature computation or the score of any held sibling. The [tests](benchmark-r14-forecast.test.sh) alter a future support and its payment together, then compare every earlier score hash for the held dataset.

## Which rows count?

A candidate is an existing normalized inequality. Identical right-hand sides and signed coefficients after dividing by each row's divisor are one candidate. Adding a primitive before the existing cuts cannot give a cut a fresh identity. A paid cut marks every primitive input as used. The history includes the original incoming payments and every observed fit.

* A **first** payment requires zero direct mass and zero use as an ingredient in every observed slate through the decision, across all aliases.
* A **return** requires a prior direct payment and zero direct mass now. A direct payment that follows only indirect use gets its own count. Rows already paying now and rows paid on arrival are also counted separately.
* The `first_unused_support` audit further excludes any candidate whose set of nonzero columns has been used before, even with other coefficients. For rows in the opening bank, earlier history may be unavailable. The stricter `first_seen_birth` audit restricts to inequalities that first appeared after observation began. Both audits evaluate the same first-payment model without retraining it.
* A **new support** is the set of nonzero columns of a newly paid inequality, absent from the entire earlier catalogue. We rank all known site and private occurrence columns. A support counts once if any selected column touches it. This measures where a generator might look. It does not show that the generator would discover the inequality or even know which other columns to include.

The [coverage table](../docs/atg/origins/forecast-r14-coverage.tsv) gives one row per transition. `step` labels the decision, so step 6 scores payments at step 7. The [frame ledger](../docs/atg/origins/forecast-r14-frames.tsv) retains all observations, including repricing at the same step. A first payment on a row introduced at step 6 is delayed by one batch if it happens at step 7.

## Models and evaluation

The fixed row ranking uses the previous distinct step's payment, then the current signed margin $(b-a^\top x)/d$, then width $\sum_j |a_j|/d$, all descending. Here $d$ is the row divisor. Prior payment is identically zero for first candidates. The column version uses prior absolute paid load, current price and degree. Fixed controls include prior mass, margin, degree, change in margin, cancellation of opposing changes, and untrained spectral components.

The [feature builder](benchmark-r14-forecast-features.hpp) uses up to four full price vectors in the same site and occurrence coordinates. New rows can be projected onto past prices using today's coefficients. This backcast does not create historical payments. Missing older price vectors repeat the earliest known one.

| Scorer | Additional information |
|---|---|
| Local fit | Row size, type, degree, alias and dependency counts, latest margin, tightness, spare capacity, previous mass |
| Temporal fit | Earlier use, age, prior slack, movement and cancellation, averages over adjacent rows |
| Residual fit | Spectrum of eight response channels after projection off structural, price and movement controls |
| Walk fit | A second spectrum after averaging responses over a row–column–row walk, including cut ingredient links |

The eight channels are four signed margins and separate positive and negative sums of coordinate movements on the two most recent differences, transformed by inverse hyperbolic sine. We reuse the [small Gram decomposition](benchmark-r13-forecast-features.hpp) with explicit nuisance controls. The sign-independent summaries use leading amplitude, remaining amplitude after the first two modes, leverage and retained energy fraction. Column models pool incident row features and add coordinate type, degree, price, unused capacity, prior absolute load and price movement.

The [scorer](benchmark-r14-forecast.cpp) fits a separate class-balanced ridge regression for each target with penalty 0.01 and responses ±1. Covariates are centered and scaled over the available bank at the decision, clipping standard scores to ±6. Training and reporting weight informative datasets equally, then arms and transitions within each dataset. One-class outcomes remain in the coverage counts. ROC AUC gives ties half credit and stepwise average precision groups tied scores. Shortlist expectations sample uniformly within the score bin crossing the cutoff, using exact sampling without replacement for distinct support reach. Scores round to the nearest 10⁻⁷. `outside_direct50` counts expected hits entirely outside the direct ranking's first 50 places including its full tie boundary.

The [segment breakdown](../docs/atg/origins/forecast-r14-segments.tsv) separates the first two R14 growth steps per dataset (`base`) from the next four (`more`). After studying the first two we froze two exploratory policies before scoring the later steps. The first takes 40 direct nominations and adds the top 10 remaining from another model. The second diversifies column nominations by ranking the best column from every structural block before the second-best from any block, breaking ties across blocks by global score. Each unassigned site forms its own block. Both use stable input order to break score ties. Use `ordered_direct` for like-for-like comparison.

Only d3 and d4 supply events. In particular, holding out d3 leaves just the three informative d4 transitions from R13 to train the first-payment model. Holding out d4 leaves six from d3. The four later batches are correlated forward tests on the same growth paths. The pooled control is retrospective and includes other datasets' later labels. It never uses the held dataset for fitting.

## Sensitivity to the solver's starting basis

The [incremental pricing comparison](R14-incremental.md) provides a useful diagnostic. Two fits had **identical catalogues, prices, residuals and payments through the decision**, and the same second enlarged bank. The numerical basis differed. The [intersection audit](benchmark-r14-forecast-intersection.cpp) checks these conditions on both paths and recomputes the original R13-only rankings, requiring identical score hashes. It then scores the unchanged rankings against payments seen on both paths. These are exploratory labels, with only two realizations per dataset.

| Dataset and target | Paid rebuilding | Paid reusing | Both / either | Direct hits at 50 on both | Residual hits | Walk hits |
|---|---:|---:|---:|---:|---:|---:|
| d3 first | 38 | 43 | 23 / 58 | 2 | 2 | 2 |
| d4 first | 27 | 32 | 15 / 44 | 0 | 0 | 0 |
| d3 return | 35 | 31 | 17 / 49 | 8 | 2 | 5 |
| d4 return | 11 | 12 | 7 / 16 | 6 | 4 | 3 |

Across all normalized payments, the [overlap](../docs/atg/origins/forecast-r14-overlap.tsv) is 487/579 on d3 and 333/390 on d4. The incremental pricing report counts direct use through frames 0 and 1 of this call only, yielding first-payment overlaps of 31/92 and 17/49. Here prior R13 payments, aliases and use in cuts also disqualify a candidate. Fewer than two in five of the resulting first payments agree. Even on that smaller stable subset, the [walk's ranking](../docs/atg/origins/forecast-r14-comparison.tsv) raises first-payment AUC from 0.893 to 0.922 on d3 and 0.941 to 0.953 on d4 without adding a single expected top-50 hit. Agreement in two checked slates gives a repeatability test. Necessity would require a separate bound after forbidding the row and its aliases.

## Four later decisions with basis reuse

The [follow-up histories](../docs/atg/origins/forecast-r14-extras.tsv) continue the two ordinary paths for two additional rounds each with basis reuse enabled. The [four extra decisions](../docs/atg/origins/forecast-r14-tail-coverage.tsv) contain 88 first payments. We retained the original R13-only training protocol and reproduced all 1,768 of its earlier score hashes. Both the stage of growth and solver initialization changed. This experiment cannot separate their effects.

| First payment | AUC | Hits at 50 over four steps | Hits at 200 over four steps | Hits at 50 over all sixteen steps |
|---|---:|---:|---:|---:|
| Direct | 0.928 | 3 | 6 | 18.525 |
| Ordered direct | 0.928 | 3 | 6 | 20 |
| Local fit | 0.940 | 4 | 9 | 19 |
| Temporal fit | 0.935 | 0 | 7 | 15 |
| Residual fit | 0.938 | 0 | 7 | 18 |
| Walk fit | 0.939 | 0 | 2 | 15 |

The [additional rankings](../docs/atg/origins/forecast-r14-tail-scores.tsv) show how similar total hits can hide different predictions. Local's four new hits all occurred on d3. Direct's three came from one step on d4. On both d3 steps residual won on AUC against local yet failed to put a single first payment in the top 50. Over all sixteen steps residual still recovered a larger mean mass fraction (5.06% versus 2.18% direct and 2.44% ordered direct), with the same concentration on d4. For future experiments, keep direct, local and residual rankings distinct and test where their disagreement predicts *loss of bound under withholding*. Preserving known productive rows should remain a separate decision from choosing which new supports to generate.

## Reproduction

The [driver](benchmark-r14-forecast.sh) reads frozen native outputs from the three archives, using a host C++20 compiler and Bash. It checks recorded history hashes, source identity and parent proof links. The [run archive](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/forecast/report/) includes individual transition scores and model score hashes.

The main analysis took 164 seconds on one logical CPU and peaked at 854 MiB RSS, including reconstruction, the full comparison grid and writing scores. The two decompositions consumed 11.3 seconds in total. The 33 recorded frames, excluding the duplicate control, charged 397,326,928 history work units out of 1,134,238,261,008 total native work (0.035%). Timing varied substantially with thermal throttling. All 336 original pilot metrics reproduced after the later batches were appended.

~~~bash
A=$HOME/github/ogi-phylo-results
E=$A/larch3-r14.Gf6cTdtK
T=$(mktemp -d)
# Supply the checked one-round d1 treatment at the frozen driver's input path.
mkdir -p "$T/checked/contact/contacts"
ln -s "$E/growth" "$T/checked/growth"
ln -s "$E/contact/control" "$T/checked/contact/control"
ln -s "$E/contact/one/run" "$T/checked/contact/contacts/run"
publication/benchmark-r14-forecast.sh "$A/larch3-r12.SDetaCcP" \
    "$A/larch3-r13.0nYf7N7K" "$T/checked" "$T/report"
(cd "$T/report" && sha256sum --quiet -c SHA256SUMS)
for name in sources coverage frames summary segments; do
    cmp "$T/report/$name.tsv" "docs/atg/origins/forecast-r14-$name.tsv"
done
awk 'NR==1 || $1=="r13_only"&&$3=="first"&&$7~/^(direct|local_fit|temporal_fit|residual_fit|walk_fit)$/' \
    "$T/report/scores.tsv" | cmp - docs/atg/origins/forecast-r14-detail.tsv
publication/benchmark-r14-forecast-audit.sh "$T/report" "$T/reuse" reuse
for name in overlap comparison; do
    cmp "$T/reuse/$name.tsv" "docs/atg/origins/forecast-r14-$name.tsv"
done
publication/benchmark-r14-forecast-audit.sh "$T/report" "$T/tails" tail
awk 'FNR>1 || NR==1' "$T/reuse/extras.tsv" "$T/tails/extras.tsv" | \
    cmp - docs/atg/origins/forecast-r14-extras.tsv
for name in tail-coverage tail-scores; do
    cmp "$T/tails/$name.tsv" "docs/atg/origins/forecast-r14-$name.tsv"
done
~~~
