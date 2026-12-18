# Repeated compact exclusions on d10

[benchmark-exclusions.sh](benchmark-exclusions.sh) starts each policy from
the same R7 `deeper/s2/run` checkpoint used in the [R8 comparison](ADAPTIVE.md#d10--what-a-larger-prefix-proves).
Its 954-node prefix accompanies a verified certificate of **613 ≤ optimum ≤ 629**.
The historical global lower bound is **628**. The first new integer for this
continuation is 614. Only 629 could improve on the historical lower bound.
This experiment measures the incremental cost after a common opening. The R7
cost is excluded from all arms.

## Run

~~~bash
R7=$HOME/github/ogi-phylo-results/larch3-banks.eLMNkfgH
BIN=/path/to/larch3
OUT=/path/to/unused-directory
publication/benchmark-exclusions.sh --binary "$BIN" --r7 "$R7" --out "$OUT" \
    --work 200000000000 --verify-work 120000000000 --seconds 6000 \
    --parts 5 --long-scale 5 --cpus 10,12
sha256sum --quiet -c "$OUT"/{pins,outputs}.sha256 "$OUT"/*/s*/files.sha256
~~~

Choose available logical CPUs or omit `--cpus` for a single unpinned worker.
The script assigns whole chains round-robin in the requested order, records
that order in `order.tsv` and records caps in `limits.tsv`. Keep the executable
and scripts fixed during a run. Native calls run with `PATH=/nonexistent`.
Use `--arms long-plain,long-cache` for just the long pair. A fresh directory
and `--long-scale 1` (the default) provide the unscaled control.

| Arm | Processes for search | Exclusion policy | Scale in this example |
|---|---:|---|---:|
| `short-plain` | 5 | `--revalidate` | 1 |
| `short-cache` | 5 | `--leaf-cache` | 1 |
| `long-plain` | 1 | `--revalidate` | 5 |
| `long-cache` | 1 | `--leaf-cache` | 5 |

Each producer runs `certify --resume` with `--branch-bank compact` and
`--branch-percent 100`. Each short call after the first gets the preceding
call's output, including any discovery state. Every producer starts a new
process. Caching implies revalidation and only saves arithmetic inside a
single compact repair sequence. Each new process has to check the opening
leaves again.

The short chain partitions production work, internal verification work
and watchdog seconds independently. The first calls get any remainders,
one unit each. No unused allowance rolls forward. A verified optimum ends
an arm early. The long call receives all three ceilings at once. The native
solver also limits fresh search nodes and pivots. On the larger lease tier
these ceilings start at 1,023 and 65,536 per attempt. `--long-scale 5` asks
for five times those counts in long calls, leaving the work and time caps
intact. Changes of tier, early termination, repairs and repeated intake can
all change actual work. Inspect actual work, `unused_work`, `branch_pivots`,
`branch_nodes` and timeouts before drawing any efficiency conclusion.

## Evidence

- The harness pins the seed's literal, proof and private state by SHA-256.
  It runs a separate `verify --certificate` on the seed and after every
  producer using a new directory containing only `source.pb` and `proof.txt`.
  Each such check gets `--replay-work` and `--replay-seconds` independently.
  The seed check is shared and excluded from all arms.
- Each producer must retain the parent lower bound or improve it. Parent
  proof digest, source, observation and reference identities, tree cost, UA,
  gap, proof version and producer versus verifier agreement are checked.
  The output receipt must agree with producer stdout. A limited search
  with a verified interval is valid. Failed or rejected discovery aborts.
- Inspect `<arm>/s<pass>/` for commands, raw reports, proof-only replay,
  discovery metrics and file hashes. `progress.tsv` lists calls, the
  parent and output state digests, restoration and checkpoint flags.
  A dash means no nonempty state file. `repeated` means that the proof
  and state digests both repeated. An unchanged lower bound can still
  accompany a longer prefix.
- `results.tsv` summarizes each arm. `vs_613` and `vs_628` compare the
  checked endpoint with the opening and historical lower bounds.
  Checkpoint counters describe the last writer. Check `checkpoint_current` in the final discovery report before treating these as saved sizes. An interruption can keep an earlier prefix. Peak bytes is the maximum over
  producers. Work, elapsed nanoseconds and visit counters are sums.
  Keep producer work, internal verification and independent replay
  separate. Branch and exclusion measurements overlap producer work.
  To charge a retrospective winner across arms, include every arm tried.

## Reading the leaf counters

`distinct_leaves` counts fresh closures and accepted opening replays.
`duplicate_leaves` counts successful visits replayed from the solver's
private repair prefix. Together they account for `branch_leaves` plus
`reused_leaves`. This convention tracks visits within repair sequences.
A box checked again in a later process contributes again to the distinct
count. The totals cannot establish how many unique integer boxes occur
across a chain. `repair_leaves` counts all leaves offered for private
replay, even those never reached. `revalidated_leaves` measures accepted
visits through the remapped matrix path and can include cache hits.
`discarded_leaves` counts remapped exclusions that failed.

`replayed_leaf_work` covers accepted replays including decoding and plan
insertion. `duplicate_work` is the corresponding private repair portion.
`leaf_checks` and `leaf_check_work` cover direct exclusion arithmetic,
including failed and tentative checks. `cached_leaves` counts arithmetic
bypasses. `skipped_work` estimates the direct cost avoided on those visits
and `cached_work` meters cache maintenance. Both counters concern the
realized search path. Compare actual work and checked endpoints between
paired arms to assess a speedup. A deeper prefix alone earns no bound.

## Harness test

~~~bash
publication/benchmark-exclusions.test.sh --r7 "$R7"
~~~

The fixture uses the archived opening and a stand-in executable. It checks
cap remainders, process options, private state handoff, isolated replay
inputs, aggregation and rejection of changed proofs, parent hashes and
scales. It produces no new certificates.
