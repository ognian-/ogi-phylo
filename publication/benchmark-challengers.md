# Early integral challengers on fresh d7 and d10 certificates

[benchmark-challengers.sh](benchmark-challengers.sh) measures whether a compact search for an integral assignment helps the pricing loop prove a stronger bound at equal producer budgets. Each arm starts from a copy of the same R5 tree at `cold/fresh-<case>/run/witness.pb`. The driver pins the R5 source digest, observation and reference identities and the tree score. Only this tree enters the cold producer. There are no donor, checkpoint or prior certificate inputs.

| Arm | Extra native flags | Question |
|---|---|---|
| `plain` | none | How far does ordinary pricing get? |
| `fractional` | `--guards` | What does guard generation add from fractional solutions? |
| `early` | `--early-challenger` | Can an early exclusion proof or a surviving integral point improve on fractional guards? |

Every call uses `--branch-percent 0` to disable the final branch search. The early flag enables guards and permits a single compact probe when a completed fit is within a quarter unit of the current integer floor. The probe may spend up to one quarter of remaining unreserved work and time, capped at 24 billion work units and 127 nodes. A survivor must satisfy the full current row bank before it can guide another round. It need not correspond to a feasible phylogeny.

## Run

~~~bash
R5=$HOME/github/ogi-phylo-results/larch3-reconstruction.NDxMK0g2
L=/path/to/larch3
publication/benchmark-challengers.sh --binary "$L" --r5 "$R5" \
  --out /path/to/unused-directory --cases d7,d10 --arms plain,fractional,early \
  --cpus 0,2 --work 96000000000 --seconds 3600 \
  --verify-work 120000000000 --memory-mib 4096
~~~

Choose available logical CPUs. The driver starts one worker per requested CPU and rotates the arm order across cases. Omit `--cpus` for serial execution with OS placement. Memory limits apply per process. Producer caps include the automatic starter. Supply `--starter-work N` to cap the starter identically in all arms. The independent replay receives its own `--seconds` and `--verify-work` allowance. Keep the executable and driver fixed until all hash checks finish.

The harness uses Bash, standard Unix tools and optionally Linux `taskset`. Every native process runs with `PATH=/nonexistent`. After each producer finishes, the driver copies only `source.pb` and `proof.txt` into a clean replay directory, calls native `verify` and checks the interval, proof digest, source, identities and accounting. A failed discovery or replay aborts aggregation. A verified endpoint below the historical target stays in the results.

## Read the comparison

- `plan.tsv` contains the pinned historical targets and R5 owners. Global targets are **4247** on d7 and **628** on d10 in this register. Compare against any subsequent stronger verified owner as well. A win over a matched control measures cold reconstruction progress. Only a strictly stronger checked bound advances the frontier.
- `comparison.tsv` gives the replayed lower bounds and signed early-minus-control differences. A positive value favors early search. Deltas require both arms and a common starter across all requested arms. `matched=1` requires equal literal source, starter policy, allowances, charged starter work, starter floor, block count, intrinsic value and retained premise digest. The digest covers structural and other fixed premise records, including stage charges after excluding elapsed time. It omits the changing proof header, hybrid rows and weighted row, site and dual records. This is a check of observable starter equivalence. Hidden solver state is outside its scope.
- `results.tsv` retains actual work, peak bytes, times, replay costs, passes and diagnostics. Inspect `early_attempted`, `early_limited` and `early_proved` before interpreting a tie. A probe may never trigger. `early_work` and `early_ns` measure the compact probe. These costs already enter the producer totals. `early_repairs` and `early_violations` describe omitted rows. `early_added` counts guard rows from the extra round.
- `early_point_work` records cumulative discovery work through a full-bank survivor. The usual `survivors` counter is separate. `early_gain_work` marks the first saved candidate above `early_target` after the probe. Add `certify_work` for work from cold entry. The associated nanosecond counters start after graph and receipt intake, at the beginning of autonomous widening. Work counters include that intake. The summary uses a dash for absent events and only shows `supported_gain_work` when the final replayed lower bound covers the reported gain. The intermediate timestamp remains a producer observation. A later gain can also arise through ordinary pricing.
- Per-arm commands, reports, timings, proofs and `result.tsv` are under `<case>/<arm>/`. Run `sha256sum --quiet -c pins.sha256` while the recorded paths are available. For a retrospective best across the menu, charge every attempted arm and report replay costs separately.

## Driver checks

~~~bash
publication/benchmark-challengers.test.sh --r5 "$R5"
~~~

The shell fixture checks arm flags, isolated replay, signed differences, suppression of comparisons after starter drift, unsupported gains and rejection of a replay mismatch. Its synthetic scores serve only to test the driver.
