# How far is d10 from 628 under binary TBR?

**No sequence of two moves reached 628 with an intermediate cost through 632.** Taking a first move to 630, 631 or 632 and recovering to 629 on the second also never allowed a third move to 628. A separate search ruled out three moves to each of the 55 specified distance-two targets and three residual distance-three targets when both intermediates cost 629. The starting topology, price ceilings and target family matter. These results leave open a tree of cost 628 elsewhere.

[Two-step coverage](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/two.tsv) · [Three-step searches](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/broad.tsv) · [Target responses](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/goals.tsv) · [Previous study](stitches_signal.md)

## Two moves, then an unrestricted final reply on selected paths

A tree bisection and reconnection (TBR) cuts one edge, suppresses the exposed degree-two vertices and joins any two legal positions across the components. Either attachment point can stay. We keep the fixed reference as an additional leaf, use the same binary d10 tree as the previous study, and reoptimize every internal base. The exact physical key is the postorder rooted at the reference, with a binary join marker and siblings ordered by minimum leaf rank. Hashes locate candidate keys. Equality compares every token.

The [previous driver](stitches_signal_pair.cpp) newly admitted 113,659 first moves priced exactly 632. They yielded 113,617 distinct physical trees. The 327,896,865,572 possible replies needed 15,136,893 endpoint-pair evaluations. The complete extension through 632 therefore covers **243,158 first moves, 241,511 distinct intermediate trees and 693,009,941,504 possible replies**, with 97,425,038 second pair prices. Safe [component lower bounds](repairs_signal.md#safe-screening-and-a-risk-of-truncation) remove most pairs. The [new log](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/pair.log) adds only the 632 layer to the [earlier result](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/pair.log).

The [three-move driver](futures_signal.cpp) lets the second step recover to 629. A cheaper second step would end the search immediately, and is already excluded by the two-move scan. If the second tree is the original or any known first neighbor at 629, we reuse the complete one-step strict test. Otherwise we compare full topology keys in a bounded table. Clearing it can repeat work. Every unseen physical tree has its full strict third neighborhood screened against 628. Different physical resolutions with equal cost vectors remain eligible.

* At first price 629, this unrestricted final test requires a changed site vector on each of the first two edits. All 182 qualifying first topologies generated 39,943 eligible second transitions. After 8,368 known and 13,144 repeated topologies, 18,431 searches covered 51,511,176,984 possible replies. No improvement.
* At first price 630, all 40,638 first topologies generated 8,062,150 second transitions to 629. The search reused 5,510,631 known and 681,562 repeated results, leaving 1,869,957 strict third-neighborhood searches. No improvement.
* At first price 631, all 77,390 first topologies generated 9,295,572 second transitions to 629. The search reused 8,976,297 previous and 114,085 repeated results. The remaining 205,190 searches covered 583,893,471,912 possible replies with 1,348,876,687 endpoint-pair evaluations. No improvement.
* At first price 632, all 113,617 first topologies generated 11,217,035 second transitions to 629. Of these, 11,173,223 were already known and 18,499 repeated. The 25,313 new searches covered 71,959,122,616 possible replies using 163,062,781 evaluations. No improvement.

Thus 231,645 first trees priced 630 through 632 generated 28,574,757 transitions back to 629. Those required 2,100,460 strict third-neighborhood searches after reuse. The [coverage table](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/broad.tsv) reports each run separately. For 630, seven disjoint intervals partition the first topologies by order of discovery. Each interval starts a fresh table. Cross-run query totals can include the same physical topology. The three-move search leaves open paths whose second price exceeds 629 and neutral paths outside the target or vector-change tests.

## A necessary joint response on one physical cut

The [55 targets](../../../ogi-phylo-results/atg-futures.nXwQj86H/branch/d2.points) move two units up and three down from the original site vector. The differences occupy 28 sites in total. Add observed-state count minus one per site to the stored excesses to obtain the proposed prices. The [panel loader](futures_signal_panel.py) checks their hashes and totals and places these sites first. All 312 variable sites remain in the physical search.

Fix a second tree with per-site costs c. For one final cut let h be the bit vector of sites whose original endpoint Fitch sets are disjoint. Rerooting either component leaves its site minima unchanged. Thus for an insertion pair with disjointness vector h′ the final costs are c − h + h′. To reach a target q, **every** requested decrease must be in h, every increase must be outside h, and a change of magnitude two at any one site is impossible. The complete projected mating condition is

```
h′ = h + q − c       on all 28 screened sites
```

The [directed-message screen](futures_signal_screen.cpp) packs the 55 target indicators into a word. Four byte lookups intersect the targets compatible with the same cut. A match at different cuts for different sites is insufficient. Inside a branch homogeneous at a given site, no edge strictly below its root can have a clash there. Its sibling always supplies the same state to the incoming message. This gives another safe subtree skip. Messages are reused only when the physical subtree is unchanged, its incoming projected Fitch set is identical, and the same target test applies.

The [independent endpoint pass](futures_signal_finish.cpp) reconstructs the surviving paths and enumerates possible new masks on both sides of each compatible cut. Equal projected endpoint masks on one side can share this feasibility test. If a pair matches, the code reopens **all** its physical positions for full pricing. The necessary test alone suffices when every pair fails.

| First edit changes site costs | Second edit changes site costs | Second transitions at 629 | With a compatible cut |
|---|---|---:|---:|
| No | No | 103,269,432 | 0 |
| No | Yes | 1,782,816 | 803,976 |
| Yes | No | 1,943,678 | 857,328 |
| Yes | Yes | 39,943 | 14,314 |
| **Total** | | **107,035,869** | **1,675,618** |

The 9,866 distinct first trees are all represented. Second transitions count physically distinct actions, including different histories reaching the same tree. Twenty-six targets survived somewhere. The [second pass](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/d2.audit) checked 3,626,664 compatible cut and target combinations using 2,459,022,906 projected endpoint-pair comparisons. **Zero pairs matched.** This rules out the 55 targets along paths of at most three moves whose intermediate costs never exceed 629. The result uses only the listed target vectors and the given tree. It makes no claim that the list covers all trees scoring 628.

The initial 50-parent control compared 541,080 transitions with reuse enabled and disabled. All 4,050 surviving paths and their target bits agreed. Reuse reduced directed probes from 38,051,118 to 8,598,341 (77.4%). Index maintenance and precomputation still cost work. These are counts of operations in an offline prototype. There was no improved witness to submit for native certification.

## Follow-up on three residual assignments

The [distance-three panel](../../../ogi-phylo-results/atg-futures.nXwQj86H/branch/d3.json) labels 52, 223 and 229 (zero-based) agree with the first three rows of [bfiber.points](../../../ogi-phylo-results/atg-futures.nXwQj86H/branch/bfiber.points). These follow-up targets came from the parallel certifier experiments. Each target adds three and removes four units of site cost. Together they affect 12 sites. Both first and second moves again had to preserve total 629. [Rechecking all 107,035,869 transitions](../../../ogi-phylo-results/atg-futures.nXwQj86H/signal/d3rest.tsv) found **zero compatible cuts**. Thus none of the three target vectors can be reached this way, even before considering new attachment positions. Other trees scoring 629 may admit different replies.

The next targeted experiment should allow 630 on the **second** move. Run the common-cut test before paying for all endpoint masks, then recheck the full site vector of every surviving pair. A three-move search guided only by vector changes on both steps would have skipped 1,661,304 of the 1,675,618 distance-two candidates with a compatible cut. Their eventual failure required the second screen. If a surviving pair changes a site outside the projection, split that projected class on the differing site before the next search. Any reuse across physical trees must preserve both actual endpoint supports for the remaining moves. These local failure tests cannot remove an assignment from the global lower-bound problem.

## Reproduction

Run from the repository root with the archived result directories alongside the repository. The commands use one worker each. The largest scans can take many minutes. Files ending in .log contain machine-readable records. The first 50-parent control is deliberately ordered. [Independent tests](futures_signal_test.py) enumerate physical edge surgeries and masks on tiny trees at 5, 12, 27 and 32 sites. They check the first-parent partition, reuse counts, strict third moves, cut masks with and without reuse, and recovery of witnesses on small positive controls.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
F="$(realpath ../ogi-phylo-results/atg-futures.nXwQj86H)"
J="$(realpath ../ogi-phylo-results/atg-stitches.OhN7cZKH)"
U="$F/signal"
(cd "$U" && sha256sum --quiet -c receipts.sha256)
cd docs/atg
B="$(mktemp -d)"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror futures_signal.cpp -o "$B/scan"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror futures_signal_screen.cpp -o "$B/query"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror futures_signal_finish.cpp -o "$B/audit"
FUTURES_BIN="$B" python -B futures_signal_test.py
python -B futures_signal_panel.py "$F" d2 0 --check
cmp "$J/signal/last/joint-891904-40-24-632/input" "$U/input"
"$J/signal/pair" 632 < "$U/input" | cmp "$U/pair.log" -
"$B/scan" 629 629 1 0 1 300000 < "$U/input" | cmp "$U/629.log" -
"$B/scan" 631 629 0 0 1 800000 < "$U/input" | cmp "$U/631.log" -
"$B/scan" 632 629 0 0 1 800000 < "$U/input" | cmp "$U/632.log" -
"$B/scan" 630 629 0 0 1 800000 22000 0 < "$U/input" > "$B/prefix.log" 2> "$B/prefix.stderr"
head -n 22 "$U/630.stderr" | cmp "$B/prefix.stderr" -
"$B/scan" 630 629 0 0 1 800000 8000 22000 < "$U/input" > "$B/suffix.log" 2> "$B/suffix.stderr"
head -n 8 "$U/suffix.stderr" | cmp "$B/suffix.stderr" -
"$B/scan" 630 629 0 0 1 800000 1000 30000 < "$U/input" > "$B/mid.log" 2> "$B/mid.stderr"
head -n 1 "$U/mid.stderr" | cmp "$B/mid.stderr" -
"$B/scan" 630 629 0 0 1 800000 1000 31000 < "$U/input" | cmp "$U/mid1.log" -
"$B/scan" 630 629 0 0 1 800000 1000 32000 < "$U/input" | cmp "$U/mid2.log" -
"$B/scan" 630 629 0 0 1 800000 5000 33000 < "$U/input" > "$B/tail.log" 2> "$B/tail.stderr"
head -n 5 "$U/tail.stderr" | cmp "$B/tail.stderr" -
"$B/scan" 630 629 0 0 1 800000 0 38000 < "$U/input" | cmp "$U/end.log" -
"$B/query" 28 629 629 50 0 0 < "$U/d2-0.in" | cmp "$U/pilot.log" -
"$B/query" 28 629 629 50 0 1 < "$U/d2-0.in" | cmp "$U/cold.log" -
"$B/query" 28 629 629 0 0 0 < "$U/d2-0.in" | cmp "$U/d2.log" -
"$B/audit" 28 629 629 "$U/d2.log" 0 0 < "$U/d2-0.in" | cmp "$U/d2.audit" -
python -B futures_signal_panel.py "$F" d3rest 0 --check
"$B/query" 12 629 629 5000 0 0 < "$U/d3rest-0.in" | cmp "$U/d3rest.0.log" -
"$B/query" 12 629 629 0 5000 0 < "$U/d3rest-0.in" | cmp "$U/d3rest.1.log" -
python -B futures_signal_grade.py "$F" --check
```

The final optional scan arguments are the number of parents to take (zero for all) and the number to skip, both in distinct first trees. The progress stream on standard error records exact counts after every 1,000 first trees. In the coverage table `complete` indicates that a final totals line exists. For runs stopped at a progress boundary the final move and evaluation totals remain blank.
