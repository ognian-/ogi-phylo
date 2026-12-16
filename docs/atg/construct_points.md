# Regenerating integer counterexamples and reusing older projections

**The d1 global lower bound rose from 11,006 to 11,007.** The [verified receipt](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/joint/d1/checked.json) attains 11,007 before rounding. The [public build replay](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/rechecked/d1.json) used 524,129,132 work units and 48,817,087 peak bytes. The incumbent tree score of 11,870 leaves a gap of 863. On d3, the joint run independently matched the new 7,935 from native proposals and exact refitting. On d4 the previous 11,043 held.

The strongest signal on d1 came from reusing older projections alongside newly proposed incidence rows. The [ablation](construct_points_ablate.py) fixed the first native bank and varied which rows entered the refit. It included zero-mass ingredients when evaluating cuts. The historical pool came from the [previous clique search](phase_points.md). The regenerated pool came from the iterative study below. Each row of the table gives the best modular charge found for one exact rational packing. Alternate bases can have different modular charges.

| d1 additions to first native bank | Bank rows | Rational packing | Extra | Rounded |
|---|---:|---:|---:|---:|
| None | 15,799 | 33,017 / 3 | 1 / 3 | 11,006 |
| Historical occurrence rows | 15,818 | 33,017 / 3 | 1 / 3 | 11,006 |
| Historical cuts and their ingredients | 15,819 | 33,017 / 3 | 1 / 3 | 11,006 |
| Historical projections | 15,872 | 110,063 / 10 | 1 / 2 | 11,007 |
| [All historical additions](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/historical/d1/checked.json) | 15,899 | 220,131 / 20 | 1 / 5 | 11,007 |
| Regenerated projections and cuts | 16,901 | 11,006 | 0 | 11,006 |
| Both pools | 17,001 | 11,007 | 0 | 11,007 |

The complete historical and joint alternatives both passed native replay and independent Python audit. The [intermediate rows](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/partition.log) are pricing diagnostics. Regeneration supplied additional rational strength when combined with the historical pool. Its individual contribution to the integer record was zero.

## A necessary row that excludes none of the observed points

The [projection search](construct_points_sparse.py) started with 73 archived projection recipes absent from the first native bank. It repeatedly dropped one proposal and retained only positive LP support when the rational objective still cleared 11,006. This left five unit pairs, each priced on four named ranks. The [resulting receipt](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse/d1/checked.json) paid 66,037 / 6 plus 1 / 2. Rational rounding already reaches 11,007.

For each pair we deleted that row alone and [verified an integer assignment](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse-check.log) at 11,006 against all 15,799 original rows and the other four additions. This proves inclusion-minimality for this bundle relative to this bank. A different bundle might be smaller.

| Added site pair, one-based | Original points excluded out of 16 | Checked objective after deleting just this pair |
|---|---:|---:|
| 7707, 8735 | 0 | [11,006](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse/d1/drop-0.txt) |
| 986, 10448 | 13 | [11,006](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse/d1/drop-1.txt) |
| 5550, 7298 | 10 | [11,006](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse/d1/drop-2.txt) |
| 3959, 10025 | 10 | [11,006](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse/d1/drop-3.txt) |
| 687, 9445 | 16 | [11,006](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/sparse/d1/drop-4.txt) |

**The first pair is tight on all sixteen original points.** A filter requiring immediate exclusion would discard a necessary row. Conversely, the last pair excludes every observed point, yet replacements exist even with that pair and three others installed. This suggests reserving some proposal capacity for tight constraints that eliminate replacements. The five deletion witnesses give a small test for a policy that learns to identify such complements.

## What changes after excluding the current points

An integer counterexample assigns nonnegative site excesses and occurrence counts at the current certified endpoint. Satisfying every row limits what those inequalities can prove. Such a vector need not come from any tree.

The [search](construct_points.py) starts from each strongest historical hybrid proof and all ordinary weighted, bridge and clause rows. It identifies overlaps by recipe, including representative ranks and nested references to cut ingredients. Occurrences appearing only with negative coefficients can stay zero. Every saved point is checked by exact substitution on the cumulative bank.

Each pass prices projected cliques against fractional site prices and the current integer panel. It prioritizes how many points a projection excludes, then the fractional deficit. Batches grow through 8, 16, 32, 128 and 512 rows, followed by the full proposed pool if reached. Starting at the third pass, sparse rational tableau elimination and modular rounding propose additional cuts. We refit jointly before and after the cuts, test moduli 2, 3 and 5, and keep the strongest exact packing plus residual encountered so far. The native verifier and independent checker establish the final endpoint.

To replace a failed panel, keep every surviving vector, then try changing the incumbent's positive sites and the newly touched sites. If needed, allow all sites sharing rows with the latter, then all variables including occurrence columns. Every pass in this trial excluded all eight incoming points. A new solution generated a panel by redistributing site mass within identical columns. These variants share exactly the same row slacks, so eight variants count as a single successful repair.

| Case | Restored rows | Consecutive successful repairs | Last bank in search | Best checked endpoint from these passes |
|---|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/run/d1/checked.json) | 11,857 | 4 | 12,959 | 11,006 |
| [d3](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/run/d3/checked.json) | 5,069 | 4 | 6,257 | 7,934 |
| [d4](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/run/d4/checked.json) | 3,713 | 5 | 5,749 | 11,043 |

The last repair timed out on every case. The [retry](construct_points_retry.py) used the dual identity. If the target is L and the exact packing pays z, every nonnegative paid slack or column x at price p > 0 satisfies x ≤ floor((L − z) / p). Apply these bounds in integer-scaled rows and merge interchangeable columns by role. On d1 the reduced system had 2,232 variables and yielded [eight checked points](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/retry/d1.json) at 11,006. This explains why the iterative bank alone stalled. The [d3](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/retry/d3.json) and [d4](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/retry/d4.json) retries with 2,299 and 2,690 variables remained unresolved at a requested ten seconds each. Presolve can exceed the requested time. A solver failure never counts as proof.

A separate d4 run moved single units between sites, retaining distinct sets of tight inequalities. The recipient must cover every row where removing the donor would overspend its slack. The [checker](construct_points_check.py) confirmed [eight different tight sets after each of four updates](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/check_faces.log). Both policies reached 430,618 / 39 plus 2 / 3 after four passes. This shows that different tight faces can still produce the same proof value.

## Pooling and verification

The [joint run](construct_points_union.py) restored the first exported native bank and added the iterative recipes plus prior clique and continuation supports. Its [d3 candidate](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/joint/d3/checked.json) paid 10,266,985 / 1,294. The [d4 candidate](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/joint/d4/checked.json) paid 2,462,428 / 223. A [further union](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/cross.log) added the second and frozen native banks. The integer endpoints held. The larger d4 pool paid 1,424,455 / 129 plus 1 / 258. These are exploratory refits with extra work. For a scalable successor, preserve small historical projection supports across contact expansions and measure their effect after refitting.

Run from the checkout using the archived Python environment with SciPy and NumPy. The checker reconstructs each new projected debit with Sankoff costs on the pinned original observations. It reconstructs rounded combinations, verifies the saved panels without the solver and replays the winning receipt. The retry check verifies positive results only. Timeouts remain recorded observations.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
C=../ogi-phylo-results/atg-construct.Ds7nvgQZ
Q=../ogi-phylo-results/atg-directed.LnrCh2No
L=$C/final/install/bin/larch3
python -B docs/atg/construct_points_test.py
python -B docs/atg/construct_points_sparse.py "$C" "$C/points/sparse" --check
python -B docs/atg/construct_points_check.py "$C/points/run" --binary "$L"
python -B docs/atg/construct_points_check.py "$C/points/faces" --cases d4 --binary "$L"
python -B docs/atg/construct_points_retry.py "$C/points/run" "$C/points/retry" --check
~~~

For fresh searches use a new directory. Time-limited solvers may follow a different path. The joint commands below use the archived proposals to keep the pools fixed.

~~~sh
D=$(mktemp -d)
python -B docs/atg/construct_points.py "$D/run" --mixed --binary "$L"
python -B docs/atg/construct_points.py "$D/faces" --cases d4 --faces --mixed --batches 8 16 32 128 --binary "$L"
python -B docs/atg/construct_points_retry.py "$C/points/run" "$D/retry"
python -B docs/atg/construct_points_union.py "$D/joint" --banks "$C/pilot" --points "$C/points/run" \
  --supports "$Q/cliques" "$Q/continued" "$Q/tableau-d4" --rounds 1 --binary "$L"
python -B docs/atg/construct_points_union.py "$D/cross" --banks "$C/records" \
  --bank-file first/bank.txt second/bank.txt frozen/bank.txt --points "$C/points/run" \
  --supports "$Q/cliques" "$Q/continued" "$Q/tableau-d4" --rounds 1 --binary "$L"
python -B docs/atg/construct_points_ablate.py "$C" "$D/partition"
python -B docs/atg/construct_points_sparse.py "$C" "$D/sparse"
~~~
