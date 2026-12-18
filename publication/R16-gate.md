# R16 · Cold release qualification

Can one installed executable recover both endpoints from the original founder in a single call? The [runner](benchmark-r16-release.sh) supplies exactly one pinned input to `solve --profile frontier`. Each launch starts in a new directory with no prior, no checkpoint and no donor. A second process replays `verify --solution` against the files on disk. Only that checked pair of results can earn credit for the launch.

## Frozen targets

The [input table](benchmark-r16-release.tsv) combines the eleven [original founders](benchmark-founders.tsv), named [observation and reference digests](../docs/atg/horizons_intervals.tsv), [R15 register](R15.tsv) and [Startmat replay identities](R15-examples.tsv). The script pins the table by SHA-256. The tree gate uses the verified **literal witness total**, including mutations from the fixed reference. The stronger lower-bound gate includes historical and assisted proofs as performance targets. No proof file or historical witness enters the search.

| Case | Founder total | Literal tree at most | Lower bound at least | R15 native LB for comparison |
|---|---:|---:|---:|---:|
| d1 | 12,533 | 11,870 | 11,015 | 10,999 |
| d2 | 503 | 493 | 493 | 493 |
| d3 | 9,415 | 9,364 | 7,966 | 7,966 |
| d4 | 14,513 | 14,227 | 11,055 | 11,049 |
| d5 | 400 | 392 | 392 | 392 |
| d6 | 865 | 853 | 853 | 853 |
| d7 | 4,291 | 4,247 | 4,247 | 4,247 |
| d8 | 2,311 | 2,217 | 2,217 | 2,217 |
| d9 | 1,809 | 1,770 | 1,770 | 1,770 |
| d10 | 644 | 629 | 628 | 616 |
| Startmat | 59,946 | 59,406 | 52,783 | 52,783 |

Startmat's strict tree target came from prepared donors. [Earlier cold and warm starts](R15-startmat.md) reached 59,483 and 59,475 respectively. The historical search reached 59,422. The runner tracks all four thresholds separately. The Startmat lower target comes from a distinct checked certificate on the same named observations.

## Running and combining

The benchmark uses Bash, GNU awk and coreutils on Linux. A [small C helper](benchmark-r16-release-time.c) uses `wait4` for process accounting. Compile it with the system C compiler or set `CC` to the compiler executable. The native solver and verifier each run with only `PATH=/nonexistent` and `LC_ALL=C` in the environment. The default founder root is `$HOME/github/ogi-phylo-results`. Set `OGI_RESULTS` to relocate the input files while preserving relative names and content.

The arguments to `run` are the binary, case, new directory, seconds, thread limit, memory in MiB, proof production work and verification work. The runner inherits CPU affinity. For example, two independent d5 trials can run concurrently.

```bash
set -euo pipefail
tool=publication/benchmark-r16-release.sh
bin=/absolute/path/to/larch3
out=$(mktemp -d)
taskset -c 6 "$tool" run "$bin" d5 "$out/a" 30 1 4096 12000000000 24000000000 & a=$!
taskset -c 7 "$tool" run "$bin" d5 "$out/b" 30 1 4096 12000000000 24000000000 & b=$!
wait "$a"
wait "$b"
"$tool" collect "$out/report" "$out/a" "$out/b"
(cd "$out/report" && sha256sum --quiet -c SHA256SUMS)
```

For qualification, pass every intended trial directory, including failed attempts. Specify the same build and publish the budget for every case and repeat. Keep development pilots, restarts and smoke tests separate. The following example runs the entire panel twice at a fixed budget. Choose available CPUs and memory before launching.

```bash
mkdir "$out/panel"
for repeat in 1 2; do
    for case_name in d{1..10} Startmat; do
        taskset -c 0-3 "$tool" run "$bin" "$case_name" "$out/panel/$case_name-$repeat" \
            1200 4 8192 256000000000 120000000000
    done
done
"$tool" strict "$out/qualification" "$out"/panel/*
```

A completed `run` records the native outcome and returns zero even if the trial failed. A harness error, such as a missing or changed founder, returns nonzero. `collect` validates the supplied directories and emits the tables even for a partial study. `strict` additionally exits 3 unless all eleven cases are present, one binary produced every run, and **every supplied repeat passes both gates**. A repeated trial UUID is an error. The caller chooses the intended repeat count. The collector cannot detect an omitted repeat that was never submitted.

## Interpreting the evidence

- `runs.tsv` links each trial UUID to the exact binary, CPU set, budgets, source and semantic identities, witness, proofs, costs and outcomes. `tree_delta` is the literal minus the target, so negative is better. `lower_delta` is the checked lower minus its target, so positive is better. `upper` may belong to another verified endpoint. `gap` is upper minus lower. Neither value can replace the literal in the tree comparison.
- `gates.tsv` reports per-case hits and all-repeat passes for tree, strongest lower, native lower and both strict targets. A single verified interval may pass both targets without proving global optimality. `summary.tsv` records suite completeness, build count, passes and total costs. `startmat.tsv` reports the additional tree thresholds.
- `variation.tsv` groups by case, executable digest, budget, thread limit and CPU-set size. It reports score ranges, timing and memory ranges, the number of distinct witnesses and the number of distinct certificate/evidence proof hash pairs. A singleton group provides no repeatability evidence. Different proof encodings may certify the same interval.
- `inputs.tsv` records the individual run manifests. Collection rechecks the full inventory of ordinary files and recomputes each row from the stored command outputs. Collection performs no additional native solve or verification. The independent verification has already run immediately after the solve.

A successful native solve exits 0 for an optimum or 3 for a bounded interval. A successful replay exits 0. Both JSON outputs must match the saved solution byte for byte. The runner checks source, certificate, literal and optional evidence hashes, named observations, reference, status, interval arithmetic, configured limits and work counters. `SOLVE_FAILED`, `REPLAY_FAILED`, `INVALID_RESULT` and `INVALID_COST` carry no endpoints and fail both gates. A partial solution from a resource-limited run stays in its own archive for diagnosis. Missing cases are marked `MISSING`.

The solve and independent replay columns record process exit, monotonic wall nanoseconds, user and system microseconds, maximum RSS in KiB and block I/O counts. Each has its own wall and verifier allowance. The summary sums durations across trials, including overlaps, and counts solves whose measured wall time exceeded the requested seconds. This comparison includes process overhead. The gates measure endpoint recovery. Resource compliance can be inspected separately.

The native `work` and `verify_work` columns cover certificate production and internal checking. The separate replay returns the same solution JSON without a fresh work counter. Its measured process costs are reported separately. `components.tsv` extracts available stage counters, including optimizer and certificate work, from the archived run metadata. Several counters overlap or use different units. Only available top-level certificate counters enter the known-work totals. `metered` shows their coverage. Compilation, hashing and collection are outside measured process costs.

## Smoke test

Run `taskset -c 7 publication/benchmark-r16-release.test.sh "$bin" "$out/smoke"` separately. It checks two d5 starts, a d10 run, a deliberately insufficient proof budget, incomplete coverage, duplicate runs, a changed witness and an altered archive with a recomputed checksum manifest. These checks exercise the harness and cannot qualify an executable on the complete panel.

## Recorded budgets and rerun

Use `publication/benchmark-r16-panel.sh /path/to/larch3 NEW_DIR`
to rerun the eleven founders sequentially with the [final case limits](R16-repeat-runs.tsv).
It calls the same launch and collection tools, then assesses the
[R16 register](R16.tsv). The optional trailing case names select a
subset, which fails the coverage gate. Run it from a machine with
the founder archive available. The [full study](R16.md) reports
two concurrent development panels, the per-case CPU masks, verified
intervals and checkpoint continuations. Only the original founder
goes to the solver. Reviewed ledger values other than the five
resource parameters are used for identification or evaluation only.

The [latest comparison](benchmark-r16-latest.sh) takes the R16
register, an existing sealed report and a new output directory. In
`latest.tsv` the best misses describe each endpoint independently.
Check `R16_both` and `trials.tsv` before inferring simultaneous
success. The [stage reader](benchmark-r16-stages.sh) accepts run
directories and prints stage gains against the preceding stage and
against the running incumbent. A stage can be the winning campaign
certificate while separate evidence owns a stronger final endpoint.
