# Constructing ordered continuations from a binary witness

The [temporal bank](../../src/larch3_joint_temporal.hpp) now returns both ordered trees and the moves leading to them. Its input is a fully resolved binary witness with a fixed reference edge. Each nearest-neighbor interchange (NNI) replaces a parent with `(stay,(swap,sibling))`. The two children called `stay` and `swap` previously formed a group. The implementation uses the same directed Fitch messages and exterior costs as the [quartet forecaster](phase_scale.md).

## Three menus of moves

* **Ordered** takes the first highest-gain eligible move, followed by its first highest-gain eligible successor. It follows the original nomination quotas, debit limits, site order and child order.
* **Lookahead** prices the first best reply after each tied highest-gain eligible move. It emits the earliest path attaining the lowest terminal price.
* **Wide** prices every strictly improving first NNI. For each, the reply is the best strictly improving NNI or a stop. A profitable path can start by releasing an edge of debit zero or more than five, or by accepting a smaller immediate gain. The scan considers both internal child edges before descending left. At each edge the left grandchild joins the sibling first. Tied terminal prices take the first path in that order.

The wide price is the exact minimum over paths of at most two strictly improving NNIs on the supplied binary tree. A neutral or uphill first move can expose other continuations. Recombination within the grammar can expose other trees too. The minimum over these NNI paths grants no global lower bound.

All three modes can return an unchanged witness. When enabled on ordered or lookahead, the deeper fallback on a first-round stall leaves the first tree unchanged and may apply one later move. The native donor interface uses the original shallow nomination for its binary controls. Both tie policies evaluate the same set of terminal prices, including the minimum, maximum and sum. Their actual selected trees can differ. The wide summary covers all improving first choices and `ties` still counts only immediate maxima.

The [implementation](../../src/larch3_joint_temporal.cpp) rebuilds the affected path through the same subtree cache, checks the selected prices against the root Fitch calculation and emits ordered child pairs in bottom-up order. Move descriptors refer to the current numbering. The second refers to the first emitted tree. The API clears the output on any failure, including a partial pass that hits its work or memory cap. The [regression tests](../../tests/topology_certify/temporal.cpp) exercise tied outcomes, fallback, free exchanges, caller-owned memory limits and retries at every work cutoff on a small tree.

## Independent checks

The [native harness](construct_temporal.cpp) runs each policy from a separate bank on each alignment, returning both complete trees and every move. The [checker](construct_temporal.py) validates each ordered tree, applies the recorded moves independently, and requires exact agreement with the emitted trees. It recomputes each price by four-state Sankoff and checks each release debit by flattening the old group. For ordered and lookahead it cross-checks the [previously installed forecaster](../../../ogi-phylo-results/atg-directed.LnrCh2No/final/install/bin/larch3). For wide it explicitly enumerates the strictly improving NNI neighborhood at each step and compares the selected trees, traversal index, reply count, tie count and terminal range and sum.

We used two sets of previously studied inputs.

1. The [six-tip refinements](phase_forecast_cli.md) have 945 binary shapes, both orientations and twelve alignments covering biallelic, four-base and ambiguous observations. The same depth escalation option was enabled for comparison with that study. The original and reversed orientations are counted separately.
2. The [historical batches](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/batches/manifest.json) contain distinct ordered binary trees after four pure jobs. A word represents a possible arrival and continuation within a founder. All words receive equal weight here. These are hypothetical trees from the previous panels, including unrealized arrivals. No unresolved ternary enters this test. The donor controls use shallow nomination.

All 75,657 paths over 25,219 trees passed the checks. The [summary](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/temporal/summary.tsv) totals the terminal price of each word. Counts in parentheses report words strictly cheaper than in the preceding column. Each comparison here uses a fixed menu of starting trees with no time cutoff.

| Inputs | Words | Start | Ordered | Lookahead | Wide |
|---|---:|---:|---:|---:|---:|
| Six tips | 11,340 | 1,660,238 | 1,627,834 | 1,627,156 (355) | 1,599,682 (7,902) |
| Six tips reversed | 11,340 | 1,660,238 | 1,627,855 | 1,627,156 (372) | 1,599,682 (7,902) |
| Historical | 2,539 | 850,298 | 830,020 | 829,718 (124) | 821,706 (1,889) |

On the 272 historical batches, tie lookahead gained 302 points in 76 batches. Widening both actions gained another 8,012 in 263 batches. The bank charged 6,944,803 / 6,949,852 / 20,847,818 units including preparation, with peak tracked allocations of 345,742 / 345,742 / 1,780,063 bytes. These are native work counters and tracked buffers. Process startup, independent checks and donor integration cost are outside these numbers. The six-tip orientations share one bank per alignment and policy. Their batch work in the summary is shared and counts once.

## What makes a reversal?

Of the 1,889 [historical words](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/temporal/words.tsv) with a better final score under wide, 657 had a cheaper first tree, 669 the same first score and 563 a costlier first tree. Those last 563 conceded 1,213 points initially and gained 1,869 at the end. For instance, on word 2 (zero-based) of `7719312/test-029`, both shallow policies take 300 → 295 → 292. Wide takes 300 → 299 → 279.

Traversal order can select a costly first action even when a cheaper one leads to the same optimum. We therefore [audited all strict paths](construct_temporal_paths.py) in the historical panel on a single common NNI menu. The first control allows every tied best first gain, followed by its best reply. The second keeps all first gains at least as large as shallow lookahead's first gain. Both controls use all strict replies, with a stop available.

| First actions kept | Terminal total | Excess over wide | Words with excess | Batches with excess |
|---|---:|---:|---:|---:|
| Every maximum strict NNI gain | 823,046 | 1,340 | 535 | 181 |
| Gain at least as large as shallow lookahead | 822,549 | 843 | 347 | 141 |
| All positive gains | 821,706 | 0 | 0 | 0 |

This distinction matters even in the example above. A path through 293 also reaches 279. Of the 563 observed reversals, only 347 **require** a lower initial gain than shallow lookahead to reach the best terminal score. On word 2 of `7719307/test-015` the best immediate price of 264 from a start of 268 leaves a terminal price of 262. Reaching 252 requires paying at least 267 on the first tree. The [path records](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/temporal/paths.tsv) contain the minimum required concession for every word.

## Testing a cheaper search

We also [replayed](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/temporal/band.log) the strict menu keeping all positive first gains within a specified distance of the maximum. Each retained first move requires one scan for the best reply. These counts describe the search space. They omit the initial pass, differences between reply costs and cache effects.

| Allowed deficit in first gain | Reply scans | Excess over wide | Words missing optimum | Largest loss |
|---|---:|---:|---:|---:|
| 0 | 3,385 | 1,340 | 535 | 10 |
| 1 | 5,558 | 780 | 313 | 10 |
| 2 | 8,531 | 450 | 184 | 10 |
| 3 | 12,068 | 218 | 91 | 7 |
| 4 | 15,699 | 94 | 38 | 7 |
| All | 24,153 | 0 | 0 | 0 |

A three-point allowance recovers 1,122 of the 1,340 points left by the greedy control with half of the full reply scans. This supplies a concrete next test for temporal discovery. Price the near-best starts directly, reserve a fixed number of reply scans for excluded starts and compare nomination by temporal features against uniform sampling and best remaining immediate gain. Measure the excess recovered on fresh founders and charge actual work in the shared grammar. These retrospective totals estimate available improvements on a fixed set of trees. They establish neither full optimizer gains nor new certified records.

## Replay

Run from the repository root in the ATG Python environment. Supply a configured public build with `compile_commands.json` and built libogi archives. The first command recompiles the harness and checks each input and output digest with the [batch records](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/temporal/calls.tsv) before recomputing the aggregates. The next reruns all independent checks with the archived harness and previous binary. The last replays the common-menu controls.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-construct.Ds7nvgQZ
OLD=../ogi-phylo-results/atg-directed.LnrCh2No/final/install/bin/larch3
python -B docs/atg/construct_temporal_report.py "$Q" --check --rebuild /tmp/larch-ab/public
python -B docs/atg/construct_temporal.py "$Q" "$OLD" --workers 2 --check
python -B docs/atg/construct_temporal_paths.py "$Q" --workers 2 --check
```

For a fresh archive beneath `../ogi-phylo-results/`, run the path checker `construct_temporal.py` first with `--build /tmp/larch-ab/public`, followed by the report and common-menu scripts. Omit `--check` when creating files in the new directory.
