# How far are the ten historical trees from a local improvement?

All ten [historical upper scores](phase_records_intervals.tsv) survived the new constructive searches. The sources include **one to 43 multifurcations** per tree. Starting from a binary-only menu would skip every one. We therefore tried binary completions and then a separate exact rearrangement experiment. These are local results on specific verified trees. Only the [proof study](construct_records.md) can tighten a global floor.

## Eight layouts and a sparse search

The [native runs](construct_natural.py) start from the previous upper owner's source, with zero ordinary rounds, up to four passes and 1.5 billion proposal units. Each call checks the original observations, reference and score, and independently replays the resulting run. The first pass of `refine` prices eight layouts of the fans. It uses stored order, then deterministic shuffles, with comb and near-balanced reductions. On each it checks all paths of at most two strictly improving NNIs. Each tree reuses ordered subtree messages across layouts. The first pass found no gain on any tree. Total proposal work was 71,796,788 with 15,531 cache hits and 33,285 misses. A separate [cross trial](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/natural/cross.log) added 62,606 crossing evaluations, including repeats across layouts. None improved the score.

The final [native intake](../../src/larch3_joint_construct.cpp) skips columns where every observation equals the fixed reference. Such a column has zero cost on every topology and cannot vote in an interchange. Projection preserves the order of the remaining sites. Traceback runs on the original positions. The [differential run](construct_sparse.py) reproduced all 531 fresh construction decisions, 176 additional crossing decisions and ten historical crossing trials. Every emitted file was byte-identical to its archived counterpart. The ten historical trials fell from **338,507,380 to 120,856,091** proposal units (−64.3%). Maximum tracked allocations fell from **129,963,418 to 48,552,297 bytes** (−62.6%). The extra column scan slightly increased work on the dense synthetic panel, for example 17,493,289 to 17,507,545 for crossings. These comparisons cover the standalone generator, excluding chart admission, certification and process setup.

## Exact connected windows

The [window program](construct_windows.py) retains the fixed reference as a leaf. It resolves every fan into a comb in child order and requires the resulting score to equal the historical score. Enumerate every connected set of $k$ internal vertices. Cutting the boundary produces $k+2$ external arms. Hold these components fixed and permit **every** binary reconnection of their labeled ends. Each arm sends its minimum internal cost and the set of minimizing states at each site. A neighbor outside the set adds one unit. This is exact for unordered unit costs with freely assignable internal labels.

For each site the smallest state set intersecting all arm masks, minus one in cardinality, lower-bounds the connection cost. A connected assignment spanning that many distinct states must change at least that often. The sum can be optimistic because sites may favor incompatible trees. When it meets the incumbent it settles the window. The remaining windows require three steps.

1. Remove columns admitting one state on every arm, and charge one for any remaining column admitting a state on all but one arm. Both costs are independent of the reconnection.
2. Anchor one arm. For each subset of the others, merge pairs of smaller disjoint subtrees and keep the least price for each complete vector of Fitch masks. Equality of the vectors makes future attachment costs identical. Every represented subtree is shared by all sites.
3. Drop nonnegative partial costs already at the incumbent threshold. Compare the remaining complete connections against the original score, including the anchor and fixed costs. The thresholded answer reports a tie for any search with no strict improvement.

The [tests](construct_windows_test.py) compare the bound against exhaustive hitting sets and the dynamic program against independent uncompressed Sankoff calculations on every shape through six arms, including ambiguous masks.

| Internal vertices | Arms | Shapes per window | Windows | Settled by the site floor | Needed DP | Strict gains |
|---:|---:|---:|---:|---:|---:|---:|
| 4 | 6 | 105 | 5,702 | 3,865 | 1,837 | 0 |
| 5 | 7 | 945 | 9,176 | 5,570 | 3,606 | 0 |
| 6 | 8 | 10,395 | 15,729 | 8,606 | 7,123 | 0 |

The 30,607 windows overlap. The absence of gains applies to the chosen comb completions and the tested boundary sizes. It leaves open coordinated changes in distant regions, moves involving more arms, and neutral moves followed by a change of window. A promising next control is to sample equal-price boundary vectors at neighboring windows and measure the score after shifting the window along the tree. Recheck every resulting physical tree independently.

## Reproduction

[Archived inputs and tables](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/natural) · [Paired resource counts](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/sparse/paired.tsv)

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-construct.Ds7nvgQZ
python -B docs/atg/construct_natural.py "$Q" --check
for n in 4 5 6
do
  python -B docs/atg/construct_windows.py "$Q" --size "$n"
done
python -B docs/atg/construct_sparse.py "$Q"
~~~

The three installations under `final`, `release` and `sparse` respectively provided the original refinement, the crossing control and the final sparse run. To price one standalone control, use a fresh output path and the matching binary.

~~~sh
"$Q/release/install/bin/larch3" joint --construct-donor \
  "$Q/natural/d1/run/witness.pb" cross d1-cross.pb 1500000000 1073741824 240000
~~~
