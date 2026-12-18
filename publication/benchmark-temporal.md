# When does an early probe earn its cost?

[benchmark-temporal.sh](benchmark-temporal.sh) compares six native pricing policies on identical cold trees or saved certificates. Every arm records the sequence of completed fits. The primary outcome is the independently verified lower bound at a fixed producer budget. For a late start also measure its increase above the checked parent.

| Arm | Native flags | Intervention |
|---|---|---|
| `plain` | `--probe observe` | Ordinary growth |
| `guards` | `--probe observe --guards` | Fractional guards |
| `refit` | `--probe refit` | Fractional guards with one immediate refit at the trigger |
| `early` | `--probe observe --early-challenger` | Fractional guards plus an early compact integer probe |
| `deferred` | `--probe deferred` | Ordinary growth until a full-bank point activates guards, with an integer probe at the trigger |
| `temporal` | `--probe temporal` | Choose using charge movement, paid rows, binding columns, repair history and point age |

All arms use `--branch-percent 0` so there is no final branch search. The trigger checks whether the fit including its modular bonus is within a quarter unit of the current integer ceiling. The [native scheduler](../src/topology_certify_temporal.hpp) decides how to respond. Sampling and extra fits consume the same producer budget as ordinary pricing.

## Run the matched comparison

~~~bash
R5=$HOME/github/ogi-phylo-results/larch3-reconstruction.NDxMK0g2
R7=$HOME/github/ogi-phylo-results/larch3-banks.eLMNkfgH
L=/path/to/larch3
publication/benchmark-temporal.sh --binary "$L" --r5 "$R5" --r7 "$R7" \
  --out /path/to/unused-directory --inputs cold7,cold10,control7,control7b \
  --arms plain,guards,refit,early,deferred,temporal --cpus 0,2 \
  --work 96000000000 --late-work 96000000000 --starter-work 2400000000 \
  --seconds 3600 --verify-work 120000000000 --memory-mib 4096
~~~

Select any subset of arms or inputs. `cold1` through `cold10` use the R5 literal at `cold/fresh-dN/run/witness.pb`. They share the cold work and starter caps. The R7 d7 inputs `control7` and `control7b` start from the same 4,245 proof with different row banks. Each resumed call gets the late work allowance. Supply the archive options used by the selected names. All displayed budgets are defaults and apply per call. Choose available logical CPUs for one worker per entry, or omit `--cpus` for one unpinned worker. The driver rotates the arm order across inputs.

## Add named parents

Supply a tab-separated file with three columns, an optional header, unique names, cases d1 through d10 and absolute paths to native certificate directories. The two d10 parents here share the 613 receipt and have different discovery states.

~~~bash
printf 'name\tcase\tpath\n' > parents.tsv
printf 'deep10\td10\t%s\n' "$R7/deeper/s2/run" >> parents.tsv
printf 'repeat10\td10\t%s\n' "$R7/repeat/s1/run" >> parents.tsv
publication/benchmark-temporal.sh --binary "$L" --parents parents.tsv \
  --inputs deep10,repeat10 --arms plain,refit,temporal \
  --out /path/to/another-unused-directory --late-work 32000000000
~~~

Custom names can be mixed with built-in names. The driver copies `source.pb`, `proof.txt` and `discovery.bin`, pins their digests and verifies the parent before launching the arms. It checks case identity using [the historical register](../docs/atg/horizons_intervals.tsv) for the observation and reference hashes and UA. The parent replay fixes its lower and upper endpoints. For a controlled comparison of alternative states, check `roster.tsv` for equal source and proof hashes and distinct state hashes, then check `restored` in the results. Different state bytes alone do not establish that the solver used a different row bank.

## Audit and interpret

- `limits.tsv`, `roster.tsv` and `order.tsv` are written before any producer starts. Keep referenced inputs, executable and driver fixed. Check `sha256sum --quiet -c pins.sha256` while the recorded paths are available.
- Native commands run with `PATH=/nonexistent`. A separate verifier reads only a copied literal and proof. The driver checks identities, endpoints, gap, closure, work, proof hashes and parent linkage. A resumed result must retain its parent upper and at least its checked lower. Failures abort aggregation. Verified misses remain in the comparison.
- `results.tsv` contains one row per input and arm. `work` already includes `certify_work` and `improvement_work`. Separate internal verification and independent replay charges appear as `verify_work` and `replay_work`. The cost of the archived prefix remains outside the continuation allowance. Use the prefix cost as well for an end-to-end comparison. Charge all arms if selecting the best retrospectively.
- Each `<name>/<arm>/` contains raw reports, commands, `discovery.json` and `temporal.json`. Read `frames` in array order. A pass can have multiple records after an immediate intervention. The frame's features precede its action. `action_work` and `action_lower` summarize the result of the one-off action when present. Exclude these outcome fields from predictors. `feature_work` and `refit_work` are already charged. Check `count` and `dropped` for incomplete histories.
- Align trajectories by cumulative work, adding `certify_work` to discovery work for a cold-entry comparison. At each cutoff use only completed observations at or before it. Frame lower bounds are provisional. Only independent replay establishes a certificate. Keep all related states of a lineage together when splitting training and evaluation. Compare with the strongest simple control selected on training lineages, and report any historical record separately.

## Fixture

~~~bash
publication/benchmark-temporal.test.sh
publication/benchmark-temporal.test.sh --r5 "$R5" --r7 "$R7"
~~~

The first command checks all six arms, distinct states on a common receipt, frame retention, case validation and rejection of altered replay results. The second adds pinned archive inputs. Both use a shell stand-in with synthetic scores.

## Hold out an entire dataset

Use a fresh destination and complete six-arm campaigns with distinct
parent names. Keep the same binary and harness files in place for pin
verification. Run the synthetic regression separately.

~~~sh
publication/benchmark-forecast.sh "$OUT" "$MAIN" "$PANEL"
publication/benchmark-forecast.test.sh
~~~

[The scorer](benchmark-forecast.awk) validates matched starts and identical
initial pre-action state variables. Each arm keeps its actual work
timestamps. The earliest and latest initial stamps appear in
`coverage.tsv`. The only predictor input is the first
frame of the plain arm. It uses no upper endpoint, later action, later
frame or treatment value from a held-out case. Feature construction is
independent of forecast horizon. A fold withholds every parent from
one dataset, including different states sharing a receipt. Reusing the
earlier R9 observations to design the native schedule makes this an
exploratory comparison.

- `frames.tsv` lists the sequence of observations. `horizons.tsv` gives
  the latest observed lower bound at 25%, 50%, 75% and 100% of each
  budget. Each observation costs `certify_work` plus the frame's
  discovery work. Before a completed starter the field is empty. The
  starter is the fallback until a complete fit, then a completed
  candidate is clamped to the verified final interval of progress from
  starter to output. Once the arm finishes, use its replayed endpoint.
  Frame drops are reported. A missing later observation leaves the last
  observed score in place. Earlier cutoffs are censored diagnostics.
- `features.tsv` records the initial variables. Static distance uses the
  remaining distance to the integer ceiling, clipped to [0,1], a
  restoration flag, availability of a full-bank point and missing-fit
  status. The history kernel adds a missing-pair flag, signed charge
  movement clipped to [−1,1], and the symmetric difference in each of
  paid rows and binding columns divided by the sum of their sizes.
  It adds prior repair work divided by the cap, repair count, current
  and previous point ages, and staleness. Counts and ages saturate at
  four, scaled to [0,1]. Zero-size sets give zero turnover.
  Unobserved prior costs and ages start at zero. Binding includes
  untouched, zero-capacity occurrence columns, which can dilute churn.
- `coverage.tsv` lists exclusions separately for each horizon. A first
  frame arriving too late for one cutoff is available at later ones.
  At least two datasets are needed for prediction. `predictions.tsv`
  records choices and realized differences for eligible parents.
  For each candidate action `guards` or `early` the target is its score
  minus `plain` at the same horizon. Give each training input weight
  `exp(−squared distance/2)` divided by the count of eligible parents in
  its dataset. Divide the weighted target sum by one plus the weight
  sum, shrinking toward zero. Select the greatest predicted gain with
  zero for `plain`. Break ties in the order plain, guards, early.
- `train_best` is the strongest constant action on the other datasets
  with equal dataset weights. `hindsight` chooses one constant using
  the evaluation data. `oracle` takes the best of those three actions
  independently per parent. Regret is this best score minus the
  selected score, so it can be negative for a diagnostic schedule.
  `means.tsv` reports within-dataset means. `summary.tsv` averages
  those means with equal dataset weights. Counts refer to individual
  eligible parents. An informative parent has unequal scores for the
  three actions. The final three columns count their selections.

The models choose once at entry. The native `temporal` arm can make
another decision after each fit. Only final independently replayed
endpoints are certificates. These shell tools belong to the research
checkout and are excluded from the standalone native export.
