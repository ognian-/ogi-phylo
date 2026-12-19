# R20 · Ten-founder qualification

The [plan](R20-plan.md) requires two passing launches on every
[original founder](benchmark-r20-release.tsv) with the same installed
binary. Use two separate tests, each with a cold panel and a repeat
panel. A qualified **public** run requires the unmodified command below.
The **comparison** test shows how the same binary performs under the
[frozen ten R19 allowances](R20-budgets.tsv). Publish both scores.

~~~sh
rc=0
larch3 solve --profile frontier --source "$founder" --out "$result" || rc=$?
case "$rc" in 0|3) ;; *) exit "$rc" ;; esac
larch3 verify --solution "$result" --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

Both endpoints must pass in **each** independently replayed solution.
Use the literal [tree and lower thresholds](benchmark-r20-release.tsv).
In particular d4 requires a tree of at most 14,227 and a lower of at
least 11,059. `native_lower` tracks progress only. The literal is the
checked `witness_total` including UA, even if a different receipt owns
a tighter upper bound. d2, d5, d6, d7, d8 and d9 must return optimal.
A verified interval is sufficient on d1, d3, d4 and d10 when it meets
both targets. Startmat belongs to a separate experiment.

## Reproduce the two tests

Use Linux, Bash, GNU awk, coreutils, taskset and a C compiler for the
[timer](benchmark-r16-release-time.c). Set `OGI_RESULTS` if the founders
live outside `$HOME/github/ogi-phylo-results`. Run on reserved hardware
that supports the CPU masks below. Each mode gets a fresh directory
and a private copy of the binary and scripts.

~~~bash
set -euo pipefail
tool=publication/benchmark-r20-release.sh
bin=/absolute/path/to/installed/larch3
archive=$(mktemp -d)
for mode in comparison public; do
    rc=0
    "$tool" serial "$mode" "$bin" "$archive/$mode" || rc=$?
    (( rc == 0 || rc == 3 )) || exit "$rc"
    cat "$archive/$mode/report/summary.tsv"
done
~~~

The [runner](benchmark-r20-release.sh) checks SHA-256 pins on the
target, comparison and [public defaults](R20-public.tsv) tables.
Comparison appends the six numeric settings from each case row.
Public passes no numeric options to the solve. Its one settings row
states the expected native defaults. If those change, update that row
and its hash in the runner before freezing the next candidate. Both
modes use the same independent verification command above.

Every launch gets an empty output path. The cold panel reads the
original file. The repeat panel uses an independently hashed copy named
after a new trial UUID. The repeat source and result arguments use
relative paths to omit case names. Solve and verify run as separate
processes with only `PATH=/nonexistent` and `LC_ALL=C` in the environment.
Neither launch gets a prior, donor, resume, recipe or archived answer.

## Independent submissions and recovery

An external scheduler can group cases by the CPU masks below. Keep
each group serial, including across modes and panels. The runner
applies the same affinity for both processes in both modes. The
thread limit is independent of the CPU mask. Check available memory
before overlapping groups.

| CPUs | Cases in order |
|---|---|
| 0–3 | d4 |
| 4 | d10 |
| 6 | d7 |
| 12 | d1, d2, d5, d6, d8, d9 |
| 14 | d3 |

Use a frozen copy of the runner and its dependencies with one installed
binary. The example creates the first attempt within a fresh mode
directory. Keep job logs outside trial directories.

~~~bash
mode=comparison
root=$archive/$mode
mkdir -p "$root"/{cold,repeat}
panel=cold
id=d1
dir=$root/$panel/$id
"$tool" run "$mode" "$bin" "$id" "$panel" "$dir"
~~~

Repeat with the other case and panel values. Preserve measured
failures. A successful runner exit records an attempt even when the
solver failed. A sealed directory has `SHA256SUMS`. After interruption,
wait for all children to exit. If `solve.time` is complete and no seal
exists, substitute `finish` for `run` with the original arguments.
This checks the frozen inputs and commands, retains the timed solve
and reuses any completed replay. It saves incomplete replay output
before retrying that step. Keep unmeasured partial directories for
diagnosis. They cannot count as recorded launches.

Collect every measured attempt, including failures, once per panel
and once for the combined decision. The reports require new paths.
A missing attempt can be diagnosed by collecting the available
directories explicitly.

~~~bash
for panel in cold repeat; do
    "$tool" collect "$mode" "$root/$panel-report" "$root/$panel"/d{1..10}
done
rc=0
"$tool" strict "$mode" "$root/report" "$root"/{cold,repeat}/d{1..10} || rc=$?
(( rc == 0 || rc == 3 )) || exit "$rc"
cat "$root/report/summary.tsv"
~~~

## Read the results

`collect` records a valid partial or complete report. `strict` and
`serial` exit 0 only for 10/10 matched passing pairs and 20/20 verified
solutions on one binary. Exit 3 means the recorded suite fell short.
Other errors include corrupt archives, repeated trial IDs and mixed
modes. This is separate from the native solve exit 3 for a bounded
solution.

* `launches.tsv` records mode, panel, founder name and hash. Join it to
  `runs.tsv` by trial ID. The runner reconstructs each command and row
  at collection. It checks solver, solution and independent replay
  agreement, founder and witness bytes, named observations, reference,
  proof identities, UA, endpoint owners, settings and work limits.
* `gates.tsv` shows individual endpoint hits, joint hits and the pair
  verdict. Two distinct trial IDs must represent one cold and one
  repeat launch with the same binary, seed, allowances and CPU mask.
  `summary.tsv` scores one mode. `variation.tsv` gives ranges by setting.
* `components.tsv` includes counters that overlap or use different
  units. Use `stages.tsv` for chronological charges and `crossings.tsv`
  for the first checked receipt reaching each lower threshold.
  Compare work and observed process costs across modes. Inspect
  the first divergent stage for any miss.

For the [checkpoint audit](benchmark-r20-release-banks.pl), use Perl
with Digest::SHA and JSON::PP. It checks each saved stage against
its actual parent, donor, proof and state. A screened challenger
can have a second independent opening at stage 1. Its receipt must
identify the classic starter even when the probe policy is `harvest`.

~~~bash
publication/benchmark-r20-release-banks.pl "$root"/{cold,repeat}/d{1..10} >"$root/banks.tsv"
~~~

The [campaign reader](benchmark-r20-campaign.py) uses the R19 receipt
reader with the [rescored baseline](R20-baseline.tsv). It checks the
opening charge, ancestry, winner and proof tree of completed stages.
The optional replay checks the first gain over the corresponding R19
launch and the winning gain in fresh directories. When both refer to
one stage, it checks that receipt once. For capped calls without a
receipt, use the full charge in the panel's `stages.tsv`. Python 3.11
or later is needed for these research audits.

~~~bash
for mode in comparison public; do
    publication/benchmark-r20-campaign.py "$archive" "$mode" \
        --binary "$bin" --replay "$archive/$mode/gains" >"$archive/$mode/campaign.tsv"
done
publication/benchmark-r20-compare.py --archive "$archive" >"$archive/divergence.tsv"
~~~

The [comparison reader](benchmark-r20-compare.py) checks for the same
source, named observations and reference. It compares R19 with the
fixed-budget runs, then those runs with the public command, then
the cold and repeat launches within each R20 mode. Cost differences
use the second launch minus the first. The first change refers to
pilot, witness or proof decisions. A change in the amount spent alone
does not identify a different search. Omit `--archive` to recheck the
published research tables.

Use the [solution packager](benchmark-r20-release-solutions.sh) after
collecting both modes. It can replay the compact solutions separately.

~~~bash
pack=publication/benchmark-r20-release-solutions.sh
bundle=$archive/bundle
for mode in comparison public; do
    for panel in cold repeat; do
        "$pack" "$bin" "$bundle" "$mode" "$panel" "$archive"
    done
done
"$pack" "$bin" "$bundle"
~~~

For a short harness check, run
`publication/benchmark-r20-release.test.sh BIN NEW_DIR CPU` with the
installed candidate and one available CPU number. It exercises d5 in
both modes, a failed d2 launch, interruption recovery, tampering and
synthetic pair verdicts. Its temporary comparison schedule and launch
copies are ineligible for qualification.
