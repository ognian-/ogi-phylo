# R11 completed-fit comparison

[benchmark-completion.sh](benchmark-completion.sh) tests whether it pays to let the rows-only challenger complete its first fit, whether keeping the incumbent live saves useful work, and whether an early root integer check changes the final verified bound. The [R10 comparison](TEMPORAL.md) fixed these three lineages. This study measures behavior on those lineages and cannot establish generalization to other inputs.

| Case | R7 parent | Starting LB | Archived full | Archived rows | R10 retained | Historical LB | Fixed tree |
|---|---|---:|---:|---:|---:|---:|---:|
| d1 | challenger | 10,996 | 10,996 | 10,997 | 10,997 | 11,015 | 11,870 |
| d3 | challenger | 7,887 | 7,917 | 7,918 | 7,918 | 7,938 | 9,364 |
| d4 | early | 11,003 | 11,020 | 11,018 | 11,025 | 11,044 | 14,227 |

## Run

Supply the roots of the [R7](../../ogi-phylo-results/larch3-banks.eLMNkfgH/) and [R10](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/) archives, a fresh output directory with an existing parent and available logical CPUs.

```sh
R7=../ogi-phylo-results/larch3-banks.eLMNkfgH
R10=../ogi-phylo-results/larch3-temporal.EpAFvvTL
publication/benchmark-completion.sh --binary "$LARCH3" \
  --r7 "$R7" --r10 "$R10" --out "$OUT" \
  --cases d1,d3,d4 --arms restart,keep,integral,control,rows --cpus 4,6,8 \
  --work 128000000000 --verify-work 120000000000 --seconds 4800 \
  --memory-mib 4096 --replay-work 120000000000 --replay-seconds 600
```

`--cases` and `--arms` accept ordered subsets. `--jobs` defaults to one worker per supplied CPU or a single unpinned worker. Each worker runs the tasks in `order.tsv` assigned to its slot. Only runs without an archival treatment may use different production caps.

The harness pins the original opening digest index, the R10 archive checksum index, its `adaptive` plan, limits and results, the [native owner register](TEMPORAL.tsv) and the [historical intervals](../docs/atg/horizons_intervals.tsv). It checks the source, proof and discovery file against the original R7 bytes. All fresh producers see the same selected parent directory. No historical target, cost prediction or other trial output is supplied by the harness. Each native process runs with `PATH=/nonexistent`.

## Compare the arms

| Arm | Native resume option or archival origin | What to measure |
|---|---|---|
| `restart` | `--completion-restart restart` | Charge the rows and full pilots, then resume the selected output if eligible |
| `keep` | `--completion-restart keep` | Let the restored incumbent continue in place when it meets the rows target |
| `integral` | `--restore rows --root-integral` | Give rows the full budget and try one root integer exclusion at the first qualifying integral charge |
| `control` | R10 `adaptive/CASE/control` | Uninterrupted full restoration, originally produced for R9 |
| `rows` | R10 `adaptive/CASE/rows` | Uninterrupted rows-only run |

The two [completion schedules](../src/larch3_certificate_portfolio.cpp) spend at most half the production work, verification work and wall allowance on a rows-only pilot through one ordinary round. The full route starts with the remaining allowances. A continuation must fit after all prior charges. The verifier decides which endpoints have standing. A failed stage consumes its full allocation. An unattempted stage consumes zero. Every published endpoint and parent passes a separate replay on the literal source and proof alone. The R10 producers are imported with their original digests, work and elapsed times. Compare production speed cautiously across different builds and host loads.

## Interpret the evidence

- `comparison.tsv` reports verified endpoints and paired differences. `keep_vs_restart` isolates the decision to keep the restored state live when the measured prefixes match. `integral_vs_rows` compares the early root check with the archived unrestricted route. Positive differences favor the first arm. Missing comparisons show a dash.
- `results.tsv` gives work and proof identities. `gain` is relative to the selected parent. `vs_r10` and `vs_history` measure the two record thresholds. The inherited three-opening cost appears once in `prefix_plus_work`. The pilot and delay columns are already included in the total production and internal verification charges. For a live full winner the entire full stage belongs to its continuing route. The separate replay has its own meter.
- `stages.tsv` records the underlying rows, full and resume charges, including skipped and failed stages. A zero first-round work value means the milestone was unavailable. The observed cost includes intake plus work through the first round, or through the interrupted attempt. The native forecast prices a new startup, scans for extra pivots and a publication reserve. It can affect a tie. A forecast has no proof authority.
- `prefixes.tsv` compares the first rows receipts and charges across the two schedules, the initial full work caps, and the full first-round work, lower bound, matrix dimensions and pivot counts. Inspect these checks before interpreting later divergence. Agreement on these fields alone does not establish equality of every internal state.
- `forecasts.tsv` compares the selected pilot's forecast with the first attempt after a separate resume. The signed error is observed production work minus the forecast. It is reported only for a completed observation with a corresponding saved and restored checkpoint and a positive forecast. A positive value means the observed work exceeded the prediction. A censored attempt supplies a cost floor. Its first-round gain and error remain missing. Live continuations avoid a second startup and have no corresponding resume observation.
- `integral.tsv` separates the early root counters from ordinary branch statistics. Check both the recorded root outcome and the final independently replayed proof before crediting an early exclusion. Dashes mark unavailable counters on archived rows runs.
- `timing.tsv` distinguishes imported producer times and fresh verification. Check the retained files at their recorded paths with `sha256sum -c "$OUT"/{pins,trials,outputs}.sha256`.

Run `publication/benchmark-completion.test.sh --r7 "$R7" --r10 "$R10"` to test archive ingestion, completed and censored attempts, live continuation, interval comparisons, and rejection of changed limits, broken ancestry and missing work. The fixture uses synthetic native reports and a verifier stand-in. Its numbers are only for testing the harness.
