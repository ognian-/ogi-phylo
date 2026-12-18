# R17 · Repeatable cold qualification

A passing release must recover the strongest known tree and lower bound in **each of two independent runs per case**. The [runner](benchmark-r17-release.sh) starts from the original founder each time. It uses no earlier solution, donor, plan, discovery state or prior proof. An independent process checks each solution from disk. A pair of verified intervals may meet both targets without either proving optimality.

## What changed since R16

The [target table](benchmark-r17-release.tsv) retains all eleven founder paths, source digests and named observation and reference digests from the [R16 gate](R16-gate.md). The [final R16 register](R16.tsv) raised the native lower bound on four cases. Only d3 also raised the strongest lower bound. The two comparisons remain separate.

| Case | Maximum literal tree | Minimum global lower | R16 native lower |
|---|---:|---:|---:|
| d1 | 11,870 | 11,015 | 11,000 |
| d2 | 493 | 493 | 493 |
| d3 | 9,364 | 7,969 | 7,969 |
| d4 | 14,227 | 11,055 | 11,050 |
| d5 | 392 | 392 | 392 |
| d6 | 853 | 853 | 853 |
| d7 | 4,247 | 4,247 | 4,247 |
| d8 | 2,217 | 2,217 | 2,217 |
| d9 | 1,770 | 1,770 | 1,770 |
| d10 | 629 | 628 | 618 |
| Startmat | 59,406 | 52,783 | 52,783 |

Startmat keeps its prepared-tree threshold and independently proven lower bound. Tree scores include changes from the fixed reference. The tree comparison uses the verified `witness_total`. A tighter `upper_bound` supplied by another receipt carries no credit toward that literal-tree comparison.

## Run a paired panel

The benchmark requires Linux, Bash, GNU awk and coreutils, taskset and a C compiler for the [process measurement helper](benchmark-r16-release-time.c). The installed solver and standalone verifier run with `PATH=/nonexistent` and `LC_ALL=C` in otherwise empty environments. Set `OGI_RESULTS` to relocate the pinned founder archive from `$HOME/github/ogi-phylo-results`.

Use the frozen [R17 budgets](R17-budgets.tsv), with one row per case. Check the CPU lists against the qualification host. When adapting them, use the same normalized mask on both launches. The thread count sets the optimizer worker limit.

```bash
set -euo pipefail
tool=publication/benchmark-r17-release.sh
bin=/absolute/path/to/larch3
out=$(mktemp -d)
"$tool" serial "$bin" publication/R17-budgets.tsv "$out/qualification"
```

The serial driver checks the schedule and founder bytes, freezes the executable and tools under `program/`, and performs two complete passes in row order. It retains `budgets.tsv` and the kernel's normalized CPU lists in `normalized.tsv`. An unsupported CPU mask stops the driver before the first solve. The `cold/` and `repeat/` directories contain independent attempts. `cold-report/` and `repeat-report/` summarize them separately. Only the combined `report/` can qualify a full pair. The [stage summary](benchmark-r17-release-stages.sh) writes both trajectories to `stages.tsv`.

A serial run exits 0 on a full pass and 3 when complete records establish a missed gate or an incomplete suite. Other nonzero exits indicate tooling or input errors. A failed native attempt is recorded before subsequent launches proceed. A one-case or shorter schedule is useful for diagnostics and returns 3.

## Separate launches

Use this form when scheduling processes externally. Keep all completed attempts in the combined report. Set the same limits, affinity mask and seed for each repeat. A missing seed defaults to 799403361 and is passed explicitly. The launcher accepts unsigned 64-bit decimal seeds and records their exact text.

```bash
taskset -c 11 "$tool" run "$bin" d5 "$out/a" 30 1 4096 12000000000 24000000000 799403361
taskset -c 11 "$tool" run "$bin" d5 "$out/b" 30 1 4096 12000000000 24000000000 799403361
"$tool" collect "$out/example-report" "$out/a" "$out/b"
```

The arguments after the new directory are seconds, threads, memory in MiB, proof production units, verification units and optional seed. Each `run` returns zero for a recorded attempt, including a failed solve or replay. `collect` verifies every submitted manifest and reconstructs each row. Use `strict` with the same arguments to return 3 for a missed target or pairing requirement. With externally scheduled runs, the caller must submit every launch, including failures.

## Interpret the report

- `runs.tsv` retains the R16 columns and appends the requested seed. The solver must exit 0 for an optimum or 3 for a bounded result. Fresh verification must exit 0 and reproduce the saved result and command output exactly. The runner compares the source, reference, observations, witness and proof hashes, interval arithmetic, configured limits, and actual seed and thread count when optimization runs.
- `gates.tsv` includes the number of failed attempts, distinct configurations and a pairing status for each case. `MATCH` requires exactly two distinct trial IDs with the same executable SHA-256, seconds, thread count, memory, production units, verifier units, exact CPU set and seed. `MISSING`, `SINGLE`, `EXTRA` and `MISMATCH` cannot pass. A repeated trial ID is rejected. The `strict` column also requires the literal and strongest lower targets on both attempts. Separate successes across the two launches cannot be combined.
- `summary.tsv` requires one binary across the entire suite and eleven qualified pairs. It records `failed`, `paired_cases` and `qualified_cases`. `variation.tsv` separates every distinct configuration and reports score and resource ranges and distinct witness and proof counts. Matching settings do not guarantee identical work or outputs under time limits.
- `components.tsv` and the per-process columns in `runs.tsv` retain the R16 accounting conventions. Fresh replay has a separate time and verifier allowance. The replay returns the solution JSON without a separate work counter. Its elapsed time, CPU, peak RSS and I/O are measured directly. The summary totals only reported top-level certificate counters. Missing counters for failed attempts remain unavailable.
- The campaign winner in `stages.tsv` identifies the retained stage certificate. The independent lower bound can belong to the initial evidence. The stage table distinguishes these owners, reports cumulative charged work including the probe, and makes terminal or failed attempts visible. It appends R17's work cap, raw packing numerator and denominator, state row count and stall flag. A zero denominator means no reported fractional value.

## Archive and replay solutions

The [solution packager](benchmark-r17-release-solutions.sh) selects successful trials using each panel report. It copies only the founder, literal witness, saved result and proof inputs, then runs the installed verifier. The original reports retain all failures and remain necessary for any qualification claim.

```bash
pack=publication/benchmark-r17-release-solutions.sh
"$pack" "$bin" "$out/bundle" cold "$out/qualification"
"$pack" "$bin" "$out/bundle" repeat "$out/qualification"
"$pack" "$bin" "$out/bundle"
```

To add a separate diagnostic panel, call the packager with `diagnostic ARCHIVE` before final replay. Supply a headerless `ARCHIVE/diagnostic.tsv` with directory name and case per line. Each listed directory contains a native solution or its `solution/` subdirectory. Diagnostic results never enter the paired gate. Replay checks each panel's inventory, `checked.tsv` and checksums, and enforces the R17 publication ledgers when present. Without a published ledger this checks the solutions in the local bundle only.

## Harness checks

Run `publication/benchmark-r17-release.test.sh "$bin" "$out/test" 11` separately. The smoke test exercises d5 twice, two deliberate proof-budget failures, minimal solution replay with and without diagnostics, corrupted files, duplicate trials and strict pairing. Synthetic aggregate tests cover mismatches in limits, binary, affinity and neighboring large seeds, as well as missing, extra and unsuccessful attempts. They stay outside qualification records.

## Compare completed stages at the same producer work

```bash
awk -f publication/benchmark-r17-progress.awk \
    publication/benchmark-r17-release.tsv publication/R16-repeat-stages.tsv \
    publication/R17-{cold,repeat}-stages.tsv > progress.tsv
```

The [progress table](R17-progress.tsv) uses the smallest realized total producer work among the three launches of a case for the `common` comparison. The `fixed` rows also show the trajectories at predetermined ceilings. Only stages that have finished by that ceiling contribute a lower bound. Before the first stage, only a checked pilot can contribute. No gain is interpolated inside an expensive call. Unsuccessful attempts still consume work. A closed run retains its proven endpoint. An open run that ended below the ceiling is marked `ended`.

These are readings from the recorded trajectories. A smaller requested budget can change the policy. The comparison holds the amount of charged proof production work available for completed stages fixed. It does not equalize optimizer time, bank quality, stage size or independent verifier work. Only `final_checked` is a separately replayed endpoint for the full run. The release gate uses the final endpoints exclusively.
