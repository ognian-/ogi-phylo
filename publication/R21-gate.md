# R21 · d10 public pair

Each of two independent d10 launches must produce a checked literal tree
of **629 or less** and a verified global lower bound of **628 or more**.
Score the literal `witness_total`, including UA, even if a different
receipt owns the best upper endpoint. A bounded interval qualifies.
The historical native mark of 621 carries no credit. This research
test covers d10 alone.

## Run the installed candidate

Use the [driver](benchmark-r21-d10-gate.sh) on Linux with Bash, GNU awk,
coreutils, taskset, a C compiler and Perl with Digest::SHA and JSON::PP.
Reserve CPU 4 for both measured launches. Set `OGI_RESULTS` if the
[original founder](benchmark-r20-release.tsv) lives outside
`$HOME/github/ogi-phylo-results`. Use a new directory for the pair.

~~~bash
set -euo pipefail
tool=publication/benchmark-r21-d10-gate.sh
bin=/absolute/path/to/installed/larch3
root=$(mktemp -d)/pair
rc=0
"$tool" serial "$bin" "$root" || rc=$?
(( rc == 0 || rc == 3 )) || exit "$rc"
cat "$root/report/summary.tsv"
~~~

The [R20 launcher](benchmark-r20-release.sh) runs the following commands
from each fresh trial directory with only `PATH=/nonexistent` and
`LC_ALL=C` in the environment. The cold input is the original
`witness.pb`. The repeat uses a separately hashed copy named
`<trial-uuid>.pb` with a relative path. Neither receives a prior, donor,
resume directory or experiment output.

~~~bash
larch3 solve --profile frontier --source "$input" --out solution
larch3 verify --solution solution --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

Both solves use [unchanged public defaults](R20-public.tsv) of 3,900
seconds, four workers, 16,384 MiB, 1,040,000,000,000 production work,
120,000,000,000 verification work and seed 799403361. The solve receives
no extra options. Native solve exits 0 and 3 require separate successful
verification.

## Separate submissions and recovery

For independent scheduling, use a fresh root and replace `serial` with
the following sequence. The freeze records hashes for the installed
executable and a private copy of the scripts and tables. Keep the
executable at the same path.

~~~bash
"$tool" freeze "$bin" "$root"
gate=$root/program/benchmark-r21-d10-gate.sh
"$gate" run "$bin" cold "$root"
"$gate" run "$bin" repeat "$root"
"$gate" collect "$bin" "$root" "$root/report"
~~~

Preserve failed launches. If interrupted, wait for the trial processes
to exit. Use `finish` in place of `run` for a completed `solve.time`
without a `SHA256SUMS` seal. It retains the measured solve and recovers
the replay. Collect again into a new report directory if needed.

## Read the decision

`serial` and `collect` exit 0 for a passing pair and 3 for a measured
miss. Other failures require investigation. Use the [d10 score](benchmark-r21-d10-gate.awk)
in `report/summary.tsv`. The nested `r20/summary.tsv` necessarily says
`INCOMPLETE` because nine cases are absent.

- The collector rebuilds both rows from sealed trials. It checks unique
  launch identities, binary and founder hashes, commands, settings,
  observations, reference, witness, proofs, endpoint owners and charges.
  It freshly replays each verified solution with the supplied executable
  and compares the output with the original replay.
- `r20/stages.tsv` reconciles opening, campaign and terminal charges.
  `r20/crossings.tsv` reports the first receipt reaching each threshold.
  The [bank audit](benchmark-r20-release-banks.pl) checks stage ancestry,
  proof and checkpoint digests, winners and restore counters. `banks.tsv`
  covers stages with receipts. Capped attempts still count in the stage
  charges.
- The pair check requires two verified joint hits with matching settings
  on the pinned schedule and checks each campaign stage against its cap.

Run [the test](benchmark-r21-d10-gate.test.sh) with
`R20_ARCHIVE NEW_DIR` to replay the archived public pair and exercise
synthetic scoring cases without solving a founder. Both archived launches
must reproduce the verified interval [624, 629] and miss the new gate.

## Full public check on the same candidate

The [scope](R21-plan.md) separates experiments on d10 from qualification
of all ten founders. For that second decision run each of d1 through
d9 under the [same public schedule](R20-gate.md) and include the two
sealed d10 directories exactly once in the full report. Reuse the
frozen program and installed binary from the d10 check. The release
runner owns both the CPU masks and the split into cold and repeat.
The commands below show the serial form. Independent CPU groups may
overlap. The [measured schedule](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/panels/validation.sh)
kept each CPU group serial.

~~~bash
set -euo pipefail
runner=$root/program/benchmark-r20-release.sh
validation=$(mktemp -d)
trials=()
for panel in cold repeat; do
    mkdir "$validation/$panel"
    for id in d{1..9}; do
        dir=$validation/$panel/$id
        "$runner" run public "$bin" "$id" "$panel" "$dir"
        trials+=("$dir")
    done
    trials+=("$root/$panel/d10")
done
"$root/program/benchmark-r20-release-banks.pl" "${trials[@]}" >"$validation/banks.tsv"
"$runner" strict public "$validation/report" "${trials[@]}"
~~~

Use the [proof extraction script](benchmark-r21-proofs.py) with
Python 3.11 or later to replay each launch in isolation. For this
extra check use the earlier R20 installed binary as `checker`.
The archived report records the original absolute paths of the sealed
trials. The extracted proofs themselves are portable.

~~~bash
python3 publication/benchmark-r21-proofs.py "$checker" "$validation/report" "$validation/proofs"
(cd "$validation/proofs" && sha256sum --quiet -c SHA256SUMS)
"$bin" verify --certificate "$validation/proofs/cold/d10" \
    --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

Each isolated directory holds only `proof.txt` and `source.pb`.
The extractor requires the solution's lower bound to come from the
certificate and the upper from the literal. It compares the tree
digest with the witness digest and checks both bounds, UA,
observations, reference and proof identity. The strict public report
owns the decision about whether both launches met each record.
