# R11 · Predicting payment changes in a frozen row bank

[The driver](benchmark-activation.sh) compares five native interventions under the [R10 limits](benchmark-temporal.md). [The scorer](benchmark-activation.awk) tests whether the violation history helps forecast which existing rows will acquire positive payments and which intervention will increase the checked lower bound per unit of work. The experiment is optional. Only proof replay establishes a lower bound.

## Compare one decision per parent

Each producer gets `--activation ARM --branch-percent 0`. The activation mode supplies ordinary guards and observation logging. The first completed fit within one quarter unit of the current ceiling, including the checked modular bonus, creates the comparison point. Every arm records the history available then. The integer action gets a bounded private search. There is no final branch search.

| Arm | Intervention at the trigger |
|---|---|
| `none` | Continue ordinary guards |
| `same` | Refit the unchanged bank |
| `frozen` | Insert a guard batch while preserving old payments |
| `refit` | Insert guards and let the solver reprice the bank |
| `integer` | Search for a full-bank integer assignment to direct guard pricing |

A surviving assignment satisfies a relaxation. The [native tracker](../src/topology_certify_activation.hpp) keeps up to four distinct assignments checked against their banks and four distinct rounding hints. A rounded hint need not be feasible. An assignment that passed a previous bank can violate a later extension. No post-trigger assignment enters the prediction.

For each old unpaid row and stored assignment, the native tracker computes the positive shortfall divided by the row divisor. The direct ranking sums these shortfalls. The residual ranking projects out the intercept, support size, fractional slack and row age. It estimates the leading mode from the small assignment Gram matrix, orients it by the sum of its components and retains positive row scores. Each ranking nominates up to 64 rows. Equal scores retain ordinal order. When there are at most 64 unpaid rows the selections necessarily coincide. A zero energy share gives no evidence about the relative value of spectral ranking.

The evaluation uses the next completed payment slate associated with the action. The control waits for the next ordinary fit. Other arms can supply an immediate fit. The scorer records the count and total weight of old unpaid rows that became paid. New rows are excluded even when their insertion shifted a cut ordinal. `evaluated=false` means the outcome is unavailable and is omitted from label comparisons. A completed evaluation with no activation contributes a measured zero. Examine `intervention_complete` separately. An attempted action can run out of work while the earlier receipt still passes independent replay.

## Reproduce the two campaigns

Use fresh output directories and one unchanged native producer. The short panel takes R10's original list of absolute paths. For a relocated archive, prepare a TSV with the same names, dataset IDs and local absolute paths to the same parent bytes. Compare the source, proof and state digests with R10's roster. Omit the CPU arguments for sequential execution.

~~~bash
R=$HOME/github/ogi-phylo-results
R5=$R/larch3-reconstruction.NDxMK0g2
R7=$R/larch3-banks.eLMNkfgH
R10=$R/larch3-temporal.EpAFvvTL
L=/path/to/larch3
D=$(mktemp -d)
publication/benchmark-activation.sh --binary "$L" --out "$D/main" \
    --r5 "$R5" --r7 "$R7" --cpus 0,2,4,6
publication/benchmark-activation.sh --binary "$L" --out "$D/panel" \
    --parents "$R10/parents.tsv" --inputs base1,rows1,base3,rows3,base4,base10,chain10 \
    --late-work 16000000000 --cpus 12,9
publication/benchmark-activation.sh --score "$D/scored" "$D/main" "$D/panel"
sha256sum --quiet -c "$D"/{main,panel}/pins.sha256
(cd "$D/scored" && sha256sum --quiet -c outputs.sha256)
~~~

The main panel runs `cold7,cold10,control7,control7b` with 96 billion production units each. Cold runs allow 2.4 billion for the starter. The shorter panel allows 16 billion per continuation. The defaults are 3,600 seconds, 4,096 MiB and 120 billion verification units per producer, with a separate verifier under the same time, memory and verification caps. Each CPU gets a worker. Assignment rotates the arm order. The driver accepts smaller trial menus for diagnostics. Scoring requires all five actions and distinct parent names.

Before launching producers, the driver pins the executable, scripts, reference register, parent inputs, caps and order. The native producer runs with `PATH=/nonexistent`. A separate verifier reads a copy of only `source.pb` and `proof.txt`. The driver checks the observation and reference identities, UA, tree cost, interval, proof and source hashes, parent proof, process status and work totals. Standalone replay of resumed parents is shared by their arms. Its charge is in `NAME/seed/checked.json` and is outside per-arm totals.

## Frozen scoring procedure

The scorer checks the pinned manifests, the producer build, every trial row and the verifier reports. It requires a common source, parent proof and state, cap, starter settings, starter lower bound and upper bound. It compares all available frame fields through the trigger except work timestamps and the trigger action. Timing differences in serialized receipt metadata can shift the work counters. The scorer also compares the trigger dimensions, payment and assignment fingerprint, violation statistics and ranking summaries. The 64-bit fingerprint is checked as text and serves only as an experimental identity check.

A parent enters the matched panel only if all arms reached the trigger, froze a valid preview, matched on that history and, for resumed runs, restored their banks. See `coverage.tsv` for all exclusions. No intervention result enters a feature. Failed or incomplete interventions stay in the verified endpoint comparison when the common trigger is valid. Without two matched datasets the scorer produces coverage and paired rankings only.

Let $B$ denote the common discovery candidate at the trigger, $L_a$ the independently verified final lower bound and $W_a$ all production work charged to arm $a$, including intake and pretrigger work. Define

$$
r_a=10^9(L_a-B)/W_a,\qquad y_a=r_a-r_{\mathrm{none}}.
$$

The candidate $B$ is a common reference for this diagnostic. Only the replayed endpoints enter record comparisons. Read the raw integer difference $L_a-L_{\mathrm{none}}$ alongside the rate. A rate advantage can come entirely from spending less work at an equal endpoint.

Each held-out fold removes every parent with the same dataset ID, including cold starts, later checkpoints and alternate banks. For a training parent $j$ in dataset $g$ with $n_g$ eligible siblings including itself, its weight for test parent $i$ is

$$
w_{ij}=\exp(-\lVert x_i-x_j\rVert_1/2)/n_g.
$$

The predictor takes the weighted mean of each action's training targets, divided by the sum of weights. The count and mass models learn per-dormant-row rates and rescale to the test bank. For those models, training counts are per action and include only observed labels with positive dormant counts. No estimate is reported for an unsupported action. The three models use the same training folds.

| Model | Frozen predictors |
|---|---|
| `train_best` | Equal total weight per training dataset, with no similarity adjustment |
| `direct` | Ceiling distance, restored and full-point flags, missing prior, exact charge movement, paid and binding turnover, previous repair cost and count, current and prior point age, stale rounds, paid and binding fractions, historical assignment counts, violation fractions and direct mean |
| `residual` | All direct predictors plus residual mean, leading energy share and fractional disagreement of the two top-k sets |

The feature scales are fixed. Charge movement is clipped to one unit in either direction. Turnover divides additions plus removals by pooled old and new counts. Repair work divides by the production cap. Assignment counts, repair count, ages and stale rounds saturate at four. Both nonnegative means use $x/(1+x)$ after undoing the millionths scale. The predictors use no dataset name, case score target, future work or post-trigger outcomes. The action with largest predicted $y_a$ wins. Ties follow the table order above.

## Read the results

- `coverage.tsv` reports triggered, frozen, evaluated and completed counts and all arm charges. `arms.tsv` preserves every individual measurement. The work fields for features, activation, intervention and guards overlap production work. Internal verification and independent replay have separate columns. Charge all attempted arms for a retrospective search, plus shared seed checks and historical prefix costs where relevant.
- `features.tsv` contains the exact held-out feature inputs. `outcomes.tsv` lists the matched targets and observed work. `predictions.tsv` contains held-out rate, count and mass predictions. `accuracy.tsv` reports mean absolute error, first averaged over supported predictions within each dataset and then across datasets.
- `ranking.tsv` records paired top-k counts and captured mass. `paired.tsv` averages residual minus direct within each dataset and then across datasets, by action. Positive values favor the residual ranking. Compare against the overlap and energy in `arms.tsv`. An all-tied shortlist cannot discriminate between ranking methods.
- `decisions.tsv` gives one selection per parent and policy. `summary.tsv` weights each dataset equally, averaging its parents first. Regret is the gap in rate from the best observed action on that parent. `hindsight` selects the strongest single fixed action on the full matched panel. `oracle` changes the action after seeing each parent's outcomes. Both are retrospective references. Compare held-out choices with `train_best` and the fixed arms, including `refit`. The cost columns sum the chosen arms across matched parents and exclude evaluation of alternative actions.

Run `publication/benchmark-activation.test.sh` to exercise the driver and scorer with synthetic reports. It checks held-out grouping, censoring, a missing trigger, one-bit fingerprint drift, charge consistency and replay mismatches. Fixture outcomes do not enter the proof register. The small number of independent datasets makes this a diagnostic comparison.
