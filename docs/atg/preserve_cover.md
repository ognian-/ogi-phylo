# Exact transfers around a stale score assignment

On d10 the earlier branch search and a small transfer search produce
different challengers. In the 586,528-row **final** snapshot, two of
64 older branch assignments and 21 of 64 transfer assignments survive,
with no overlap. All 23 have score 625, including the fixed base of 375.
The separate 577,814-row **target4** snapshot excludes both entire panels.
This establishes feasibility on final. Excluding two finite panels leaves
feasibility open on target4. These are assignments of excess and occurrence
variables. No tree or new lower certificate follows from this experiment.

## Search

Start at each of the six old cap-r0 score-624 assignments. Keep all 774
occurrence coordinates fixed. To reach 625 remove d site units and add
d+1, for d from zero to two. The removed and added sites are disjoint.
Repeated units are allowed. Sort deletions and try every positive donor
multiset of the requested size.

For a signed inequality with starting slack s, discard it during the
search if s is at least d times its largest site coefficient. Site
coefficients are nonnegative. Every remaining violated row must receive
a positive contribution from at least one future addition. Branch over
the first such site in ascending order, banning earlier siblings on that
path. This partitions completions even when two additions pay the same
row. At the final addition each failure identifies another mandatory
support. Intersect the live candidate bitset with it and continue until
exhausted. The [C++ helper](preserve_cover.cpp) caches these supports
and moves recently failed inequalities forward. The [driver](preserve_cover.py)
independently reevaluates every output on the full integer matrix.

On join3, no immediate increment worked. Exhausting one deletion and two
additions found six distinct assignments. Two deletions and three
additions brought the union to 80 across all six origins. No origin hit
its 128-result cap. The first 64 unique vectors went to POINTS2 in
deterministic search order. The [run](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/cover/masked.log)
took 14.89 seconds including loading an existing sparse matrix. A pilot
using the first two origins for the deepest step gave 48 distinct vectors,
the same prefix of the 64. Its first deep search tried 60,282,921 final
placements. Mask intersection reduced that count to 12,170,450 with the
same 24 results.

| Snapshot | Rows | Branch panel passing | Transfer panel passing | Distinct passing |
|---|---:|---:|---:|---:|
| target0 | 568,469 | 51/64 | 36/48 | 82 |
| target1 | 570,346 | 2/64 | 16/48 | 18 |
| final | 586,528 | 2/64 | 21/64 | 23 |
| target4 | 577,814 | 0/64 | 0/64 | 0 |

Panels were used for further constraint generation. This is a development
sequence with changing banks and dependent samples. The practical signal
is the number of **additional** replacements after testing the earlier
panel. A direct increment alone would have missed the entire join3 panel.

## Recheck

[Archive](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/cover) ·
[23 exact vectors](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/cover/final.points) ·
[Final audit](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/cover/final.log) ·
[Target4 audit](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/cover/target4.log)

The append checker verifies the earlier support prefix and right sides,
rebuilds the extra incidence matrix and recomputes all new parity cuts.
The tests compare complete small searches with explicit multiset enumeration.

~~~sh
T=$(realpath ../ogi-phylo-results/atg-preserve.NpNf9xFy)
G=$T/growth
C=$(mktemp -d "$T/cover-check.XXXXXXXX")
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
python -B docs/atg/preserve_cover_test.py
g++ -O3 -std=c++20 -Wall -Wextra -shared -fPIC docs/atg/preserve_cover.cpp -o "$C/fast.so"
python -B docs/atg/preserve_cover.py "$C" "$G/join3" "$T/branch/cap-r0.points" "$C/masked.points" --drops 0 1 2 --limit 128
python -B docs/atg/preserve_cover.py "$C" "$G/join3" "$T/branch/cap-r0.points" "$C/join3.points" --cached --drops 0 1 2 --deep-starts 2 --limit 128
for label in target0 target1 final target4
do
  panel=masked
  case "$label" in target0|target1) panel=join3 ;; esac
  python -B docs/atg/preserve_cover_extend.py "$C" "$G/join3" "$G/$label" "$C/$label.points" "$T/branch/join.points" "$C/$panel.points"
done
~~~
