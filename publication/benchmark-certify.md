# Fixed-tree certification experiments

[benchmark-certify.sh](benchmark-certify.sh) measures native proof construction on the same input bytes across executables. The default cases are d1, d3, d4, d7 and d10. The research checkout supplies the pinned [historical intervals](../docs/atg/horizons_intervals.tsv) and [founder identities](benchmark-founders.tsv). The [R5 archive](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/) supplies the checked tree and proof owners.

```bash
R5=$HOME/github/ogi-phylo-results/larch3-reconstruction.NDxMK0g2
L=/path/to/new/larch3
publication/benchmark-certify.sh --binary "$L" --baseline "$R5/release" \
    --r5 "$R5" --out /path/to/new-output --source tree --jobs 2 \
    --work 96000000000 --seconds 300 --starter-work 24000000000 \
    --starter-seconds 100 --branch-percent 20 --passes 2 \
    --resume-work 72000000000 --resume-seconds 240
```

The example budgets are experimental choices. Use `--help` for defaults. `--passes 0` runs only the starting certification. `--starter-work` and `--starter-seconds` apply only to the initial call of the candidate. `--branch-percent` applies to every candidate call. Omit these options to retain native choices. `--baseline` is optional and receives the same outer caps without the candidate overrides. The candidate runs first within each case. Jobs parallelize cases. Time limits, early equality and differing internal choices can change actual work.

The harness first replays the R5 solution and any separate lower-bound owner in independent processes. Initial production receives only a fresh copy of the recovered literal tree. `--source founder` instead uses the original founder bytes. `--source both` runs the two searches independently. Subsequent calls consume only their own preceding output. Every call is followed by a separate `verify --certificate` using the candidate executable. All native calls run with `PATH=/nonexistent`. A bounded producer exit requires successful replay.

If a producer reports `discovery.status` as `failed` or `rejected`, the harness rejects that arm and withholds the campaign comparison even when the retained certificate replays successfully. The pass directory retains the checked proof and diagnostics. The budget statuses `limited` and `replay_limited` remain eligible after successful replay and the usual identity and budget checks.

## Read the comparison

- `comparison.tsv` compares candidate bounds with the R5 portfolio, historical scores and optional matched baseline. Positive lower differences and negative upper differences indicate gains. R5 and historical scores came from different cumulative budgets. Use the matched baseline to study the change at fixed caps.
- `results.tsv` keeps each input and arm separate. It sums production, internal verification and independent replay work. Initial R5 audit costs are separate in `timing.tsv`. Relative paths identify the first proof earning the best lower bound and the latest restart directory, which can differ on ties.
- `stages.tsv` records each pass, its costs, source identity, proof lineage and optional discovery state hashes. The state file is advisory. Only an independently checked certificate earns a score. `starter.tsv` splits starting and final lower bounds when supported. Native starter time and work limits are allocations. The `certify_work` meter also pays for intake and, on resume, the preceding certificate.
- `discovery.tsv` keeps the union of native discovery counters from either executable. A dash marks an absent field. `reports.jsonl` contains commands' full native reports, producer and checker hashes, budget settings and reference scores. Each stage directory preserves commands, diagnostics, timings and the complete native output.
- `plan.tsv`, `limits.tsv`, `pins.sha256` and each case's `inputs.sha256` identify the selected experiment. Failed or incomplete chains fail the run. Verified shortfalls remain visible without failing the process.

Run `publication/benchmark-certify-test.sh` for synthetic checks. Adding `--binary "$L" --r5 "$R5"` exercises both inputs, both executables and short continuations on d5 and d10. These checks cover option routing, independent replay, tie retention and state lineage.

