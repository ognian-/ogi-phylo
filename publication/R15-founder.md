# R15 · Protecting the next direct repair

The [R14 live experiment](R14-startmat.md) stopped during verification
of a third-round indexed repair. A sequential control gained two points
on that same parent. The first exchange had also selected a tree whose
every partition already appeared elsewhere in the family.

The native `protected` arm addresses both observations. It reserves work
and time for the direct trajectory and removes exchange inputs that add
no production. A separate continuation experiment follows checked ties.
The [Startmat study](R15-startmat.md) records the inputs and results.
All these controls are opt-in. The normal optimizer defaults are unchanged.

## Reproduce the comparison

Use the same checked literal tree and CPU allocation in each fresh
directory. Exit 3 preserves a checked witness at a limit. The example
uses the native executable alone.

~~~sh
for arm in single live protected; do
    rc=0
    "$L" optimize --source "$TREE" --out "$D/$arm" --threads 1 \
        --refine --founder-arm "$arm" --founder-rounds 6 \
        --founder-work 30000000000 --seconds 3600 --memory-mib 8192 || rc=$?
    [[ $rc == 0 || $rc == 3 ]] || exit "$rc"
done
~~~

The first one-tree exchange checks the minimum assignment on the input
topology. This is a warm comparison. For fresh search, replace
`--refine` with `--founders` and include the SPR stage in the comparison.
Protection begins after intake and any initial exchange of SPR donors.

## Reserve measured cost

The [controller](../src/larch3_production_optimize.cpp) advances the
sequential tree through indexed, pair, current and wide repairs. Each
checked strict win immediately becomes the next input. As in
[R14](R14-founder.md), the exchange branch evaluates several producers
at a frozen parent. Completed jobs may be shared on identical input
bytes. A censored sibling search with no winner leaves the corresponding
direct job open.

For each completed direct cycle, measure its incremental search and
publication work and its elapsed time. If the direct endpoint changed
and another round is allowed, reserve the largest observed direct cycle
in each meter independently. Holding the high-water marks helps when
a recent cycle happened to publish fewer repairs. A flat direct cycle
or the last allowed round releases the reservation.

Only the remainder is available for the frozen jobs, selection and
exchange. The branch gets a separate cancellation deadline. Skip a
repair if its publication allowance is smaller than the largest
observed repair publication. Defer exchange if the balance falls below
the largest observed successful assignment or exchange cost, including
selection. An interrupted sibling consumes its measured work. Release
the reservation before advancing direct again, even if exchange stopped
midway. These forecasts cannot guarantee completion of an unseen job.
Memory, intake work, cooperative cancellation and final publication
remain independent limits.

Read `RESULT.json` as follows.

* `protected_rounds` contains one entry per completed direct cycle.
  `direct` is its endpoint event ID. `work_at` is cumulative search
  work immediately before the frozen jobs. `direct_measured_work` and
  `direct_measured_ns` measure the cycle. `direct_reserve_work` and
  `direct_reserve_ns` are holds. Never add them to incurred work.
* `side_work` includes the actual extra repairs, selection and exchange.
  `disposition` distinguishes a completed pass, deferred work or a
  limit. A round cut short during direct repairs still appears in
  `founders.events` and has no completed-cycle entry.
* Event `work_at` and `best_at` support comparison at common budgets.
  Sum each event's `work`, `publication_work` and `selection_work`.
  The sum equals `trajectory.work`. The 30 billion example permits
  24 billion search units and reserves 6 billion for the final census.
  Report `trajectory.audit_work`, input profiling, CPU and wall time
  separately. Optional `--ablation-work N` covers the original R14
  first-exchange omission experiment on the surviving selected parents.

## Delete only redundant parents

The [exchange dictionary](../src/larch3_plateau_exchange.cpp) associates
each exact production with a bit set of trees containing it. A production
is a named leaf set and its unordered partition into child sets. The
complete root partition counts. Internal genome labels and sibling
order have no effect on this identity.

Start with the same greedy selection of up to four parents as `live`.
Visit selected candidates in reverse admission order, protecting the
cheapest seed. Remove a candidate only if every one of its productions
still has another selected owner. Update the surviving set immediately.
This keeps the union of productions unchanged by induction. It preserves
the attainable optimum of the compact grammar. The surviving order
can still affect which tied traceback the chart publishes.

On a completed selection, `pruned` lists the removed event IDs and
`private_partitions` gives the remaining unique production counts in
`parents` order. Every survivor except the protected seed has at least
one private production. Recompute marginal and alternative partition
counts in surviving admission order. Charge all scans to selection.
Private production counts measure structural availability. A unique
production can have zero immediate score value.

## Follow tied topologies

For each verified exchange after a direct cycle, `direct` refers to
that cycle's sequential endpoint. `tied_direct` compares the checked
totals including the reference edge. If the final census completes,
`different_topology` tests whether any named partition belongs to just
one of the two trees. Select pairs with both flags true and save both
event paths. Check the actual reference contributions separately.

Use `--founder-arm single` to follow each saved tree under identical
limits. The optional `--literal-start` keeps the supplied ordering and
internal assignment. It still pays for the same independent one-tree
exchange. When the input score differs from the minimum on that
topology, the literal continuation is rejected. This option requires
`--refine` and the single arm.

~~~sh
for name in direct exchange; do
    for mode in reassigned literal; do
        flags=()
        if [[ $mode == literal ]]; then flags=(--literal-start); fi
        rc=0
        "$L" optimize --source "$TIES/$name.pb" --out "$D/$name-$mode" \
            --refine --founder-arm single --threads 1 "${flags[@]}" \
            --founder-rounds 3 --founder-work 12000000000 \
            --seconds 3600 --memory-mib 8192 || rc=$?
        [[ $rc == 0 || $rc == 3 ]] || exit "$rc"
    done
done
~~~

Check event 2's parent and `trajectory.literal_start` for the
byte-preserving comparison. A default reassignment can reorder internal
nodes even on an unchanged topology. A fresh call also resets allowances
and the job cache. Record these effects separately before attributing a
later gain to a partition.

## Regression controls

The [exchange test](../tests/larch3_plateau/exchange.cpp) builds four
trees from two independently varying three-tip subtrees. Greedy selection
admits all four. Reverse deletion removes the second, with four private
productions on each remaining tree. The test checks the census against
a duplicate and repeats pruning one unit below its measured cost.

The [optimizer fixture](../tests/topology_certify/production_optimize.cmake)
distinguishes equal-cost exchanges with equal and different topologies.
At 19,000 total work the side exchange hits its cap and direct still
improves from two to one. The fixture also compares both restart modes
at equal assignment cost and rejects a suboptimal literal start.
