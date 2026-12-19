# R19 · Cold qualification

The [R19 plan](R19-plan.md) raises the d3 floor to **8,010** with
a maximum literal tree of **9,364**. Every other endpoint and all
eleven founder, observation and reference hashes carry over from
[R18](R18-gate.md). The [target table](benchmark-r19-release.tsv)
has SHA-256 `ad89babdf744821c517ac2d9016ea4d4601cc3ee8002a489f2a00f6088cb5270`.
The [schedule](R19-budgets.tsv) is byte-identical to
[R18's](R18-budgets.tsv), with SHA-256
`f839f758f5788edcb27c306f75017877d9f2dd7ef85f76f172e24709f108d2f8`.

| Case | Maximum literal tree | Minimum global lower | Native comparison |
|---|---:|---:|---:|
| d1 | 11,870 | 11,015 | 11,000 |
| d2 | 493 | 493 | 493 |
| d3 | 9,364 | 8,010 | 8,010 |
| d4 | 14,227 | 11,055 | 11,051 |
| d5 | 392 | 392 | 392 |
| d6 | 853 | 853 | 853 |
| d7 | 4,247 | 4,247 | 4,247 |
| d8 | 2,217 | 2,217 | 2,217 |
| d9 | 1,770 | 1,770 | 1,770 |
| d10 | 629 | 628 | 619 |
| Startmat | 59,406 | 52,783 | 52,783 |

Each of two independent launches per case must meet **both** the
literal-tree and global lower targets in the same replayed solution.
This proves the six known optima twice. The native comparison measures
progress. The strict gate always uses the global target. The tree
score includes the UA edge and comes from `witness_total`, even if a
different owner supplies a tighter upper endpoint.

## Run the paired test

Use reserved hardware for timing comparisons. The [runner](benchmark-r19-release.sh)
uses Linux, Bash, GNU awk and coreutils, taskset and a C compiler for
the [timer](benchmark-r16-release-time.c). Set `OGI_RESULTS` if the
founders live outside `$HOME/github/ogi-phylo-results`. The two
processes receive only `PATH=/nonexistent` and `LC_ALL=C`.

~~~bash
set -euo pipefail
bin=/absolute/path/to/larch3
out=$(mktemp -d)
root=$out/qualification
tool=publication/benchmark-r19-release.sh
rc=0
"$tool" serial "$bin" publication/R19-budgets.tsv "$root" || rc=$?
(( rc == 0 || rc == 3 )) || exit "$rc"
cat "$root/report/summary.tsv"
~~~

The driver checks the founder bytes and CPU masks, saves a copy of
the executable and scripts under `program/`, and runs the entire
schedule twice. Every solve starts with the original founder and
receives no saved bank, price vector, proof, recipe or donor. A
second process independently replays the solution. A recorded attempt
can include a solve failure, failed replay or invalid result.

The `cold-report/` and `repeat-report/` tables cover individual
panels. The combined `report/` determines qualification. Exit 0 means
all eleven pairs qualified. Exit 3 means the recorded suite fell
short. Other nonzero statuses indicate a harness or input error.

### External scheduling and recovery

The same schedule supports six disjoint CPU masks. A worker can
run its cases in table order, then repeat them in new directories.
The per-process memory limits sum to 64 GiB at maximum concurrency.
Check available memory before overlapping jobs or use the serial
driver. Keep the requested limits in either mode.

| CPUs | Cases |
|---|---|
| 0–3 | d4 |
| 4 | d10 |
| 6 | d7 |
| 8–11 | Startmat |
| 12 | d1, d2, d5, d6, d8, d9 |
| 14 | d3 |

For a separate submission, fill the variables from the corresponding
budget row. Put the launch log outside the attempt directory.

~~~bash
dir=$root/$panel/$id
taskset -c "$cpus" "$tool" run "$bin" "$id" "$dir" \
    "$seconds" "$threads" "$memory_mib" "$work" "$verify_work" "$seed"
~~~

Keep completed attempts including failures. If the harness was
interrupted **after** it recorded `solve.time` but before writing
`SHA256SUMS`, replace `run` with `finish` in the same command once all
children have exited. It checks the original settings, executable,
tools and command paths. It keeps the solve and any measured replay,
saves partial replay files, completes an outstanding replay and seals
the inventory. A partial solve with no measurement requires separate
investigation.

Once every attempt is recorded, collect all 22 directories exactly
once, including failures.

~~~bash
all=()
for panel in cold repeat; do
    dirs=("$root/$panel"/{d{1..10},Startmat})
    "$tool" collect "$root/$panel-report" "${dirs[@]}"
    all+=("${dirs[@]}")
done
rc=0
"$tool" strict "$root/report" "${all[@]}" || rc=$?
(( rc == 0 || rc == 3 )) || exit "$rc"
~~~

## Inspect the evidence

The [collector](benchmark-r19-release.awk) rechecks each inventory
and reconstructs each 60-column launch row through the runner.
It recomputes endpoint verdicts from the numeric scores. A pair
requires two distinct trial IDs, one executable and identical
settings. `OFF_BUDGET` marks a matching pair that differs from the
frozen CPU list, seconds, threads, memory, production units,
verification units or seed. Even two successful such launches
leave the suite `UNMATCHED`. The full suite must use one executable.

- `gates.tsv` gives the per-case decision. `summary.tsv` counts
  qualifying pairs and retains costs. `variation.tsv` groups by
  settings, with ranges and counts of distinct trees and proofs.
  `startmat.tsv` also counts hits at earlier tree thresholds.
- `runs.tsv` separates solve and replay process costs.
  `components.tsv` includes the individual pilot, partition-screening
  and optimization counters. Component counters can overlap.
- The [stage reader](benchmark-r18-release-stages.sh) and
  [crossing calculation](benchmark-r18-release-crossings.awk) keep the
  [R18 accounting](R18-gate.md#when-did-the-proof-first-reach-a-mark).
  Producer and internal verification totals include every charged call
  on both branches, including discarded stages. A shared prefix is
  counted once. `crossings.tsv` dates the first observation reaching
  the native, strongest and final lower marks. Only final endpoints
  receive credit from independent solution replay. A lower crossing
  alone cannot date the first simultaneous hit on both endpoints.

### Check the branch history

The [bank reader](benchmark-r19-release-banks.pl) requires Perl with
JSON::PP and Digest::SHA, and the original trial directories including
discarded branches.

~~~bash
publication/benchmark-r19-release-banks.pl \
    "$root"/{cold,repeat}/{d{1..10},Startmat} > "$root/banks.tsv"
~~~

The first 34 columns retain the [R18 layout](R18-banks.tsv). The
remaining columns identify the donor stage and proof, both parent
bounds and the gain from the primary parent. A sibling may begin at
an earlier stage. Its lower bound must preserve the primary parent's
bound even when the immediately preceding attempt reached a higher
one. The reader checks both proof links against the actual earlier
files and verifies saved-state digests and repeat references. The
selected checkpoint must be productive when present. A productive
donor can be distinct from both the winning proof and the selected
continuation. A failed stage with no receipt retains its charge in
`stages.tsv`. The bank reader audits the history separately from
solution replay.

### Package and verify

The [packager](benchmark-r19-release-solutions.sh) selects every
successful solution in the panel reports. It records the checked
endpoints, owner and file identities and repeats the replay from the
bundle alone. If published run and solution tables are present, it
checks membership and identities against those tables as well.

~~~bash
pack=publication/benchmark-r19-release-solutions.sh
for panel in cold repeat; do
    "$pack" "$bin" "$out" "$panel" "$root"
done
"$pack" "$bin" "$out"
~~~

For a short harness check use
`publication/benchmark-r19-release.test.sh "$bin" "$out/tests" 13`
with an available CPU. It exercises small successful and failed
attempts, interrupted collection, integrity checks, independent replay,
screening charges and the paired gate. Synthetic rows test the d3
boundary and schedule mismatches in scratch space.
