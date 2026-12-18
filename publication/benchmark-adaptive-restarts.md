# R10 comparison of adaptive restarts and uninterrupted pricing

[benchmark-adaptive-restarts.sh](benchmark-adaptive-restarts.sh) compares four ways to spend the same follow-up budget. It uses the parent selection, work accounting and isolated native replay from the [R9 restart experiment](benchmark-restarts.md). Each case has a single fixed tree. The new experiments continue from the exact same proof and discovery file used in R9.

| Case | R7 parent | Parent LB | R9 retained LB | Historical LB | Fixed tree |
|---|---|---:|---:|---:|---:|
| d1 | challenger | 10,996 | 10,996 | 11,015 | 11,870 |
| d3 | challenger | 7,887 | 7,917 | 7,938 | 9,364 |
| d4 | early | 11,003 | 11,025 | 11,044 | 14,227 |

## Run

Select available logical CPUs and a fresh output directory with an existing parent. To reuse both archived baselines, supply the root directories of the [R7](../../ogi-phylo-results/larch3-banks.eLMNkfgH/) and [R9](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/) archives.

```sh
R7=../ogi-phylo-results/larch3-banks.eLMNkfgH
R9=../ogi-phylo-results/larch3-challengers.DbpbLTAU
publication/benchmark-adaptive-restarts.sh \
  --binary "$LARCH3" --r7 "$R7" --r9 "$R9" --out "$OUT" \
  --cases d1,d3,d4 --arms adaptive,rows,control,race --cpus 4,6,8 \
  --work 128000000000 --verify-work 120000000000 \
  --seconds 4800 --memory-mib 4096 \
  --replay-work 120000000000 --replay-seconds 600
```

Omit `--r9` to run every producer with the current binary. This also permits other production budgets. `--cases` and `--arms` accept ordered subsets. `--jobs` defaults to one job per CPU, or a single unpinned worker when no CPU list is supplied. The harness launches the native CLI with `PATH=/nonexistent`.

## Compare the four policies

| Arm | Native resume option | Budget use |
|---|---|---|
| `control` | Ordinary `--resume` | One uninterrupted continuation with full restoration available |
| `rows` | `--restore rows` | One uninterrupted continuation using the validated row bank with numerical state reset |
| `race` | `--restart-race` | Four short pilots and continuation from the winner, as in R9 |
| `adaptive` | `--adaptive-restart` | A longer restored incumbent, a proof-only challenger, at most one extra round, then continuation |

In this harness `rows` has no pilot limit. In the [R9 harness](benchmark-restarts.sh) the same name denotes a two-round diagnostic with one eighth of each allowance. Inspect `restored` before attributing an effect to the row bank.

The [adaptive scheduler](../src/larch3_certificate_portfolio.cpp) offers the restored checkpoint half of production work, verification work and wall time. It offers the proof-only challenger one eighth of each. Both stop after at most two ordinary rounds. The native report records observed packing fractions, cumulative milestone costs and the projected cost and gain of another round. A zero work counter indicates a missing milestone. A packing fraction is available only with a nonzero denominator.

The trailing route can get one extra round from its own pilot output, with one eighth of each allowance, when its projected gain could change the winner within budget and at no greater estimated work than another round on the leader. Equal checked lower bounds favor the restored route. The selected output receives the remaining allowances. All speculative charges, including full allocations for failed stages, count against the same caps. Skipped stages consume no work. The native process checks its private stage proofs. The harness checks the selected route, parent hashes and bounds, allowances, charged work, published proof and separate verification totals. Forecasts and unverified intermediate prices establish no lower bound.

## Audit the baselines

With `--r9` the harness imports only the requested controls and four-policy races. It pins the digest index and [independent replay register](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/verified.tsv), checks the frozen R7 parent and prefix costs against each R9 plan and compares the recorded production, verification, time and memory limits. It checks hashes for the copied reports, source, proof, checkpoint, producer commands and timings. Every selected parent and published endpoint, including each imported endpoint, receives a new `verify` call on an isolated source and proof with the requested binary. This replay is charged separately from production and its internal verifier.

| Archived comparison | R9 source | Producer |
|---|---|---|
| d1 and d4 control | `restarts/CASE/control` | R9 measurement binary |
| d3 control | `confirm-d3/d3/control` | R9 packaged binary |
| d1, d3 and d4 race | `pinned-race/CASE/race` | R9 packaged binary with the corrected basis policy |

These choices reproduce [R9's comparison](CHALLENGERS.md#does-paying-for-the-pilots-help). When evaluating speed across builds, rerun the baselines on the same host and executable.

## Read the output

- `comparison.tsv` shows the endpoint by policy, the recipient and three differences. Positive values favor adaptive restart. `fresh_work` and `archived_work` sum production work across the requested arms. A dash denotes an absent comparison.
- `results.tsv` extends the [R9 columns](benchmark-restarts.md#read-the-results) with `r9_lb`, `vs_r9`, `origin` and `producer_sha256`. `gain` measures improvement over the parent. `vs_r9` and `vs_history` compare against the [register](CHALLENGERS.tsv) and the [historical intervals](../docs/atg/horizons_intervals.tsv). On d4 both R9 comparison arms reached 11,020, five below the retained native record. `prefix_plus_work` includes all three original opening charges once for each path.
- `adaptive.tsv` gives the full, proof, extra and resume stage records, the observed fractions, forecasts, extra decision and selected output. `race.tsv` gives the corresponding R9 policy stages. The stage totals are already included in the per-arm charges.
- `plan.tsv`, `limits.tsv`, `origins.tsv` and `order.tsv` record the comparison inputs. `timing.tsv` marks archived production separately from new verification. `sha256sum -c "$OUT"/{pins,trials,outputs}.sha256` checks the evidence at its recorded paths.

Run `publication/benchmark-adaptive-restarts.test.sh --r7 "$R7" --r9 "$R9"` to exercise archived imports, synthetic continuations, an attempted and a skipped extra pilot, and rejection of changed limits, an incorrect parent and an undercharged result. The fixture uses a verifier stand-in. Its numbers serve only to test the harness.

## Interpret the adaptive estimates

For the restored pilot and the proof-only pilot the native
`restart_race` object reports `startup_work` and `snapshot_pass`.
The former counts discovery intake, restoration, initial fit and initial
snapshot before the ordinary loop. The first interval is
`first_round_work − startup_work`. The next interval, if present, is
`second_round_work − first_round_work`. The forecast adds receipt
intake and startup to the latest completed interval. When the exact
packing charge rises it adds half the positive increase in interval
cost, rounded down. The projected gain uses the latest integer gain
or one point if the floor is flat and the charge is rising.

An extra stage requires a saved pass matching the completed rounds and
an endpoint matching the last milestone. The trailing route must be
able to change the decision within its work and verification shares.
The estimate can be wrong, especially after material row growth.
Consult the per-stage JSON for startup and snapshot values, and
`adaptive.tsv` for the matched pilot and continuation costs.
