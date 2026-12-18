# R14 · Keeping the direct founder alive

The [R13 comparison](R13-startmat.md) found that a 14-point gain inside an
exchange could still leave its winner two points behind sequential repair.
The new `live` arm measures what a collection of sibling trees adds while
the sequential trajectory continues. The [Startmat study](R14-startmat.md)
reports the large paired runs. These are warm starts from a checked leader.

## Run a paired comparison

Use the same literal tree, single CPU allocation and fresh directories.
The work cap and the search menu are identical for the two arms. The
optional ablation allowance covers a separate post-search measurement.

~~~sh
for arm in single live; do
    extra=()
    if [[ $arm == live ]]; then extra=(--ablation-work 8000000000); fi
    rc=0
    "$L" optimize --refine --source "$TREE" --out "$D/$arm" \
        --threads 1 --founder-arm "$arm" --founder-rounds 6 \
        --founder-work 30000000000 --seconds 3600 --memory-mib 8192 \
        "${extra[@]}" || rc=$?
    [[ $rc == 0 || $rc == 3 ]] || exit "$rc"
done
~~~

`--refine` prices the supplied topology once before repair. With
`--founders`, the native optimizer first runs SPR, then starts the direct
trajectory at the checked incumbent and offers the saved leaders and
scouts to the exchange branch. Controlled arms exclude external donors
and TBR. Existing defaults and the three [R13 arms](R13-startmat.md#design)
remain available.

## What survives between rounds

The [native controller](../src/larch3_production_optimize.cpp) holds two
checked trees. Initially the two trees coincide on a warm start.

1. Advance the direct tree through indexed releases, paid pairs, current
   repairs and wide repairs. Immediately use a cheaper checked literal
   as the next input. Keep its endpoint for the next round regardless
   of the exchange outcome.
2. Freeze the other tree for a complete pass of the same menu. Reuse an
   earlier result when the producer and exact parent bytes agree, including
   flat results. The shared first indexed repair is charged once. A score
   tie alone never merges the jobs.
3. Offer the direct endpoint, the frozen tree and the distinct improved
   siblings for selection. Exchange up to four selected inputs. Keep the
   exchange result as the next frozen parent. A tied result may expose
   a different topology. Stop when both endpoints repeat or a limit
   intervenes.

For publication every verified main-search tree competes on its actual
score including the fixed reference edge. The diagnostic omissions never
enter either trajectory. `witness.pb` remains usable when later jobs reach
a cap. A completed exchange optimizes over its selected grammar only.

## Distinguishing two productions of the same clade

The [exchange dictionary](../src/larch3_plateau_exchange.cpp) ranks leaves
by their names and checks observations and aliases across all inputs.
It interns each parent by the sorted ranks below it and each production by
its full unordered set of interned child clades. Each lookup checks exact
equality. This includes the partition of the complete leaf set below the
reference edge. Reversing siblings or changing internal labels leaves the
partition unchanged.

Start selection with the best checked input. Rank each remaining tree by
the following criteria, in order.

* Number of previously unseen productions at parent sets already covered
  by a selected tree.
* Number of all previously unseen productions, including those opening
  new subtrees.
* Lower literal score, then input order.

Recompute marginal coverage after each addition. Stop after four trees
or when no tree adds a production. The exchange event records the summed
increments as `alternative_partitions` and `marginal_partitions`.
The second count includes the first. Both exclude the initial selected
tree. `parents` lists the selected IDs in exchange order.

The end-of-search census uses the original checked incumbent as its
anchor. `novel_partitions` counts distinct new productions.
`productive_partitions` restricts them to those on a tree cheaper than
the anchor. `retained_partitions` also requires presence on the final
winner. The event fields `introduced_partitions` and
`surviving_partitions` measure each verified tree's contribution relative
to the anchor and winner. These counts can overlap across trees.

## Work and omission checks

At any common work threshold, take the last event whose `work_at` is at
most the threshold. `best_at` is the minimum checked price through that
event. A failed trial consumes work without gaining credit for a quote.
The running cost sums `work`, `publication_work` and `selection_work`.
For a verified exchange, `direct` is the ID of the continuing direct
endpoint. `side` marks additional frozen-parent repairs. A reused job
appears once, at its original charge.

One fifth of `--founder-work` is reserved for the final census. Report
`trajectory.work` and `trajectory.audit_work` separately. Input profiling
and readback have their own `profile_work` meter. Process CPU and elapsed
times include any omission trials. Both trajectories share one wall
deadline with the census, diagnostic work and final publication.

`--ablation-work N` applies only to `live`. The first verified exchange
after a repair round fixes the original list of selected parents. For
each parent, the optimizer reruns the compact exchange on the remaining
list in order. Selection is never repeated. Each checked omission must
score at least the full exchange and at most the cheapest remaining
parent. A positive difference measures that parent's marginal value
for this particular family. Zero can also mean redundancy. Later gains
and individual clade effects require separate measurements.

`ablation.exchange` points to the original event, or zero when no
exchange qualifies. `ablation.steps` records omissions, work and checked
`omit-<id>.pb` trees. `ablation.complete` requires all selected parents
to have a checked omission. Censored steps have no score.
Include `ablation.work` when reporting total experimental cost.

## Small checks

The [production fixture](../tests/topology_certify/production_optimize.cmake)
exercises two eight-leaf trees. On the first tree, both direct prefixes
match through the first four repairs. Three different omissions all
retain the first exchange score of two. The next direct pass reaches
one. On the second tree, mask 52, the first exchange retains four
parents. Removing the direct endpoint raises the score from one to
two. Removing any other parent preserves one. A one-unit diagnostic
cap leaves the primary witness byte-identical.

~~~sh
cmake -DLARCH3="$L" -DTEST_DIR="$D" -P tests/topology_certify/production_optimize.cmake
~~~
