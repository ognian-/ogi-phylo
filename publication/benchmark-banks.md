# Paired certification with a shared opening portfolio

[benchmark-banks.sh](benchmark-banks.sh) tests whether importing proposed supports helps after three bounded proof starts. The comparison uses the [R6 checked literals](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/portfolio.tsv) at `before/d1-0/source.pb`, `before/d3-0/source.pb` and `before/d4-0/source.pb`. The harness pins their SHA-256 values, the named observations, the fixed reference and the [historical intervals](../docs/atg/horizons_intervals.tsv). Each solver starts with a new copy of the input tree alone. Historical endpoint values are comparison targets.

## Run

```bash
R6=$HOME/github/ogi-phylo-results/larch3-partitions.6pxRvfIZ
L=/path/to/larch3
publication/benchmark-banks.sh --binary "$L" --r6 "$R6" --baseline "$R6/final" \
    --out /path/to/unused-directory --cases d1,d3,d4 --cpus 0,2,4 \
    --work 24000000000 --seconds 1200 --resume-work 48000000000 --resume-seconds 1200
```

Use CPU numbers available on the host. Omitting `--cpus` leaves placement to the OS. By default the script runs one worker per requested CPU or one unpinned worker. `--jobs N` controls the worker count. Each static worker handles its assigned calls in order, waiting for independent verification after each production call. The complete task order is recorded in `order.tsv`. Starter order rotates between cases. The order of the two comparison arms alternates. Repeating the campaign with `--order 1` reverses these choices. Parallel workers can overlap, so the recorded order describes assignments within each worker.

Use `--help` for the defaults. The initial limits apply separately to each opening. `--starter-work` and `--starter-seconds` set optional internal allowances for candidate openings. `--targeted`, `--branch-bank`, `--branch-percent` and `--attribute` apply to all candidate calls. Exchange requires a branch percentage below 100. Attribution is a separate diagnostic experiment with one frozen-price round. It cannot be combined with a positive branch percentage or an explicit branch policy. The optional old executable uses its own defaults under the same outer caps.

## Selection before exchange

1. Run `classic`, `early` and `challenger` independently on the same bytes. Verify every output with a separate native process using the candidate binary. Every native invocation has `PATH=/nonexistent`. Any failed verification, regressing certificate, unexpected owner, discovery failure or rejected discovery aborts the comparison.
2. Freeze the complete openings, including proof and optional state digests, in `openings.sha256`. Select a recipient by descending independently checked integer lower bound, then descending last packing ratio, then descending verified gain over the starter per discovery work unit. A missing packing denominator gives zero. Decimal cross-products compare the reported integers exactly. Final ties use the fixed order classic, early, challenger regardless of scheduling. The first highest-scoring proof in that fixed order remains the opening owner even if the price tie-break chooses a different recipient.
3. Choose the highest-ranked other opening whose proof bytes differ from the recipient's. Fall back to the highest-ranked other opening if all proof bytes are identical. `selection.tsv` records both roles, both hashes, their score signals and whether the bytes differ. Different proof hashes do not establish that new usable supports exist.
4. Launch `independent` with `certify --resume RECIPIENT` and `exchange` with the same arguments plus `--donor DONOR`. Both calls start from the same immutable directory with identical caps. The donor provides search proposals from its proof. The recipient must reprice them and produce a separately replayable certificate. The donor score and advisory state cannot grant any increase. The harness verifies parent hashes, the unmodified opening files and the new receipts before publishing a comparison.

The optional baseline starts once with the old executable and continues once from its own opening. It has a smaller total allowance than either portfolio policy. It tests a single trajectory under the same per-call caps. The direct controlled contrast is exchange versus independent.

## Read the evidence

- `comparison.tsv` gives the paired difference, donor counters, R6 and historical scores, and the strongest candidate proof owner across all exploratory calls. A positive `exchange_minus_independent` favors exchange. The separate `best_checked` column is a retrospective maximum. Follow `<case>/<best_owner>/run` to replay it. Check `donor_status` and additions before interpreting a zero effect. A rejected or unused donor can leave a valid independent continuation.
- `results.tsv` retains the strongest checked owner separately for each policy, including opening ties. Each portfolio row charges all three openings plus its own continuation. With caps W and R this gives 3W + R per policy. The old policy receives W + R. The `all_candidate_work` column in the comparison counts the three actual openings once and both continuations. Separate meters record production, internal verification and independent checks. Donor work is already included in production. Time limits or exhaustion can reduce actual spending.
- `stages.tsv` records every raw endpoint, input and proof digests, parent and donor identity, optional state, price signals, discovery status, timing, work and memory. `discovery.tsv` preserves the union of native counters. `reports.jsonl` contains both native JSON reports and binary digests. Commands and raw logs stay in each arm directory.
- `plan.tsv`, `limits.tsv`, `order.tsv`, `pins.sha256` and the per-arm digests support later audit. Keep the executable, scripts, inputs and campaign directories immutable while a run is in progress.

## Small tests

```bash
publication/benchmark-banks.test.sh
publication/benchmark-banks.test.sh --r6 "$R6"
```

The first command exercises JSON object extraction, high-precision ratio comparisons, donor aliases and tie handling. The second uses a deterministic shell fixture on the pinned input files to test both task orders, budget aggregation, separate receipt ownership and rejection of changed proofs or failed discovery. Its temporary records are synthetic and provide no phylogenetic evidence.
