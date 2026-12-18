# Matched restart experiments

[benchmark-restarts.sh](benchmark-restarts.sh) implements the d1, d3 and d4 restoration experiment from [R8](ADAPTIVE.md#next-experiments). The research harness runs native commands with `PATH=/nonexistent`. Its Bash and AWK files stay outside the native source distribution.

## Run

Use the [R7 archive](../../ogi-phylo-results/larch3-banks.eLMNkfgH/) containing `banks/openings.sha256`. Pick available logical CPUs and an unused output directory whose parent exists.

```sh
R7=../ogi-phylo-results/larch3-banks.eLMNkfgH
publication/benchmark-restarts.sh --binary "$LARCH3" --r7 "$R7" \
  --out "$OUT" --cases d1,d3,d4 --cpus 0,2,4 \
  --arms proof,rows,basis,full,control,race \
  --work 128000000000 --verify-work 120000000000 --seconds 4800 \
  --memory-mib 4096 --replay-work 120000000000 --replay-seconds 600
```

Each case and arm gets a separate directory. Jobs run in the fixed order listed in `order.tsv` on each worker. The default is one worker per supplied CPU or one unpinned worker. Use `--jobs N` for fewer workers or for unpinned parallel runs. To run just the matched final comparison use `--arms control,race`. No external pilot results are needed for that comparison.

## Design

The R8 recipients were fixed before this comparison. Each arm starts from a copy of the same selected R7 proof, literal and checkpoint. The native proof-only policy bypasses checkpoint loading. The other policies can use different amounts of the validated state. Inspect `restored` before attributing an effect to the checkpoint.

| Case | R7 opening | Start LB | R8 retained native LB | Historical LB | Fixed tree |
|---|---|---:|---:|---:|---:|
| d1 | challenger | 10,996 | 10,996 | 11,015 | 11,870 |
| d3 | challenger | 7,887 | 7,913 | 7,938 | 9,364 |
| d4 | early | 11,003 | 11,025 | 11,044 | 14,227 |

The harness pins the [historical intervals](../docs/atg/horizons_intervals.tsv), [R8 register](ADAPTIVE.tsv), R7 digest index, chosen files and all three original opening costs. `plan.tsv` records the comparison thresholds and input hashes. Those thresholds never enter the search.

| Arm | Native resume options | Interpretation |
|---|---|---|
| proof | `--restore proof --pilot-rounds 2` | Price from the verified proof alone |
| rows | `--restore rows --pilot-rounds 2` | Reuse rows and reset numerical state |
| basis | `--restore basis --pilot-rounds 2` | Keep numerical support, start with a restricted active set when possible |
| full | `--restore full --pilot-rounds 2` | Allow the entire checkpoint |
| control | Ordinary `--resume` | One full-budget continuation |
| race | `--restart-race` | Four internal pilots followed by continuation of the selected output |

The four standalone pilots and each corresponding internal pilot have one eighth of each overall work, verification and wall allowance, rounded down, and at most two ordinary rounds. The native race also respects its global deadline. The race and control have identical total ceilings. Both endpoints include ordinary verification. External checks have separate allowances.

The [native selector](../src/larch3_certificate_portfolio.cpp) prefers the strongest checked lower bound and tightest interval. It breaks ties by gain per production work, estimated work for the next round and last fractional charge. It uses the difference between two cumulative round costs when possible. A missing estimate loses to an observed cost. The continuation can spend the remaining allowance after charging **every** internal pilot. It resumes the winner's own output with full restoration available. A failed stage consumes its full allocation. An unattempted stage consumes zero.

## Read the results

The arm names describe requested policies. When the checkpoint cannot
be reconstructed within the intake allowance, the solver can continue
from the proof. Mark that as a fallback and exclude it from claims
about the value of the restored state. Check `restored` in both
`results.tsv` and `race.tsv`. For the standalone basis arm also inspect
`restore_keys`, `restore_restarted`, `restore_active` and `restore_bank` in
`discovery.json`. A basis can be absent, or present but unusable, even
when restoration itself succeeds.

- `comparison.tsv` reports final checked endpoints by arm. Positive `race_vs_control` favors the race. `all_new_work` includes standalone diagnostic runs in addition to the compared policies. Missing treatments are marked `-`.
- `results.tsv` gives per-arm production, internal verification, external replay and timing. `prefix_plus_work` charges the three R7 openings once for that path. The race's `pilot_work` and `pilot_verify_work` are already included in its totals. `gain` is relative to the parent. Use `vs_r8` and `vs_history` for claims about the native and historical records.
- `race.tsv` gives the five internal stages, including charged failures. The harness checks the winner's score, immediate continuation parent, published proof and summed charges. Round counters describe cumulative discovery work through each completed snapshot within the **individual stage**. A zero work counter means that milestone was unavailable. The race row in `results.tsv` carries the published stage's discovery fields. Intermediate lower values are diagnostic. Only a replayed endpoint contributes a verified comparison.
- `timing.tsv` includes parent checks. Each trial retains its command, reports, timings, standard errors and native output. Parent proofs and every published trial proof are replayed in fresh directories containing only `source.pb` and `proof.txt`. The four internal pilot receipts are checked inside the native race. The independent standalone pilots may differ if a deadline intervenes.
- Verify archived files at their recorded paths with `sha256sum -c "$OUT"/{pins,trials,outputs}.sha256`.

Run `publication/benchmark-restarts.test.sh --r7 "$R7"` for a mock of the six arms and rejection checks. It uses pinned R7 inputs and temporary outputs. The mock supplies synthetic results for testing orchestration only.
