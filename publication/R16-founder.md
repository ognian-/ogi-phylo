# R16 · Forecast a founder's next repairs

[R15](R15-startmat.md) found a one-point lead between tied trees that
reversed when their original bytes were preserved. Both leads disappeared
after five producer calls. The new `horizon` arm fixes the comparison
point in advance. It runs the direct chain first and gives one distinct
family a separate allowance only after screening the starting trees.
The [Startmat study](R16-startmat.md) compares these forecasts against
held continuations.

## Run a warm comparison

Use the same literal input, direct work limit and number of rounds for
the single control and the horizon treatment. The following example
uses the original starting bytes and measures three repair calls.

~~~bash
for arm in single horizon; do
    flags=()
    if [[ $arm == horizon ]]; then
        flags=(--donor "$OTHER" --family-work 12000000000 --founder-horizon 3)
    fi
    rc=0
    "$L" optimize --refine --source "$TREE" --out "$D/$arm" \
        --literal-start --threads 1 --founder-arm "$arm" \
        --founder-work 12000000000 --founder-rounds 1 \
        --seconds 3600 --memory-mib 8192 "${flags[@]}" || rc=$?
    [[ $rc == 0 || $rc == 3 ]] || exit "$rc"
done
~~~

Each input must be a literal tree. The warm horizon arm accepts one
to six donors with matching observations, names and reference. Remove
`--literal-start` on both arms to use normalized source assignments.
In both modes the optimizer pays for a one-tree exchange on the source.
Literal mode requires equality between the supplied score and the
minimum assignment score on that topology. A donor undergoes the same
check before paired repairs. The ordinary single control takes no
donors.

## Keep the direct budget intact

The [controller](../src/larch3_production_optimize.cpp) copies and
profiles supplied trees at intake. It holds them out of the direct
trajectory, including the early compact exchange ordinarily used with
large donor inputs. Direct repair runs indexed, pairs, current and wide
in order. Each verified strict improvement immediately becomes the
parent for the next job. The controller advances through the requested
rounds or a flat cycle before considering additional families.

* One fifth of `--founder-work` pays for the final census. The remainder
  covers the entire direct search, including assignment and publication.
  At 12 billion units this gives direct repair 9.6 billion.
* `--family-work` adds a separate allowance, default 12 billion. No
  unused direct work flows into it. If the direct search hits a hard
  cap before completing a cycle, no family search starts.
* All operations share the wall deadline and memory ceiling. Input
  profiling, SPR and final readback have separate accounting. A
  matched direct work allowance does not equalize elapsed time.
* A round limit can return exit 3 with a checked original trajectory
  and a complete paired comparison. Inspect the event statuses and
  `family.stop` to distinguish limits.

## Nominate from the starting panel

The [partition census](../src/larch3_plateau_exchange.cpp) interns
complete child partitions on named leaf sets, including the partition
at the root below the reference edge. It tests equality of all members
after lookup. Each rule has a bit mask of owners. Two inputs represent
the same topology exactly when every partition agrees. Repeated
serializations of one topology count as one owner for privacy.

Let \(u_i\) count rules unique to topology \(i\) among the frozen inputs.
Let \(s_i\) be its checked starting score including the reference edge,
and let \(0\) denote the direct start. The nomination score is

\[
q_i = \max\{0,\ u_i-u_0+2(s_0-s_i)\}.
\]

The candidate must supply a new partition relative to the direct start.
Select the largest positive score, breaking exact ties by input order.
The coefficient two is an exploratory choice. The
[previous scout pair](R15-startmat.md#a-separate-scout-pair) differed by
two private rules and one point after the third repair. This scale
requires held testing. The score is a ranking in rule units.

With just two different topologies, subtracting private counts cancels
all common rules. The result is simply the difference in total internal
partition counts. Two equally priced, fully binary trees therefore
cannot trigger this rule. With three or more distinct families, a
third topology can explain one candidate's apparent novelty. Keep the
candidate panel fixed when comparing nomination scores.

Screening uses only starting literals. It never uses the direct endpoint
or any horizon outcome. The printed input events follow direct repair
in the log. An externally supplied cheaper tree can win on intake alone.
Report its starting advantage separately when crediting new search.

## Follow both representations

The nominated literal is repriced on its own topology. If normalization
changes its total, `family.stop` is `unequal_assignment`. The improved
assignment can still compete for publication. Otherwise the remaining
family allowance is divided equally between two independent branches.

1. Resume the nominee's original bytes.
2. Resume the normalized assignment produced by the one-tree exchange.

Each branch starts with its own event and executes the same first
`--founder-horizon` producers. Values 1 through 4 are supported and
the default is 3. The work and wall leases are equal at issuance and
neither branch can borrow spare work from the other. Even identical
literals pay for both trajectories. A checked strict improvement
remains eligible for publication if the next job is censored.
Incomplete paths have no matched-horizon score credit.

Compare literal outcomes with literal controls and normalized outcomes
with normalized controls. A different restart can change internal
assignments and traversal order together. Distinguishing those effects
requires an additional experiment. Use the direct score at the same
producer count for the forecast test. Use the best independently
verified tree over all charged work for optimization.

## Read the native receipt

| Field in `RESULT.json` | Interpretation |
|---|---|
| `family.direct_start`, `direct`, `endpoint` | Event IDs at the start, measured horizon and end of the direct chain |
| `family.direct_total`, `direct_horizon_work` | Checked score and work through the direct horizon, including assignment |
| `family.endpoint_total`, `direct_work` | Full direct result and charges |
| `family.inputs` | Starting IDs, totals, reference costs, topology differences, private and new rules, forecasts |
| `family.nominee`, `assignment` | Original and normalized event IDs, zero when unavailable |
| `family.literal`, `normalized` | Completion, calls, work and, for attempted paths, event IDs and last checked score |
| `family.screen_work`, `lease`, `work` | Screening cost, per-branch allowance and total additional work |
| `trajectory.work`, `audit_work` | Direct plus family work, and the separately metered final census |

Use `direct_measured` and `screened` before reading the corresponding
measurements. The last donor event carries the selection charge.
For a complete comparison sum that charge, the nominee's assignment
cost and both branch costs to recover `family.work`. The cumulative
`founders.events[].work_at` includes every producer, publication and
selection charge exactly once. Donors enter as independent roots.
The paired events have `side=true` and retain the last direct round
number. Use the branch's `first` event ID and `calls` to align its jobs.

## Cold starts and checks

Use `optimize --founders --founder-arm horizon` without `--refine`,
`--literal-start` or supplied donors to generate a portfolio from
SPR. The plateau winner opens direct repair. The saved leader and
scouts supply candidate families, with no external input or guarantee
of statistical independence. This comparison spends SPR time before
the direct and paired jobs. A short run may never reach nomination.

The long `solve --profile frontier` controller can select this path on
large trees. The [cold d4 reconstruction](RECONSTRUCTION.md#what-the-runs-tell-us)
used two successful K32 reconnections after SPR. Keep that opportunity
on smaller inputs. The controlled horizon arm does not run K32.

The [exchange test](../tests/larch3_plateau/exchange.cpp) checks
multi-family privacy with duplicate trees. The [optimizer tests](../tests/topology_certify/production_optimize.cmake)
compare every direct work and score checkpoint to the standalone
control, test a repeated topology, isolate paired budgets and exercise
cold SPR, malformed options and hard stops. On a separate 33,039-tip
Startmat check a cheaper 59,475 donor was withheld when a tiny limit
stopped the 59,487 source before assignment. Both the single control
and horizon returned the original source bytes.
