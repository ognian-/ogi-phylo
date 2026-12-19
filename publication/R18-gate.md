# R18 · Cold qualification and cost to first crossing

A passing suite must reproduce the best verified tree and the strongest
global lower bound in **both independent launches of each of eleven
cases**. The [runner](benchmark-r18-release.sh) starts each solve from
the pinned original founder. It supplies no solution, donor, plan, prior
proof or checkpoint. An independent process verifies the saved solution,
including its literal tree score and the fixed-reference changes.

## Frozen comparisons

The [target table](benchmark-r18-release.tsv) has SHA-256
`76bce575585353c42c2925ad3b53ed37cd42b8a98ab6aa367f2ab43f4c98c7dc`.
The founder, observation, reference, literal-tree and strongest-lower
pins match [R17](benchmark-r17-release.tsv) in all eleven rows.
The [R17 register](R17.tsv) raises the two native comparisons on d4
and d10. Only the strongest lower bound counts toward qualification.

| Case | Maximum literal tree | Minimum global lower | R17 native lower |
|---|---:|---:|---:|
| d1 | 11,870 | 11,015 | 11,000 |
| d2 | 493 | 493 | 493 |
| d3 | 9,364 | 7,969 | 7,969 |
| d4 | 14,227 | 11,055 | 11,051 |
| d5 | 392 | 392 | 392 |
| d6 | 853 | 853 | 853 |
| d7 | 4,247 | 4,247 | 4,247 |
| d8 | 2,217 | 2,217 | 2,217 |
| d9 | 1,770 | 1,770 | 1,770 |
| d10 | 629 | 628 | 619 |
| Startmat | 59,406 | 52,783 | 52,783 |

The tree check uses `witness_total`. A tighter upper bound from a
different owner cannot satisfy it. For d2, d5, d6, d7, d8 and d9 the
targets coincide, so a passing pair also proves optimality twice. An
open interval can meet both targets on the remaining cases. Startmat
keeps the threshold reached with a prepared tree.

## Launch a panel

The research harness uses Linux, Bash, GNU awk and coreutils, taskset
and a C compiler for the [process timer](benchmark-r16-release-time.c).
The solver and verifier receive just `PATH=/nonexistent` and `LC_ALL=C`.
Set `OGI_RESULTS` to relocate the founder archive from
`$HOME/github/ogi-phylo-results`. Review the logical CPU lists in the
[budgets](R18-budgets.tsv) against the host. A machine reserved for the
measurement is preferable for time comparisons.

~~~bash
set -euo pipefail
tool=publication/benchmark-r18-release.sh
bin=/absolute/path/to/larch3
out=$(mktemp -d)
rc=0
"$tool" serial "$bin" publication/R18-budgets.tsv "$out/qualification" || rc=$?
(( rc == 0 || rc == 3 )) || exit "$rc"
cat "$out/qualification/report/summary.tsv"
~~~

The serial driver checks the founder bytes and CPU availability, saves
the binary and tools under `program/`, and normalizes the CPU masks
through the kernel. It runs two complete passes over the schedule in row
order, retaining failures. The `cold-report/` and `repeat-report/`
directories describe the individual panels. The combined `report/`
sets the release result. The driver returns 0 for a full pass and 3
for missed qualification, including a partial schedule. Other nonzero
exits indicate a tooling or input problem.

External scheduling can use separate launches. Submit every attempt,
including failures, to the combined collector. The arguments after the
new directory give seconds, threads, memory in MiB, proof production
units, verification units and the optional unsigned 64-bit seed. The
default seed is 799403361.

~~~bash
taskset -c 12 "$tool" run "$bin" d5 "$out/a" 30 1 4096 12000000000 24000000000 799403361
taskset -c 12 "$tool" run "$bin" d5 "$out/b" 30 1 4096 12000000000 24000000000 799403361
"$tool" collect "$out/example-report" "$out/a" "$out/b"
~~~

A successful `run` means the attempt was recorded. The attempt can
still fail either solve or replay. The collector checks the complete
inventory and reconstructs every submitted row. Use `strict` with the
same arguments to return 3 on missed qualification.

For externally scheduled panels, keep each attempt in
`$root/$panel/$case` and write launch logs outside those directories.
Once all attempts stop, these commands produce the same three report
directories used by the serial driver and the solution packager.

~~~bash
all=()
for panel in cold repeat; do
    dirs=()
    while read -r id rest; do
        if [[ $id != case ]]; then dirs+=("$root/$panel/$id"); fi
    done < publication/R18-budgets.tsv
    "$tool" collect "$root/$panel-report" "${dirs[@]}"
    all+=("${dirs[@]}")
done
rc=0
"$tool" strict "$root/report" "${all[@]}" || rc=$?
(( rc == 0 || rc == 3 )) || exit "$rc"
~~~

## Reading the result

- `runs.tsv` keeps the 60 R17 columns. A bounded solve must exit 3 and
  an optimum must exit 0. Standalone replay must exit 0 and reproduce
  both the saved result and command output exactly. The runner checks
  input and proof identities, interval arithmetic, configured limits
  and, when optimization ran, the actual thread count and exact seed.
- `gates.tsv` separates failures, configurations and final performance.
  `MATCH` requires exactly two distinct trial IDs with one binary hash,
  CPU mask, thread count, memory limit, production and verification
  budgets, time limit and seed. Neither missing nor extra attempts
  qualify. Reusing the same trial ID is an error. Each launch must
  independently pass the literal-tree and strongest-bound tests.
- `summary.tsv` requires one binary across the suite and eleven qualified
  pairs. `variation.tsv` reports ranges and distinct witness and proof
  counts by exact configuration. Matching configurations can give
  different outcomes under wall limits.
- `components.tsv` retains reported component counters. The launch table
  records both processes' wall time, CPU, peak RSS and I/O. Standalone
  replay has a separate allowance and returns the solution JSON without
  a dedicated work counter. Its measured wall and CPU costs stay
  separate from the internal verification counter.

### Accounting for the starting partitions

For screened launches, `solution/RUN.json` contributes `early_floor`,
`challenger_floor`, `screen_work`, `screen_verify` and `screen_ns` to
`components.tsv`. The two producer and verifier charges include both
partition trials on the same optimized literal. A resource-limited
call without a receipt incurs its full grant. The
`solution/early/RESULT.json` and `solution/challenger/RESULT.json`
rows break out each completed trial. Adding them to the screen
totals would double-count that work.

The stage reader reconciles the charges before the first campaign
call with the pilot, guidance and screening counters. A pilot that
exhausted its grant without a receipt incurs one eighth of each
budget, with production capped at 600 million units. Guidance uses
verification work. The initial screening floors guide the campaign
and carry no independent qualification credit.

## When did the proof first reach a mark?

The [stage reader](benchmark-r18-release-stages.sh) extends the R17
trajectory without changing its first 31 columns. The
[crossing calculation](benchmark-r18-release-crossings.awk) emits
three rows per launch in `crossings.tsv`.

| Mark | Threshold |
|---|---|
| `native` | Previous native best, including d4 at 11,051 and d10 at 619 |
| `strongest` | Strongest verified lower bound used in the release gate |
| `final` | First time this launch reached its own final checked lower bound |

The first completed evidence receipt or campaign stage reaching the
mark supplies `stage`, `policy` and `lower`. For a pilot hit, the
counters come directly from `evidence/RESULT.json`. This avoids
charging subsequent guidance or optimization to the pilot. For a
campaign hit, cumulative production and internal verification include
the pilot, guidance, both partition trials when run, unsuccessful
calls and the complete crossing call. The reader reconciles
the trajectory with both final work counters and checks the order of
recorded call end times. The independent replay verifies the final
endpoint. Intermediate stage values are recorded producer observations.

`producer` and `verify` are disjoint counters through that boundary.
`total` adds them. `remaining_producer` and `remaining_verify` show the
amount charged afterward. These figures concern proof work. Separate
optimization, solve and process clocks remain visible alongside them.
A `miss` preserves the full cost of a launch ending short of the mark.
A `failed` row carries no endpoint credit. Missing observations use
`-`. No interpolation inside a stage or extrapolation to a smaller
requested budget is made.

A pilot can reach the lower mark before the optimizer finds its tree.
The final literal score and `tree_gate` and `both` columns describe
the independently checked solution. The crossing clock alone does not
date the first simultaneous success of both endpoints.

### Additional stage columns

| Columns | Interpretation |
|---|---|
| `restore_work`, `startup_work` | Work inside the stage. These counters can overlap. |
| `load_ns`, `replay_ns` | Measured portions of the call, included in its elapsed time. |
| `elapsed_ns`, `end_ns` | Entire stage duration and time since solve start at completion, including unsuccessful calls. |
| `repeated`, `restore_limited`, `repeated_from` | Repeat and restore diagnostics, with −1 when no earlier repeat is named. |
| `parent`, `checkpoint` | Incoming stage index and the solve's final checkpoint index. A missing stage is `null` in JSON and −1 in the table, as for `repeated_from`. |
| `refit_rounds`, `productive` | Requested refit count and the controller's productivity flag. |
| `pilot_work`, `pilot_verify_work`, `pilot_elapsed_ns` | Evidence counters repeated on each row for lookup. Count them once. |

The older `stage_elapsed_ns` and crossing `receipt_elapsed_ns` describe
the individual receipt producer. `end_ns` is available only where the
controller reported it. A campaign winner identifies the selected
stage certificate. The initial evidence can own the final lower bound.
A zero packing denominator means that a fractional charge is unavailable.
The 64-bit numerator and denominator are preserved as decimal text.

To recompute a report from its recorded tables, run

~~~bash
report=$out/qualification/report
awk -f publication/benchmark-r18-release-crossings.awk \
    publication/benchmark-r18-release.tsv "$report/runs.tsv" "$report/stages.tsv" \
    > "$out/recomputed.tsv"
cmp "$out/recomputed.tsv" "$report/crossings.tsv"
~~~

## Archive and replay solutions

The [packager](benchmark-r18-release-solutions.sh) selects successful
launches from each panel report. It copies the founder, literal witness,
saved result and proof inputs. The verifier then reconstructs the
solution from disk. Keep both full reports for the qualification
decision, including any unsuccessful attempts.

~~~bash
pack=publication/benchmark-r18-release-solutions.sh
"$pack" "$bin" "$out/bundle" cold "$out/qualification"
"$pack" "$bin" "$out/bundle" repeat "$out/qualification"
"$pack" "$bin" "$out/bundle"
~~~

During creation and replay, the packager checks any published
`R18-PANEL-solutions.tsv` against the fresh ledger. It also checks
successful membership, scores, owners and digests against any published
`R18-PANEL-runs.tsv` for cold and repeat. Without a published ledger
those comparisons use local records only. Bundled solution replay also
checks inventories, checksums and the panel's own `checked.tsv`.

For an optional diagnostic panel, provide a headerless
`ARCHIVE/diagnostic.tsv` with directory name and case per row. Each
directory holds a native solution or its `solution/` subdirectory. Call
the packager with `diagnostic ARCHIVE` before the final replay.
Diagnostics stay outside qualification.

## Harness checks

Run `publication/benchmark-r18-release.test.sh "$bin" "$out/test" 12`.
The [prequalification smoke test](../../ogi-phylo-results/larch3-r18.5ojYkZo9/gate/smoke.log)
passed on CPU 12 with the frozen R17 binary. It exercised two successful
d5 solves, two deliberate d2 budget failures, solution replay with and
without diagnostics, tampering, duplicate IDs, disagreement with
published ledgers, failed and successful crossing accounting and the
new stage fields. Separate synthetic aggregation tests covered
mismatched processors, caps, binaries and adjacent large seeds.
They carry no qualification credit.

The [checked pilot smoke test](../../ogi-phylo-results/larch3-r18.5ojYkZo9/gate/r18-resumed/final-smoke.log)
passed on CPU 13. A synthetic trace covered a crossing after a failed
opening and verified that changing either screening charge or emitting
a boolean checkpoint index caused rejection.

All eleven original founder digests matched the frozen table. Re-reading
the two R17 panels reproduced their first 31 stage columns byte for
byte. The R17 typed counters absent from older records remain unavailable
where appropriate. The historical comparison uses the R17 target table,
so its native d4 and d10 marks differ from R18.

## Checking restart decisions

The [checkpoint audit](benchmark-r18-banks.pl) reads the full search
directories, including discarded states. Supply the measured attempts
in panel and case order from the research checkout.

~~~bash
publication/benchmark-r18-banks.pl "$root"/{cold,repeat}/{d{1..10},Startmat} > "$out/banks.tsv"
cmp "$out/banks.tsv" publication/R18-banks.tsv
~~~

There is one row per completed campaign receipt in a verified solution.
A closed pilot, a single terminal certificate, or a call without a
receipt has no bank row. Use the stage tables for charges on failed
attempts. For each stage the reader checks the actual proof digest, the
prior proof against its recorded parent, the optimized witness identity,
and agreement between the receipt and controller counters. A new
opening has no parent. The `winner` column marks the selected receipt
and `checkpoint` repeats the retained bank index.

For a saved state, the reader recomputes SHA-256 over the payload and
checks the 32-byte footer used by the controller. The
`state_payload_sha256` column excludes this footer. Full-file digests
in the warm studies include it. The reader also checks the first
matching stage, any discarded load and the last usable bank. Two
identical proofs can accompany different discovery states.
`start_pass` and `passes` record the incoming pass and attempted work.
`saved_pass` comes from the checked file header. An interrupted round
can leave an earlier pass on disk.
`other_ns` subtracts load and internal replay from the whole stage.
It includes pricing, solving, writing and all remaining overhead.

The [final smoke log](../../ogi-phylo-results/larch3-r18.5ojYkZo9/frontier-tests.log)
covers the executable used in both panels. A separate six-stage test
of the checkpoint reader rejected a changed state payload and a
changed parent proof. These fixture tests do not contribute trial rows.

## Comparing against the earlier producer budgets

The [progress table](R18-progress.tsv) uses the corresponding R17
launch twice. `spent` is the actual production cost of that run.
`limit` is the original allowance. Each row gives the highest lower
bound observed in a completed R18 receipt by that cutoff and the
first stage to achieve it. The change is relative to the R17 final
lower bound. It can be negative when the next call finishes just
after the cutoff. The work columns include verification separately.
Different time limits, adaptive decisions and later charges mean
these rows cannot predict a fresh solve with a smaller work limit.

~~~bash
awk -f publication/benchmark-r18-progress.awk \
    publication/R17-{cold,repeat}-runs.tsv publication/R18-{cold,repeat}-stages.tsv \
    | cmp - publication/R18-progress.tsv
~~~
