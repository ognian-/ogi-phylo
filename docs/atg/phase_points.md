# Integer counterexamples for pricing new constraints

The [eight open records](next_records_intervals.tsv) now each have sixteen distinct vectors of site excesses adding up to the exact difference between the singleton floor and the verified lower endpoint. Their role is diagnostic. Each vector satisfies a specified **subset** of the constraints that every tree must satisfy. A vector at score B therefore caps proofs that use only its satisfied constraints, even with repeated valid cutting planes. It need not describe a tree. It supplies no feasible-tree score.

## How to read the vectors

[The point generator](phase_points.py) checks source and proof hashes against the existing verified record. Original site numbers in the proof start at one. A `POINTS1 COUNT SITES` file contains COUNT rows each with SITES unsigned entries in original order. Thus the first entry corresponds to site 1. Constants and missing entries take zero. The [JSON files](../../../ogi-phylo-results/atg-directed.LnrCh2No/points) also retain occurrence coordinates for an exact substitution check, receipt ownership and the SHA-256 of the native file. These inputs affect proposal order only. A receipt must independently establish any change of endpoint.

* On d1, d3 and d4 the first point is the [earlier integer obstruction](next_conflict_residue.md). We rebuilt every stored hybrid row, including unpaid cut ingredients. The coefficients of a site across all these rows give its column signature. Distributing integer excess within a signature class keeps the objective and every slack exactly unchanged, including the loads on occurrence bridges. We vary both the size and position of the receiving subset. One optimum can represent many different sites with zero excess.
* On the other five open cases the strongest input has no stored hybrid selections. We use every positive weighted inequality, structural block bridge and linearized clause in its ordinary bank. With no occurrence constraints apart from bridges, occurrence coordinates can be zero. Constrain total excess exactly and ask a mixed-integer solver for different site allocations by changing the objective. Exact arithmetic verifies every resulting allocation. This check covers the chosen linear rows. It omits additional machinery such as cutoff reasoning.

| Dataset | Verified floor | Site coordinates | Tested rows | Distinct site columns in rows | Positive sites among 16 points |
|---|---:|---:|---:|---:|---:|
| d1 | 11,006 | 10,649 | 463 | 331 | 286–2,899 |
| d2 | 490 | 1,180 | 663 | 235 | 42–50 |
| d3 | 7,934 | 10,299 | 557 | 299 | 237–2,102 |
| d4 | 11,043 | 3,221 | 407 | 168 | 148–1,325 |
| d6 | 839 | 2,365 | 476 | 91 | 49–56 |
| d7 | 4,208 | 15,585 | 4,930 | 2,180 | 169–184 |
| d8 | 2,213 | 15,585 | 2,851 | 277 | 86–96 |
| d10 | 604 | 667 | 674 | 246 | 44–51 |

## A stronger obstruction after restoring ordinary rows

The native widener also restores every ordinary weighted, structural bridge and clause inequality, even when the previous optimal receipt omitted it. **None of the original 48 hybrid witnesses survived this step.** A separator can score well on the initial panel by excluding points already ruled out by the restored rows.

We [reconstructed the enlarged bank](phase_points_complete.py) and sought a fresh feasible integer vector. For an occurrence pair appearing in the hybrid system, the corresponding full block bridge receives coefficient −1. Other occurrences can be fixed at zero since they never provide positive support to any row in this system. We first tried keeping all previous occurrence values. We then allowed both kinds of coordinates to change. A 6-second search found a solution on d1. A separate 60-second feasibility pass found one on each of d3 and d4. All three are independently checked by integer substitution.

| Case and stronger witness | Added ordinary bank size, including overlaps | Ordinary rows violated per original point | Verified objective of new point |
|---|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-directed.LnrCh2No/points/complete/d1.json) | 11,628 | 3,738–5,279 | 11,006 |
| [d3](../../../ogi-phylo-results/atg-directed.LnrCh2No/points/feasible/d3.json) | 4,794 | 189–352 | 7,934 |
| [d4](../../../ogi-phylo-results/atg-directed.LnrCh2No/points/feasible/d4.json) | 3,464 | 35–598 | 11,043 |

This extends the previous ceiling from the stored hybrid recipes to the union with the ordinary bank. An improved proof must exclude the corresponding new point. It may still require several new inequalities to remove equally cheap replacements.

## Pricing entire cliques

A separate [offline experiment](phase_points_cliques.py) starts from the [previous pooled support](adapt_pack.md) including all saved long-run rounds. It identifies incompatible site pairs using all four cells of a two-by-two contingency table with the reference included. Each LP pass nominates disjoint cliques in five orders. A randomized priority combines current fractional prices and which sites carry positive mass on sampled counterexamples.

For each clique, try to cover the required cells with four to seven named ranks. Start with the rarest uncovered cell and use bit-parallel counts to pick a rank covering as many others as possible. The reference covers its own cells without using a named rank. Any uncovered cells can weaken the resulting proposal. **No clique cardinality is used as the projected debit.** We explicitly minimize the joint excess on all rooted shapes of the chosen panel. A cache indexed by a canonical state word shares the entire vector of tree prices across site and rank choices. This lets a single proposed inequality carry more information than three separately priced edges. Native projection replay and an independent Python Sankoff pass check every retained row.

| Case and checked candidate | Initial pooled objective | Best after eight passes | Directly paid projections | Cuts using projections | Integer endpoint |
|---|---:|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-directed.LnrCh2No/cliques/d1/checked.json) | 11,005.429 | 11,005.500 | 64 | 19 | 11,006 |
| [d3](../../../ogi-phylo-results/atg-directed.LnrCh2No/cliques/d3/checked.json) | 7,933.597 | 7,933.751 | 28 | 17 | 7,934 |
| [d4](../../../ogi-phylo-results/atg-directed.LnrCh2No/cliques/d4/checked.json) | 11,041.472 | 11,042.160 | 7 | 6 | 11,043 |

The runs also add mixed cuts every other pass. This comparison measures the combined procedure. The [d4 trace](../../../ogi-phylo-results/atg-directed.LnrCh2No/cliques-d34.log) shows a new way to reach 11,043 through the rational objective alone. The integer endpoint already had a verified proof by modular arithmetic.

The retained projected primitives [excluded all sixteen initial points](../../../ogi-phylo-results/atg-directed.LnrCh2No/points/coverage.tsv) on each case. The stronger point also fails seven such inequalities on d1, seven on d3 and one on d4. [This check](../../../ogi-phylo-results/atg-directed.LnrCh2No/points/coverage.py) includes reused ingredient rows. The fact that every sampled counterexample was excluded while the integer records held shows why coverage alone is insufficient as a stopping rule. Keep seeking replacements and test whether excluding them changes the best verified packing.

We also [eliminated primitive rows over the rationals](phase_points_tableau.py) on the support of a numerical LP solution. Two facts keep these sparse tableau cuts safe. Every candidate recomputes a rounded combination of original integer-scaled rows using exact coefficients. Numerical support and pivots can only influence which combinations are tested. Warm LP reoptimization reuses previous columns, after which an exact packing and full native replay are still required. On d3 this raised the [checked rational objective](../../../ogi-phylo-results/atg-directed.LnrCh2No/tableau/d3/checked.json) to 6,386,041,544 / 804,919 ≈ 7,933.769. A [residue scan](phase_points_residue.py) of the saved d3 tableau supports also remained at 7,934. These offline searches cost additional time and establish no new integer record.

A [further d3 search](../../../ogi-phylo-results/atg-directed.LnrCh2No/continued.log) mixed clique passes and tableau cuts, sampling the stronger witness alongside the sparse initial points. The support at iteration 7 gave an independently [checked score](../../../ogi-phylo-results/atg-directed.LnrCh2No/rescan-cont/d3/checked.json) of 1,626,423 / 205 with a modulus-five bonus of 2 / 205. The integer endpoint still held. The additional warm tableau attempt on d1 did not complete its first solve within a 300-second run budget. We ran [d4 separately](../../../ogi-phylo-results/atg-directed.LnrCh2No/tableau-d4/d4/checked.json). Eight further passes kept the 16,352-row support and the value 276,054 / 25 unchanged. The three eight-pass clique results above are independent completed runs.

## Verification

Run the following checks from the checkout with the archived Python environment, SciPy, NumPy and sibling results. They reconstruct and substitute the saved integer vectors without invoking any mixed-integer solver. The native branches for the eight datasets use the initial sixteen-point files. Check the companion record study for the separate restored-bank experiment.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-directed.LnrCh2No
python -B docs/atg/phase_points.py "$Q/points" --check
python -B docs/atg/phase_points_complete.py "$Q/points" --check
python -B docs/atg/phase_points_complete.py "$Q/points" --feasible 60 --cases d3 d4 --check
python -B docs/atg/phase_points_test.py
~~~

For fresh integer candidates, omit `--check` and give a new output directory. Numerical time limits can change which candidates are found. For fresh clique and tableau runs use a new directory with the original point panel. The tableau study uses the private HiGHS Python binding distributed with SciPy in the archived environment.

~~~sh
D=$(mktemp -d)
L="$Q/final/install/bin/larch3"
python -B docs/atg/phase_points_cliques.py "$Q/points" "$D/cliques" --rounds 8 --binary "$L"
python -B docs/atg/phase_points_tableau.py "$D/cliques" "$D/tableau" "$L" --cases d3 --rounds 8
python -B docs/atg/phase_points_tableau.py "$D/cliques" "$D/tableau-d4" "$L" --cases d4 --rounds 8
python -B docs/atg/phase_points_residue.py "$D/tableau" "$D/rescan" "$L" --cases d3
python -B docs/atg/phase_points_tableau.py "$D/tableau" "$D/continued" "$L" --cases d3 --rounds 18 --points "$Q/points"
mkdir -p "$D/midcheck/d3"
cp "$D/continued/d3/round-7.json" "$D/midcheck/d3/"
python -B docs/atg/phase_points_residue.py "$D/midcheck" "$D/rescan-cont" "$L" --cases d3
~~~
