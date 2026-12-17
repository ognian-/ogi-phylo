# Adaptive starter and donor comparison

[benchmark-adaptive.sh](benchmark-adaptive.sh) compares verified lower bounds for the same R6 literal trees on d1, d3 and d4. It orchestrates individual native `certify` and `verify` calls. Each instance has one immutable opening portfolio and one frozen recipient and donor. The results distinguish a search with a stored checkpoint from a search with only the recipient proof, and a donor policy from the corresponding no-donor continuation.

## Launch

~~~bash
R6=$HOME/github/ogi-phylo-results/larch3-partitions.6pxRvfIZ
R7=$HOME/github/ogi-phylo-results/larch3-banks.eLMNkfgH
L=/path/to/larch3
publication/benchmark-adaptive.sh --binary "$L" --r6 "$R6" \
   --out /path/to/unused-directory --cases d1,d3,d4 --cpus 0,2,4 \
   --work 30000000000 --seconds 1200 \
   --probe-work 8000000000 --probe-seconds 1200 \
   --resume-work 32000000000 --resume-seconds 1200 \
   --states full,proof --batches none,32,128,512,adaptive
~~~

Use available logical CPUs. Omitting `--cpus` leaves process placement to the OS. By default the worker count is the size of the CPU list or one. `--jobs` limits simultaneous native calls. The harness rotates order across cases and writes `order.tsv` before invoking any solver. `--order 1` reverses the rotation. Workers may overlap, with barriers between opening, probe and final phases. Native processes have `PATH=/nonexistent`.

For a matched continuation from the original R7 openings, use a fresh output directory and add `--reuse "$R7/banks"`. This mode requires the pinned R7 opening digest register and original work and time allowances. It copies only each requested start's source, proof, checkpoint, producer report and cost row. The harness validates the copies against the pinned hashes, rechecks every proof with the current verifier, and charges R7 producer work and time. The selection never consults R7 continuation results. Imported CPU time is the archived total for user and system time combined. Native options for fresh search apply to the new stages only.

Use `--probe-work 0` to omit all three probes, the default. To run a smaller menu, use `--states full --batches none,adaptive`. Use `--no-baseline` to skip the expensive cold control on a partial run. `--help` lists the exact options and defaults.

## Selection and evidence

1. Cold openings use `--starter classic|early|challenger` independently, each with cap W. The source bytes come from the R6 `before/<case>-0/source.pb` files. The same pinned identities and historical targets as [the R7 harness](benchmark-banks.md) apply. The integer targets are only for reporting.
2. With positive P, each opening gets one `--resume` probe of cap P from its own full directory without a donor. The numerator is the verified probe endpoint minus the verified opening. With P zero it is the verified opening minus the reported checked starter bound. The denominator is all actual producer work for this start through the probe, including intake. Independent and internal verification meters stay separate.
3. Pick the largest verified endpoint, then the largest gain per cumulative producer work, then the largest last packing fraction. Missing packing denominators score zero. Cross-products use decimal integer arithmetic. Final ties use classic, early, challenger regardless of scheduling. Choose the runner-up preferring a different proof digest. A changed digest does not guarantee any new usable support. Prefer the latest probe directory for further work even if its integer bound tied its opening. Store the first highest-scoring proof owner separately, in opening order followed by probe order.
4. Save `signals.tsv` and `selection.tsv`, including rates, aliases and proof owners, before executing any final arm. All final portfolio calls share the winner's source and proof bytes and cap R. `full` offers the complete directory including an available checkpoint. `proof` offers a separate directory containing only `source.pb` and `proof.txt`. Inspect `restored` and the supplied state hash before claiming an effect of restoration. A missing or skipped checkpoint can leave both conditions effectively proof-only.
5. The `none` calls omit donor flags. Each other call supplies `--donor DIR --donor-batch SIZE`, where the donor directory contains only the runner-up's proof. The recipient must pay for its own search and certificate. Donor bounds, fractional prices, producer state and intermediate refit diagnostics do not establish an improved proof.
6. Each producer output, including the control and imported starts, goes through cold `verify` with only a literal and a proof. The harness checks producer and verifier scores, parent and receipt digests, exact observation and reference identities, the fixed tree score, work ceilings, proof monotonicity and the stored file hashes. Failed or rejected discovery aborts. Limited discovery with a replayable certificate remains eligible. Donor status is tracked separately. A rejected or unused donor can leave a valid independent continuation.

## Costs and comparisons

With the default control the same current executable runs once from the source with `--starter early`, a work cap of **3(W + P) + R** and the corresponding sum of producer time limits. It uses no prior proof or checkpoint. Its single native starter allocation follows native defaults, even when `--starter-work` or `--starter-seconds` changes the portfolio openings. `--baseline "$R6/final"` substitutes an older automatic executable without passing a starter flag. `--baseline-work` and `--baseline-seconds` may reduce the control ceilings. Treat reduced controls as partial comparisons. Native exhaustion and time limits may also change actual work.

- `results.tsv` contains a row per final arm. Every portfolio row includes all three starts and their probes exactly once, plus its own continuation. Positive `vs_none`, `vs_proof` and `vs_baseline` differences favor the row over the matched no-donor policy, the proof-only parent at the same batch, and the cold single starter respectively. Missing comparison arms give a dash. The reported proof owner for each policy is the first integer maximum on its own paid history.
- `comparison.tsv` contains one line per case. `all_candidate_work` includes shared starts and probes once plus all candidate continuations. `new_work_incl_baseline` counts fresh producer work including the baseline, excluding imported work. The best candidate across final arms is a retrospective maximum. It costs the entire candidate experiment to search this menu. Replay a reported owner at `<case>/<owner>/run`.
- `stages.tsv` and `discovery.tsv` expose every endpoint and the donor metrics, including attempts, refits, paid rows, first-refit work and reported intermediate bounds. Donor and refit counters can overlap, and are already included in producer work. No cost column assumes a nominal batch was fully consumed.
- `reports.jsonl` retains both native reports and binary digests. Commands, raw reports, timing and hash lists remain under each arm. `limits.tsv` records requested caps, including whether the single-start control is partial. Check `outputs.sha256` and the referenced phase manifests for archived runs. Keep executable and harness files fixed for the duration.

## Isolated tests

~~~bash
publication/benchmark-adaptive.test.sh
publication/benchmark-adaptive.test.sh --r6 "$R6" --reuse "$R7/banks"
~~~

The first exercises exact rates, prices, alias handling and retained proof ties. The second runs a temporary deterministic shell fixture on pinned inputs, including a copied R7 d4 import. It checks scheduling, all requested batch sizes, state removal, caps, owner retention, charging, and rejection of changed proofs and bad discovery. Its verifier is deliberately a stand-in. No fixture output is evidence of a phylogenetic bound.
