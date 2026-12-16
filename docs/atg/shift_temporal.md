# Which first exchanges deserve a full reply scan?

On 64 freshly generated binary witnesses, the native `band` selector reached the exhaustive two-step score on **every witness**. It used 393 full reply scans instead of 631. Pricing and reconstructing the paths consumed 21.7% fewer native units. Including physical donor intake, traceback and checked publication reduced the saving to 2.6%. One equal-price choice changed the named topology and its subsequent trajectory.

## The native selector

The [earlier audit](construct_temporal.md) found that 535 of 2,539 historical trees required sacrificing immediate gain to reach their best price after two strictly improving nearest-neighbor interchanges (NNIs). The [new kernel](../../src/larch3_joint_temporal.cpp) first prices all improving NNIs on the input. It keeps first actions whose gain is within three points of the maximum. All four policies use the same best strict reply, with stopping allowed.

| `--construct` | How the policy spends the two extra scans |
|---|---|
| `band-only` | Spends neither |
| `band-direct` | Highest immediate gains among excluded starts |
| `band-uniform` | Two excluded starts sampled without replacement by a fixed seeded reservoir |
| `band` | Highest combined gain from the first move and its best strict adjacent reply |
| `wide` | Reference policy which scans every improving first move |

The reserved scans apply only when excluded starts exist. With at most two exclusions all three reserve policies scan them all. For more exclusions the adjacent policy tests each by the directed Fitch messages on at most four incident edges. For example, after `((a,b),c) → (a,(b,c))`, messages for `(b,c)` and the exterior joined to `a` suffice to reprice the edges into `a`, `b`, `c` and the enclosing group. The newly inserted central edge could only undo the exchange or reach the other resolution of the original quartet. A strict improvement there was already available directly.

This is a local forecast of a next action. Changes to a conditional message can still propagate farther. Every selected start receives a complete reply scan across the tree, including distant responses. Ties throughout follow the original traversal. The [API](../../src/larch3_joint_temporal.hpp) counts all eligible starts as `offers`, the full reply scans as `scans`, the extra ones as `reserved` and incident quartets priced for nomination as `local_checks`. The chosen index refers to the original strict menu. Search and message construction use the same work and memory limits as the other policies.

## Registered comparison

The [plan](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/plan.json) was pinned in the [panel registration](../../../ogi-phylo-results/atg-shift.vh99z6DD/panel/start.json) before acquisition. Each founder contributed its fixed hold action after four pure jobs, seed 7719314. All 64 were binary, all improved and none hit a limit. The earlier 272 alignments supply 2,539 hypothetical distinct ordered arrivals. They informed the choice of three and are analyzed separately. Each word has unit weight within a panel. Only the fresh panel has a single observation per founder.

The [summary](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/summary.tsv) adds exact terminal scores and counts trees strictly worse than exhaustive `wide`. Work includes preparation, pricing and both reconstructions with one bank per alignment and policy. A bank is shared between historical words within the same alignment. Peak bytes count tracked allocations within that driver.

| Panel | Selector | Terminal sum | Excess | Misses | Full scans | Native units | Peak bytes |
|---|---|---:|---:|---:|---:|---:|---:|
| Fresh | wide | 20,280 | 0 | 0 | 631 | 709,213 | 105,497 |
| Fresh | band-only | 20,296 | 16 | 5 | 296 | 472,413 | 72,785 |
| Fresh | band-direct | 20,294 | 14 | 4 | 393 | 546,416 | 73,146 |
| Fresh | band-uniform | 20,288 | 8 | 4 | 393 | 546,531 | 73,146 |
| Fresh | band | 20,280 | 0 | 0 | 393 | 554,993 | 73,146 |
| Historical | wide | 821,706 | 0 | 0 | 24,153 | 20,847,818 | 1,780,063 |
| Historical | band-only | 821,924 | 218 | 91 | 12,068 | 12,462,922 | 1,165,847 |
| Historical | band-direct | 821,753 | 47 | 23 | 15,749 | 15,129,350 | 1,165,539 |
| Historical | band-uniform | 821,836 | 130 | 54 | 15,749 | 15,151,418 | 1,165,539 |
| Historical | band | 821,707 | 1 | 1 | 15,749 | 15,531,663 | 1,165,887 |

The fresh comparison used 97 reserved scans apiece. The adjacent selector recovered all 16 points missed without a reserve by inspecting 904 incident quartets. Compared separately with direct and uniform it won on four founders each with no losses. This is a small number of informative comparisons. The uniform control uses a single reproducible draw per input. Matching scans leaves different pricing and cache costs.

The single historical miss is `7719311/test-035`, word 2. A first move from 301 to 300 had no profitable adjacent reply. A farther exchange reached 294. The selected path reached 295. The [exception trace](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/replay.log) shows every immediate, adjacent and full price for this case. A natural extension is to follow a changed directed message one more edge and stop propagation when the mask is unchanged. The additional work and its effect on the choice among tied paths should be measured separately.

The public [physical check](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/physical.tsv) issued 320 standalone requests. Each returned a binary donor preserving the observations with the independently checked terminal score. The `wide` and `band` calls cost 5,966,826 and 5,813,189 units respectively with peak 521,360 bytes for each policy. These are complete donor costs, including pricing. No grammar admission or proof work is included.

## An equal-price choice with a delayed effect

This follow-up is exploratory. The one pair with different donor bytes, `test-018`, was selected after examining the fresh data. The `wide` path ran 273 → 271 → 265. The `band` path ran 273 → 269 → 265. The two rooted clade sets had a symmetric difference of four both before and after admission. Each started with an independently verified interval [185, 265].

We restarted the two admitted grammars separately, seed 788039, unguided, with four two-job slices and the [clock experiment's budgets](shift_policy_plan.py). After the eighth job we bought a fresh proof for each final owner. All checkpoints and receipts were replayed. The table shows scores after each pair of jobs. Total work includes the proposal, admission, restart, search, terminal reproof and internal verification. External replay work is separate. The same admission is included in each timing comparison.

| Schedule | Donor | 2 | 4 | 6 | 8 | Terminal proof | Total native work |
|---|---|---:|---:|---:|---:|---|---:|
| [Ordinary](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/tie/results.tsv) | wide | 263 | 262 | 261 | 261 | [185, 261] | 18,171,805 |
| Ordinary | band | 262 | 262 | 260 | 258 | [185, 258] | 18,291,863 |
| [Advance](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/tie/results-advance.tsv) | wide | 249 | 246 | 244 | 244 | [186, 244] | 161,209,996 |
| Advance | band | 248 | 245 | 244 | 244 | [186, 244] | 153,200,753 |

At four ordinary jobs both scores were 262. The next pair ran pure and paid on the wide branch, repair and paid at greater depth on the band branch. After eight jobs the two trees differed by 16 clades. [Delaying](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/tie/results-delay.tsv) or [omitting](../../../ogi-phylo-results/atg-shift.vh99z6DD/temporal/tie/results-omit.tsv) the paths producer gave the same trajectories as ordinary because the ordinary branches never reached it. Advancing paths yielded identical final named topology with different child orders at much greater cost. The score tie at admission therefore masked a structural choice whose effect depended on the later schedule. All intervals concern one synthetic founder. The selector grants no lower bound.

## Reproduction

The [independent audit](shift_temporal.py) enumerates candidate and reply trees by direct rotation, recomputes four-state Sankoff scores and verifies the winner, both moves, their release costs, tie summaries and reserve decisions. It checks all 13,015 trajectories from the [driver](shift_temporal.cpp). A [separate rebuild](shift_temporal_replay.py) compares all 1,680 batch digests and tests another 360 paths with multi-state and ambiguous masks through 1,025 sites. The [native tests](../../tests/topology_certify/temporal.cpp) include retries on budget cuts. The [public regression](../../tests/topology_certify/window_cli.py) checks concrete donors and the producer clock.

Run from the repository root with the archived ATG environment. The build argument names a configured public build with compilation commands and built libogi libraries. The driver is rebuilt in a temporary directory. The report regenerates each physical donor into temporary storage. The last loop checks saved calls, trajectories and receipt ownership.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD
python -B docs/atg/shift_temporal_replay.py "$Q" /tmp/larch-ab/public
python -B docs/atg/shift_temporal.py "$Q" --workers 2 --check
python -B docs/atg/shift_temporal_report.py "$Q" --engine "$Q/band/install/bin/larch3" --check
for schedule in ordinary advance delay omit
do
  python -B docs/atg/shift_temporal_tie.py "$Q" --timing "$schedule" --check
done
~~~
