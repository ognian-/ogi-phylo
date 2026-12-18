# R17 · Protect the trajectory before testing alternatives

The [native optimizer](../src/larch3_production_optimize.cpp) now gives
a single original tree a reproducible **upper limit on neutral drift**
and a separate chance to reconnect or repair the result. The choices
use tree size, the available budget and checked scores. No historical
tree, tree identifier or target score enters the policy.

## What motivated the limits

The [R5 cold d4 result](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/founder4/fresh-d4/run/optimization/RESULT.json)
reached 14,229 after a leader with 49 full passes and 30 completed drift
pulses. Its early K32 reconnection stalled. Two later K32 calls on the
settled grammar saved a point each, reaching 14,227. The entire
reconnection schedule spent 211,052,520 units. The [R16 first launch](../../ogi-phylo-results/larch3-r16.ukqoVen2/cold/d4/solution/optimization/RESULT.json)
and [repeat](../../ogi-phylo-results/larch3-r16.ukqoVen2/repeat/d4/solution/optimization/RESULT.json)
both allowed 480 seconds of SPR. Their leaders completed 9 and 20
pulses and their final scores differed by five.

The [historical Startmat worker ledger](../../ogi-phylo-results/native-plateau-port.V9eldLOr/startmat-serial-native/LEDGER.jsonl)
records a four-worker leader at 59,431 after 13 pulses. One scout
reached 59,427. In the [R16 repeat](../../ogi-phylo-results/larch3-r16.ukqoVen2/repeat/Startmat/solution/optimization/RESULT.json)
the two-worker leader reached 59,575 before its first pulse and the
protected trajectory recovered 36 points. The historical 59,406 also
used [prepared donors](R13-donors.md). These observations motivate
the new limits. They do not predict a cold score.

## Run and inspect

Use the ordinary installed command with a fresh destination. Reserve
the same CPU mask, memory, seed and both proof allowances for a repeat.

~~~bash
rc=0
"$L" solve --source "$TREE" --out "$OUT" --profile frontier \
    --threads 4 --seed 799403361 --seconds 3600 --memory-mib 16384 || rc=$?
[[ $rc == 0 || $rc == 3 ]] || exit "$rc"
"$L" verify --solution "$OUT" --seconds 600 --memory-mib 16384 \
    --verify-work 120000000000
~~~

The extended schedule requires a single TREE with at least 256 nodes,
an automatic optimizer window of at least 300 seconds, and no
`--refine`, `--donor`, `--tbr-work` or `--tbr-passes`. The time
condition applies after the solve controller allocates search time.
The [solver](../src/larch3_solve_cli.cpp) selects horizon repair for
trees with more than 12,000 **leaves**. The plateau controller uses its
existing deep-tree threshold of more than 12,000 **nodes**. Some deep
trees therefore retain ordinary reconnection.

Read `optimization/RESULT.json` for `settings.frontier_search`,
the actual time and work caps, leader score and owner history.
`optimization/search/LEDGER.jsonl` records each SPR worker's pulse
limit, started and completed drift, full passes, escapes, pair count,
native stop and checked status.

| Automatic search | Leader pulses | SPR window ceiling | Outer reserve ceiling |
|---|---:|---:|---:|
| 256 to 12,000 nodes | 30 | 1,200 s | 180 s |
| Deep with ordinary reconnection | 16 | 1,800 s | 180 s |
| Deep with horizon repair | 16 | 1,800 s | 1,200 s |

After protecting final readback, the optimizer leaves a 26-second
minimum window when possible. It reserves one seventh of the excess
time for reconnection on medium trees, one third for follow-up on deep
trees, subject to the ceilings above. SPR receives three quarters of
the resulting plateau window. The [SPR controller](../src/larch3_plateau_spr.cpp)
can give the leader 84% of the available SPR time after margins.
At most two additional scout waves share the time left. Each scout can
make one neutral pulse. A wave returns checked trees in lane order so
worker completion order cannot choose which offer enters first.

The leader normally checks its pulse limit at the next local plateau
after strict descent. Stagnation, work, memory or time can end a worker
earlier. A pulse has variable cost and a clock stop can occur inside it.
Compare pair counts, stop reasons and checked scores alongside elapsed
time. Identical limits alone do not ensure identical output bytes.

## Spend reconnection work where the menu was incomplete

Medium trees share ten calls and one billion reconnection work units
across the early handoff and all later passes. K32 keeps at most 32
alternative attachment positions on each end of a cut. A stalled
chart owner gets a sweep with no shortlist limit if the shortlist
excluded pairs. The [native scanner](../src/larch3_joint_tbr.cpp) still
prunes by lower bounds for that fixed cut. A strict improvement
returns to the chart, where it must settle before the next descent.

After an owner stall the controller can test retained SPR literals
and the saved leader. A donor starting behind the owner can catch up
by a strict improvement on its own topology. Its saved traceback
then gets one paid continuation at the tied price. The owner stays
unchanged unless a strictly better candidate passes admission.

In `passes[]`, `positions=0` means unrestricted, `continued_offer`
is the one-based previous offer number or zero, and `leader` marks
the explicit saved-leader probe. `attachment_pairs` counts the
combinatorial possibilities, `skipped` counts shortlist exclusions,
and `evaluations` records the actual comparisons. The top-level
`tbr_work` includes the handoff and work consumed by interrupted calls.
Even an unrestricted sweep covers only the current binary refinement.
It cannot establish a global lower bound.

### A small repeat check

The [synthetic control](../../ogi-phylo-results/larch3-r17.beSc2vA4/paired/)
has 256 nodes and 128 named tips covering all eight binary patterns at
three sites. Two independent solves on CPU 12 used the R17 pilot
`91ffd2cde2fcc70d7a9a6657e7ddf856e636d04f20387efc52ed9df0a6b20332`
and one worker each. Both solved and independently verified 7 with
actual UA 0. The leaders stopped after 12 unproductive pulses. Each
of the two scout waves completed one pulse. The owner K32 pass made
1,056 evaluations and reported 2,013 skipped pairs. Removing the
shortlist raised evaluations to 3,069 with no gain. Each solve spent
255,366 cumulative reconnection units.

The [first](../../ogi-phylo-results/larch3-r17.beSc2vA4/paired/basic/optimization/RESULT.json)
and [second](../../ogi-phylo-results/larch3-r17.beSc2vA4/paired/repeat/optimization/RESULT.json)
optimizer receipts agreed after excluding wall and publication-reserve
nanoseconds. Witnesses matched byte for byte. Timing fields changed the
proof hashes. Both independent replays matched their own solve results.
This fixture exercises the shortlist fallback and early stopping. It
does not test the predictive ranking or a large-tree clock limit.

## Measure which rules the direct path recovered

The large-tree horizon keeps the [R16 direct-first schedule](R16-founder.md).
The direct chain receives 24 billion units and up to six rounds of
indexed, pair, current and wide repair. The final census has six
billion units. A separate twelve billion pays for screening, assignment
and matched literal and normalized donor continuations. All share the
wall deadline. An interrupted direct path can leave no donor trial.

For `family.selection=direct_overlap`, let \(P(T)\) be the exact
named child partitions in tree \(T\). Let \(S\) be the initial owner,
\(D\) the end of direct repair and \(C\) a candidate. Compute

\[
 A=P(D)\setminus P(S),\qquad B=P(C)\setminus P(S).
\]

* Require at least one member of \(B\setminus A\). The candidate must
  retain an option the direct endpoint lacks.
* Reject a starting deficit greater than the gain through the first
  three direct producers. Rank survivors by lowest checked total.
* Break ties by largest \(|A\cap B|/|A\cup B|\), then input order.
  The fraction asks whether direct repair independently recovered some
  of the candidate's new partitions. Repeated neutral resolutions can
  still affect it.

The [exact census](../src/larch3_plateau_exchange.cpp) includes the
direct endpoint. Read \(|A|\) from `family.direct_novel`, \(|B|\)
from `inputs[].novel_partitions` and the intersection from
`inputs[].direct_overlap`. The former private-rule forecast remains
diagnostic in this mode. Explicit warm horizon experiments retain
`private_forecast` selection for comparison. With only two distinct
trees, the difference in private rule counts equals the difference
in total rule counts. [R16](R16-startmat.md) found that this could
favor a worse continuation.

This is a post-direct decision. A forecasting experiment must freeze
the direct observation window before observing any donor outcomes.
Compare both representations at equal producer counts, include all
screening work, and separately require improvement over the best
checked direct endpoint. Incomplete paths remain censored.

## Remove the excess publication reserve

For layout cost \(L\) and one-pass node-site count \(N\), the
[publication check](../src/larch3_plateau_pairs.cpp) now admits a
transition journal at \(L+2N\). One pass assigns and records the
changes. Scattering the records needs no further DP. A separate
verifier still recomputes the full assignment. Conventional two-pass
emission requires \(L+3N\). The meter continues to charge observed
cells and checks all literal observations, total and actual UA.

The [R16 late literal example](benchmark-r16-startmat-cap.tsv) had
\(L=480{,}471\) and \(N=678{,}283{,}578\). Its 1,799,710,474-unit
publication allowance after reserving 500 million for search covers the
measured 1,357,047,627 units. The former admission rule required
2,035,331,205. The [native regression](../tests/larch3_plateau/producers.cpp)
prices the same repair in both modes, reruns each with exactly its
measured cost and checks rejection with one unit less.

## Read the two panels offline

The [trajectory summary](benchmark-r17-optimizer.sh) uses Bash, core Perl
and the adjacent [release pins](benchmark-r17-release.tsv). It reads
only the archived receipts and ledgers. Run it at any stage of the gate.

~~~bash
E=$HOME/github/ogi-phylo-results/larch3-r17.beSc2vA4
out=$(mktemp -d)
publication/benchmark-r17-optimizer.sh "$E" > "$out/optimizer.tsv"
cmp publication/R17-optimizer.tsv "$out/optimizer.tsv"
~~~

Each of the 22 rows identifies its panel, case and trial. A dash means
unavailable. `pending` can include finished SPR workers, `optimizer_done`
has a checked optimizer result while solve continues, and
`closed_early` or `no_optimization` records a skipped search. Tree scores
include the actual UA. Compare `optimizer_tree` with `solution_tree`
and the possibly stronger `solution_upper`. The `match` replay flag
requires a recorded zero exit and byte equality with the solution receipt.
The [release driver](benchmark-r17-release.sh) performs full validation.

* `leader_drift` counts completed pulses. `pulse_cap` means the worker
  used its allowance. `stagnation` means patience expired earlier.
  The worker totals include all logged attempts. The script checks
  that widths never exceeded four and no width retry occurred.
  `spr_width_ns` sums width times wall time across overlapping workers.
  It estimates reserved capacity. Pair counts and strict move counts
  measure search activity separately from score improvement.
* `tbr_work` includes the handoff and any unitemized work. Logged pass
  counts exclude the handoff. Strict proposal counts and checked score
  gains include it.
* `trajectory_work` must equal direct plus family work and the sum of
  search, selection and publication charges. Screening is part of
  family work. Auditing is separate. `direct_gain` measures improvement
  over the starting incumbent and `family_gain` measures any further
  improvement over the best direct tree. Only completed donor paths
  receive matched horizon scores.
