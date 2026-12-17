# Research benchmark for an installed Larch3

[benchmark.sh](benchmark.sh) measures a specific executable against the existing result archive. Use the same binary for an entire run. The harness stays in this research checkout. The solver and each independent verifier run with `PATH=/nonexistent`. The harness uses Bash 4.3 or later, awk, GNU core utilities and cmp. It requires no Python runtime, JSON utility or external optimizer.

## Run

Start in the research repository. Supply a new output directory for each command. The first command checks all 42 input selections without running the solver. The second runs the 31 main trials. The third performs the separate 11 checkpoint trials.

```bash
set -e
R="$HOME/github/ogi-phylo-results"
L=/absolute/path/to/installed/bin/larch3
B=$(mktemp -d)
publication/benchmark.sh --results-root "$R" --mode inputs --out "$B/inputs"
publication/benchmark.sh --binary "$L" --results-root "$R" --out "$B/main" \
    --mode all --jobs 3 --seconds 60 --startmat-seconds 240
publication/benchmark.sh --binary "$L" --results-root "$R" --out "$B/prior" \
    --mode checkpoint --jobs 3 --seconds 60 --startmat-seconds 240 --verify-work 120000000000
```

All limits are per trial or process. Each active solver has a 4 GiB default memory allowance. Use `--jobs 1` on smaller machines. The example uses short budgets. Allow more time under contention, particularly for Startmat. Use `--mode fresh --seconds 420` for a longer founder search, or choose individual inputs with `--cases d3,d4,Startmat`. Keep reruns in distinct directories and record why their budgets changed. A short run that fails verification remains incomplete.

## Four distinct questions

| Mode | Inputs and native commands | What passing establishes |
|---|---|---|
| `replay` | 18 source and receipt pairs from the d-series, plus the Startmat v4 source, literal witness and receipt. Run `verify` without any optimization. | All archived intervals, unary ancestor charges, proof versions and observation identities match. |
| `warm` | Start at the d4 source with score 14,229. Run `optimize --refine` with three K32 passes, certify the saved witness against that source, then run `verify --certificate`. | The checked tree reaches 14,227 or better. The new lower bound remains separately identified. |
| `fresh` | Run `solve` on the single recorded founder, with no supplied proof or donor. Independently run `verify --solution`. | The solution verifies for the original observations, retains a tree no worse than the starting score, and does not contradict any historical bound. Frontier attainment is a separate measurement. |
| `checkpoint` | Run `solve --prior` using the historical lower-bound receipt and best tree source. Independently run `verify --solution`. | Both endpoints were retained or improved with access to previous results. This mode is excluded from `all`. |

The historical d-series list is pinned to [the interval register](../docs/atg/horizons_intervals.tsv) and records 1 through 18 of [the release replay manifest](../../ogi-phylo-results/atg-horizons.MyeWrJQf/release/final-replay.tsv). The last nonwinning d10 path challenger is excluded. Cases with different best proof and best tree owners must replay both. Startmat uses the [separate v4 receipt](../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/Startmat/lower/) at 52,783–59,406 with unary ancestor charge one. Its checkpoint solve starts from that literal witness.

[Founder inputs](benchmark-founders.tsv) come from each `source` entry in [suite-v2](../../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/suite-v2/)`CASE/larch/PLAN.json`, with the starting score and actual unary ancestor charge from the corresponding [founder](../../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/founders/)`CASE/INITIAL.json`. The archive spells the Startmat directory `startmat`. The manifest checksums cover both historical JSON files and the precise founder protobuf. Paths relative to the result root allow a byte-identical archive at a new location. These are prepared inputs, including the 59,946 Startmat baseline. The d7 and d8 founder files also served as sources for later lower-bound receipts. A fresh call receives their inputs alone.

The founder selection follows [the earlier d-series trial](../../ogi-phylo-results/atg-d-series.LJznLdHb/search.py). It does not duplicate that optimizer's old scheduling flags. The example passes one native search thread, seed 799403361 and the short solver budget. The native solver can choose a refinement-only search or close the interval before search. Check `metrics.tsv` for the actual path. Checkpoint runs always request refinement. Their default allowance is 360 seconds if `--seconds` is omitted.

## Reading the evidence

* `plan.tsv` records selected source, receipt, witness and prior pins. `pins.sha256` binds the executable and control files. Keep the executable immutable until all jobs and the final checksum pass have returned.
* `results.tsv` contains one row per successful trial. The tree and lower bound can belong to distinct receipts. `upper_UA` is the charge for the actual upper-bound owner when available. `witness_total` and `witness_UA` describe the materialized tree, even if an earlier receipt owns a better upper bound.
* `gates.tsv` merges only historical replay rows from the same case. Positive lower differences and negative upper differences indicate improvements. `FRESH_BOTH`, `FRESH_TREE`, `FRESH_LOWER` and `FRESH_NEITHER` identify which historical endpoints were reached. Add `--require-frontier` to require both in every selected fresh trial. Checkpoint retention counts imported evidence. Separate `lower_owner` and `upper_owner` fields show when it survives.
* `timing.tsv` records each process exit, elapsed time and CPU time including failures. `metrics.tsv` separates proof, verifier, profile and TBR work, the time budget, actual search mode, guidance, peak proof allocation and independent replay timing. Guidance can debit the verifier pool. Avoid summing overlapping counters. Peak proof allocation measures native proof accounting only. A dash means unavailable. Full solution replay can validate multiple receipts without exposing a single aggregate peak or work figure.
* Each trial retains exact argv in shell-escaped `*.cmd` files, stdout, stderr, per-process timing and native outputs. The driver accepts bounded producer exits only after independent verification. Missing or incompatible results yield an incomplete gate and a nonzero run exit. `--require-frontier` can also return nonzero even when every receipt verified.

## Regression checks

```bash
publication/benchmark-test.sh
publication/benchmark-test.sh --binary "$L" --results-root "$R"
publication/benchmark-metrics.sh "$B/main" > "$B/recomputed.tsv"
cmp "$B/main/metrics.tsv" "$B/recomputed.tsv"
```

The small tests reject nested substitutes for missing top-level values, duplicate keys, a dropped replay owner and an incomplete worker. The optional native exercise checks d5 with a historical replay, a fresh founder and a prior-assisted solve in a disposable directory.
