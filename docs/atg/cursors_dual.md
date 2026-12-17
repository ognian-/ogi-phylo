# D10 replacement and diversity under two-projection constraints

**The first joined LP produced a verified lower bound of 626.** A later 351-leaf proof on the enlarged bank raised it to **627**, with a verified tree at 629. The two score-626 assignments below belong to intermediate relaxations. The branch proof excludes both from the final system. No assignment here establishes a tree.

The evidence root is `../ogi-phylo-results/atg-cursors.dIplKHsI`. Paths below are relative to that directory. The `dual/` files contain numerical LP snapshots and independent integer checks. The public proofs use native replay on the original d10 source.

## What changed

The previous 821,415-row system admitted the 61 historical score-625 assignments in `atg-alternatives.IorJGfXi/branch/pfinal.points`. They differ in only 17 of 1,441 coordinates, all in the 667-site part. All occurrence coordinates coincide. The projection extensions from `growth/` excluded this entire panel. A fresh projected search still found `dual/public.point`, a full score-625 replacement one unit transfer from the original seed 13. The replacement and `branch/panchor.point` both pass the complete 828,235-row anchor check.

The second family pairs two projection supports with valid individual floors. If their projected observed states form a bipartite graph of cycle rank \(r\), the new row adds both site coefficient vectors, including multiplicity on the intersection, and charges both debits plus \(r\). The rank counts independent cycles after collapsing duplicate observed edges. It uses every observed taxon, including the ancestral observation in the supplied raw matrix. In a tree the connected components of the two projections have a forest intersection graph. Identifying duplicate observed components accounts for at least as many repetitions as the cycle rank. Each repetition costs at least one unit beyond a valid projection floor by merging equal states and deleting redundant edges from the resulting connected graph. See the branch study for proof details.

The 20,000 pairs in `branch/rows.json` were appended in their original order with their proof operands preserved. A restricted active start used the previous positive rows and initially violated pairs. Each solve separated against all original and new inequalities, adding batches of up to 256 until maximum primal deficit fell below \(10^{-6}\).

| Stage | Rows | LP | Positive terms | Paid pairs | Overlapping paid pairs |
|---|---:|---:|---:|---:|---:|
| Anchor | 828,235 | 624.346261 | 145 | 0 | 0 |
| Joined | 848,235 | 625.283482 | 142 | 37 | 36 |
| Eight more paid sweeps | 859,243 | 625.503959 | 142 | 75 | 53 |

The two enlarged rows of the table have independent exact dual scores \(62528348151644/10^{11}\) and \(62550395912972/10^{11}\) after charging residual column loads. The audit reconstructs the cycle rank of every paid pair from the original state strings, checks both source rows against the actual bank and verifies the lifted coefficient vector. This check is conditional on the source rows. Native proof replay separately verifies all required primitives, cycle terms and final arithmetic.

* `growth/joined-626` uses v5, a separately rounded rational payment, 1,701,598,939 verifier work and 16,998,477 peak bytes.
* `branch/issued` uses v6 and 2,908,734,359 verifier work. Its 627 result supersedes the earlier 626.
* `dual/replay-joined` and `dual/replay-issued` contain fresh executions with the same installed verifier.

The initial historical cache took 10.80 CPU seconds and the replacement branch search took 20.78 CPU seconds. The joined refit plus reconstruction took 22.89 CPU seconds. Eight sweeps took 94.53 CPU seconds. Each sweep paired positive-price ordinary unit projections with each other and with near partners of slack below 0.015 plus 50,000 sampled partners of slack below one. It admitted up to 6,000 largest deficits per sweep before a complete refit. The width limit was 32 per operand. A separate dense pilot reached 625.420967 after one pass. Its successor requested 300 million pair comparisons and was interrupted during host throttling. Its incomplete second pass contributes no rows.

## A comparison on the same initial bank

Only the 19,614 pairs violated by more than \(10^{-7}\) at the anchor LP enter the ranking. The full 20,000-row bank remains authoritative for the unrestricted join. Every policy starts from the same anchor positive terms, adds exactly the stated number of selected pairs, then refits against every anchor inequality and those pairs. The table shows fractional objectives. The small-menu policy outputs are diagnostic, with independent arithmetic checks, and were not separately issued as native receipts.

| Selection | 8 rows | 32 rows | 128 rows |
|---|---:|---:|---:|
| Largest LP deficit | 624.711546 | 624.936452 | 625.051205 |
| Distinct historical responses first | 624.854951 | 624.935135 | 625.082491 |
| Historical minimax followed by greedy fill | 624.711546 | 624.760404 | 625.051891 |
| Residual spectral diversity | **624.943425** | 624.998835 | 625.096077 |
| Permuted spectral vectors, seed 452 | 624.674859 | 624.738983 | 625.077611 |
| Harmonic site rarity | 624.910204 | **625.033453** | **625.127656** |

The 61-dimensional integer response of a row is its vector of positive deficits. There are just **32 distinct responses** among the 19,614 candidates. The largest class has 6,686 members. The distinct-first policy takes the highest LP deficit from each class, then fills from the remaining rows in LP deficit order. Multiplicities are discarded only during nomination. The maximin game on distinct responses finds a single representative with margin one across all 61 assignments. Greedy fill weights each scenario exponentially by the negative cumulative margin and adds 0.1 times LP deficit to the weighted response. Every arm covers the historical panel even at eight slots. This saturation makes historical hit counts alone poor predictors.

For spectral diversity, regress each site coefficient on a constant and LP deficit. Take the top 32 right singular modes of this residual matrix. Scale each feature by the inverse square root of its Gram eigenvalue plus one percent of the largest eigenvalue. With \(Z_S\) the previously selected vectors, choose the remaining row maximizing

\[
d_i \log(1 + z_i^\top (I/500 + Z_S^\top Z_S)^{-1} z_i).
\]

Here \(d_i\) is the original LP deficit. Sherman–Morrison updates preserve all candidates. The permutation control shuffles the whitened vectors across rows, retaining each deficit. Two additional permutations at 32 slots yielded 624.766587 and 624.951777. Harmonic rarity uses \(d_i\sum_j a_{ij}/(1+\sum_{s\in S}a_{sj})\), with multiplicities intact. These controls were added after seeing the first four policies and are exploratory.

The 128-row spectral menu put 27 selected rows into the final dual, versus 15 from largest deficit. It hits the two fresh assignments with only 54 and 37 rows versus 97 and 73. The harmonic menu put 17 rows into the dual and achieved the highest fractional objective. At 32 slots harmonic alone exceeded 625. Counts of historical hits, new hits and paid rows each miss a different aspect of complementarity. A sensible next test uses harmonic rarity as the baseline, estimates the spectral increment only on components it cannot explain, then tests on new LP snapshots and independent datasets. This one bank and three permutations do not establish a general predictive advantage. The menu itself was generated using history. No selector consumed either fresh replacement.

`dual/nominations.json` and `dual/sensitivity-nominations.json` bind the ordered choices before refitting. `dual/grade.json` and `dual/sensitivity-grade.json` retain every score, charge and timing. The first four rankings together took 2.69 CPU seconds, and all four additional rankings took 4.16 CPU seconds. Individual refits took 3.8 to 38.1 CPU seconds during variable host throttling. Comparisons match the number of admitted rows and full refit rule. They do not match wall time or memory.

## How far does the next replacement move?

The old panel has 250 excess units per seed. The exhaustive transfer screen used the 848,235-row joined system, which is a subset of the subsequent 859,243-row system. A score-626 replacement has 251. Define distance by the total mass removed from the seed's site coordinates. At distance \(k\) it also needs \(k+1\) added units. For every seed the projected enumeration tried all pure additions and all transfers with one removal and two additions. No candidate survived even the weakened site-only system. These scans finished uncapped in 9.74 CPU seconds. The bound also holds when occurrence assignments change, since the search discards mixed restrictions and adds two valid rectangle sums.

Both exact score-626 witnesses `branch/s0.point` and `branch/paid7.point` satisfy the entire 859,243-row system. They achieve distance two from seeds 0 and 17, proving the nearest panel-to-survivor distance is exactly two there. For the other seeds the measured upper bounds range from three to seven. Their individual minima remain open. Two additional small screens using tight operands from these survivors and the current LP found 580 more LP-violating pairs. All 580 together left both integral witnesses feasible. Their screens used 50.08 CPU seconds including snapshot validation. No refit was performed on this final diagnostic. The later branch certificate uses a different, strengthened system.

## Reproduction

Run in the project root with the archived inputs and the two compiled branch kernels. The sibling archive is read for inputs. The following commands write a new result directory alongside `dual`.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH
export PYTHONPATH=docs/atg OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
W=../ogi-phylo-results/atg-cursors.dIplKHsI
A=../ogi-phylo-results/atg-alternatives.IorJGfXi
D=$W/dual-repeat
G=$W/growth
B=$W/branch
python -B docs/atg/cursors_dual_test.py -v
python -B docs/atg/cursors_dual_data.py "$D"
python -B docs/atg/cursors_dual_search.py "$D" public "$G/lift-offers.json" "$G/pairs-offers.json" "$G/front0-offers.json"
python -B docs/atg/cursors_dual_lp.py "$D" "$G/anchor" joined "$B/rows.json" --points "$D/public.point"
python -B docs/atg/cursors_dual_rank.py "$D" "$G"
python -B docs/atg/cursors_dual_rank.py "$D" "$G" --sensitivity
python -B docs/atg/cursors_dual_repair.py "$D" "$A/branch/fast.so" nearest
python -B docs/atg/cursors_dual_reprice.py "$D" "$B/cycle.so" paid --rounds 8 --mode paid --keep 6000 --seed 9500 --noise 50000
python -B docs/atg/cursors_dual_audit.py "$D" joined
python -B docs/atg/cursors_dual_audit.py "$D" paid7
python -B docs/atg/cursors_dual_residual.py "$D" "$B/fast.so" fix "$B/s0.point" "$B/paid7.point" --batch 2500 --cool 350 --rounds 2
L=$(realpath "$W/release/cycle/bin/larch3")
(cd "$W/dual/replay-joined" && "$L" --script-mode submission --script verify.l3)
(cd "$W/dual/replay-issued" && "$L" --script-mode submission --script verify.l3)
```

The old `fast.so` implements site transfers. The new `fast.so` implements intersection ranks. These two kernels have distinct interfaces. The five small regression tests check repeated-site arithmetic, forged rank rejection, strongest duplicate retention, minimax scaling, Sherman–Morrison gains, and selector uniqueness.
