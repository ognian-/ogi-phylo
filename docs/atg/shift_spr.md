# Distant prune and regraft on the ten historical witnesses

**The first complete neighborhood gave no strict gain at any of the ten starts.**
There were 7,680,282 distinct neighbors across these trees. Of these,
32,354 tied the starting price. A further complete scan from each of
2,207 neutral neighbors also gave no improvement. On d8 we separately
checked every two-step path, allowing arbitrary intermediate costs.
Its best price stayed at 2,217.

These statements condition on the [historical witness files](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/natural/results.tsv)
and the same stored-order comb completion as the [connected windows](construct_natural.md)
study. Other zero-cost fan resolutions can expose different moves.
This is a local search result. It supplies no global lower bound.

## How the control works

The [offline driver](shift_spr.py) preserves the named observations and
places the fixed reference at terminal zero. Take the unrooted tree on
these \(n\) terminals including the reference. Every internal vertex has
degree three. At a pivot \(p\) cut off a component \(S\), suppress \(p\)
and splice its other two neighbors together. Subdivide a different
remaining edge with \(p\) and reattach \(S\). We allow either side of
every interior edge to travel, including the side containing the reference.
The reference leaf anchors the root again at readback. Its sequence never
changes.

The [C++ scanner](shift_spr.cpp) precomputes the directed Fitch masks.
If the two sides at an edge of the remaining tree send masks \(A,B\),
let \(F(A,B)\) be their intersection when nonempty and their union
otherwise. The residual tree can have its temporary root anywhere
without changing its parsimony score. The extra cost of attaching the
carried subtree is therefore its own minimum plus

\[
  d(e)=\sum_i [F(A_i,B_i)\cap S_i=\varnothing].
\]

The new total is the old total plus \(d(e_{new})-d(e_{old})\). This
identity uses freely assigned internal states and symmetric unit
changes. Both placements use the same physical move at every site.
On walking the residual tree, only the mask on the traversed side of
an edge needs updating. A lower bound on \(d(e_{new})\) from the
processed words can reject a placement as soon as the permitted cost
is exceeded.

Every nearest-neighbor interchange (NNI) has four encodings as a prune
and regraft. We keep one choice of pivot and carried arm for these,
retaining both destinations. There are \(4(n-2)(n-3)\) raw moves. The
canonicalization removes three copies of each of \(2(n-3)\) NNIs,
leaving \(2(n-3)(2n-7)\) distinct SPR neighbors. For depth we count
the internal vertices crossed from the pivot to the new edge. A single
NNI has depth one. A move of depth six already needs seven vertices
including the pivot along the original path. We call depth six or more
distant.

Input compression drops any column with at most one repeated state
among all terminals. Its exact topology-independent charge is the
number of observed states minus one. Assigning the repeated state to
all internal vertices attains the charge. When all states are unique,
any observed state works. The remaining columns are sorted by
increasing largest allele count, so variable positions tend to
contribute to rejection early. Four bit planes pack each 64-site word.
Worst-case time is quadratic in terminals times the number of words.
The message stack is linear in terminals times words. Storage for the
list of neutral choices can grow quadratically.

## Neutral follow-up

Every selected move triggers another full SPR scan. The ranking cycles
through three orders. The first maximizes the number of sites that
change cost, then the number whose attachment masks change, then depth.
The second prioritizes depth, then mask changes and cost changes.
The third uses a deterministic hash of node IDs. The first pass avoids
repeating a pivot and carried component. If budget remains, enumerate
unvisited neutral moves in index order. This interleaved trial measures
coverage. It does not isolate a causal benefit of one ranking.

| Case | SPR neighbors | Distant | Neutral | Distant neutral | Neutral starts checked | First CPU s | Total CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 233,772 | 219,680 | 196 | 0 | 196 | 0.0784 | 7.8870 |
| d2 | 148,610 | 137,456 | 1,092 | 71 | 1,092 | 0.0065 | 4.7868 |
| d3 | 2,507,472 | 2,458,824 | 13,151 | 6,537 | 15 | 0.4027 | 5.1442 |
| d4 | 4,167,722 | 4,105,304 | 8,309 | 2,162 | 15 | 0.4041 | 5.6649 |
| d5 | 151,710 | 141,864 | 5,539 | 2,729 | 15 | 0.0075 | 0.0744 |
| d6 | 70,490 | 62,528 | 383 | 0 | 383 | 0.0048 | 1.0313 |
| d7 | 42,230 | 36,272 | 27 | 0 | 27 | 0.0105 | 0.1104 |
| d8 | 9,506 | 6,832 | 12 | 0 | 12 | 0.0022 | 0.0098 |
| d9 | 1,260 | 416 | 2 | 0 | 2 | 0.0014 | 0.0017 |
| d10 | 347,510 | 330,792 | 3,643 | 878 | 450 | 0.0158 | 4.7617 |

[Per-case results](../../../ogi-phylo-results/atg-shift.vh99z6DD/spr/results.tsv)
and [ordered scan prefixes](../../../ogi-phylo-results/atg-shift.vh99z6DD/spr/paths.tsv)
include 502,819,246 placements visited across all starts including the
original trees. Second scans can reach the same endpoint via different
paths. Only d1, d2, d6, d7, d8 and d9 exhausted every neutral first step.
In particular d1, d6 and d7 have no neutral distant first move and
also resist every neutral first step followed by an unrestricted SPR.

The ten first scans together used 0.934 CPU seconds. With the neutral
continuations the total was 29.472 CPU seconds. The scanner records
cumulative process CPU at each completed scan. The first charge includes
reading the prepared data and ranking. Peak executable resident memory
reached 11,792 KiB. Timing omits Python history decoding, compression,
independent verification and protobuf emission. The caps were chosen
from timing pilots. Use completed prefixes when matching other search
budgets and keep the accounting scopes explicit.

The work counter sums 64-site mask merges and comparisons for directed
messages, old placements, propagation, candidate attachments and tie
features. A merge that also returns the local cost is one merge.
The first scans used 236,393,195 such operations and all scans used
8,274,425,163. Sorting and control overhead enter CPU time. These
operation counts are specific to this research driver and should not
be added to Larch3 proof or chart units.

## Allowing an initially worse score

A [separate pilot](shift_spr_barrier.py) ranked each of the +1, +2 and
+3 bands independently, then scanned every second destination from the
selected starts. The d8 full trial relaxed the first step completely.
Every regraft has an inverse. Recovering a lower price from an uphill
start gives credit only if it beats the original historical score.

| Case | First moves eligible | Selected | Ordered second steps | CPU s | Original and best |
|---|---:|---:|---:|---:|---:|
| d2, +1 to +3 | 9,315 | 1,350 | 200,623,500 | 6.184 | 493 |
| d3, +1 to +3 | 111,284 | 18 | 45,134,496 | 6.647 | 9,364 |
| d4, +1 to +3 | 80,484 | 18 | 75,018,996 | 8.687 | 14,229 |
| d8, +1 to +3 | 69 | 69 | 655,914 | 0.047 | 2,217 |
| d8, unrestricted | 9,506 | 9,506 | 90,364,036 | 7.204 | 2,217 |

The [additional search](../../../ogi-phylo-results/atg-shift.vh99z6DD/spr/barrier.tsv)
used a separate CPU budget. The d8 unrestricted trial includes the
other d8 paths. All 9,506 first topologies were individually reconstructed,
checked for uniqueness and rescored. The largest first-step price
increase was 354. This result rules out a gain within two SPRs of that
specific starting completion, even through high barriers. It leaves
open a longer coordinated sequence or a different completion. In d3
and d4 most neutral and uphill starts remain untested.

## Verification and reproduction

[Small-tree tests](shift_spr_test.py) literally remove and reinsert each
directed component on random four- through nine-terminal trees. A
four-state Sankoff recurrence checks every destination on one, 63, 64,
65 and 129 sites. The suite also compares full two-step searches
through seven terminals. On the historical inputs Python independently
checks every selected first tree using complete uncompressed bitsets,
including the parity change of each site's cost. It emits and rereads
the first selected neutral tree per dataset, including all named leaves,
the original reference and assigned internal states. Any strict
improvement requires the same physical checks. None arose.

With GCC supporting C++20, NumPy and the saved input and result
directories, run the following from the repository root. Omit
`--rerun` for checks using archived scan traces. Recalculated CPU
times and resident peaks are excluded from equality checks.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD
python3 -B docs/atg/shift_spr_test.py
python3 -B docs/atg/shift_spr.py "$Q" --check --rerun
python3 -B docs/atg/shift_spr_barrier.py "$Q" --check --rerun
~~~
