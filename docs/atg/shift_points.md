# Five projections are necessary and sufficient on the first d1 bank

The [earlier deletion check](construct_points.md) proved that a particular bundle of five site pairs could lose no member. The new result quantifies over **every subset of the 73 historical projection offers**. Starting from the [same 15,799 inequalities](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/records/d1/first/bank.txt), at least five offers are necessary to prove a score above 11,006. The native refit reached **11,007** on two five-row bundles. Allowing extra rounded cuts, exactly four five-row bundles reach it. Native verification checked all four. This ties the [standing record](construct_records_intervals.tsv). Other inequalities or a different starting bank can change the minimum number of offers.

## A checkable size lower bound

The [fixture builder](shift_points.py) reconstructs the projected debits from the original observations using Sankoff costs. It uses zero-based recipe numbers in the [73-row proposal file](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d1/pool.txt). The full historical pool includes two redundant proposals under native deduplication.

The [replacement search](shift_points_learn.py) keeps the original inequalities and the total cost 11,006 fixed. For each offered inequality $a_j x\ge b_j$, it permits a binary exception $z_j$ by requiring $a_j x+b_j z_j\ge b_j$. The offers contain only nonnegative site coefficients. The search minimizes the number of exceptions. After finding a point, it makes every violated inequality mandatory for the next search. The order and decisions use no previously identified bundle or deletion witnesses.

The [five resulting points](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d1/learned.txt) are nonnegative integer assignments of site excesses and occurrence counts. They satisfy every original inequality. These are counterexamples in the relaxation. They need not be realizable trees.

| Point, in discovery order | All violated offers | Site pairs for the singleton sets |
|---|---|---|
| 1 | 39 | 986 and 10448 |
| 2 | 47 | 687 and 9445 |
| 3 | 45 | 3959 and 10025 |
| 4 | 43 | 5550 and 7298 |
| 5 | 20, 21, 58, 68 | Four possible completions |

Every sufficient subset must hit each of these **pairwise disjoint** sets, so it needs at least five rows. Integer consequences of the selected inequalities cannot eliminate an assignment satisfying them all. This argument uses exact substitution only. It remains valid without trusting optimality or infeasibility reports from the numerical solver. A [separate assignment at 11,007](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d1/stop.txt) satisfies all 73 offers and the original bank, limiting every proof based solely on these inequalities to 11,007.

An exact rational packing accelerates this search. If its charge is $L$, each nonnegative paid slack or column with price $p>0$ has value at most $\lfloor(11006-L)/p\rfloor$. Applying these restrictions and grouping equal columns by role made each successful search take under half a second on this machine after setup. The [search record](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d1/search.json) includes a final numerical infeasibility result. It supplies no certificate. An earlier pilot without the price restrictions timed out before producing a point. The search remains an offline Python step.

## Why exclusion and tightness alone cannot choose the fifth row

Offers 20, 21, 58 and 68 have the same signed slack vector $(0,0,0,0,-1)$ on the new points. All four are tight on all sixteen original assignments. In particular, **the fifth new point satisfies every offer violating any original assignment**. A policy proposing only those 29 offers cannot improve the original bound, regardless of how precisely it refits.

The [native comparison](shift_points_run.py) ran zero fresh discovery rounds, imported each proposed completion alongside the four mandatory rows and requested extended pricing. All four reached the numerical stopping criterion. The table gives the exact reconstructed packing, its supported modular charge and the integer endpoint. The two successful receipts were separately replayed and checked in Python.

| Fifth offer | Additional sites | Packing | Extra | Endpoint |
|---|---|---:|---:|---:|
| [20](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/release/choice20.learned.5.all/result.json) | 5705, 6630 | 55,029 / 5 | 1 / 5 | 11,006 |
| [21](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/release/choice21.learned.5.all/result.json) | 7707, 8735 | 66,037 / 6 | 1 / 3 | **11,007** |
| [58](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/release/choice58.learned.5.all/result.json) | 5675, 5705, 8178 | 88,047 / 8 | 1 / 24 | 11,006 |
| [68](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/release/choice68.learned.5.all/result.json) | 7707, 7994 | 66,037 / 6 | 1 / 3 | **11,007** |

The [exact rational covers](shift_counter.md) establish the displayed unrounded packing limits. Treating equal signatures as interchangeable would have failed with this refit. The first eligible completion chosen by the greedy policy was 20.

## Rounded consequences recover both weaker choices

We [derived further inequalities](shift_points_round.py) from the two weaker banks alone. Sparse tableau elimination and modular rounding nominated Chvátal–Gomory cuts, followed by a joint refit. Each retained cut aggregates integer-scaled rows with nonnegative integer multipliers and rounds the divided right-hand side and coefficients up. A feasible nonnegative integer assignment satisfies the resulting inequality, so the five-point argument is unaffected.

* [Choice 20](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/round20/d1/checked.json) rose above the target after one pass. Its receipt uses five new cuts with divisor two.
* [Choice 58](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/round58/d1/checked.json) required a second pass in this search. Its receipt uses four new cuts with divisor two.

Both paid 132,073 / 12 plus 1 / 6. The [recipe check](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/round-final.log) confirms that the only new primitive rows in each receipt are its five designated projection offers. There are exactly four ways to hit all five disjoint sets with five offers. This completes the enumeration of minimum subsets when rounded consequences are permitted. Pricing and cut generation here still run offline. The practical choice is whether to reprice another completion or spend the extra pass deriving integer consequences.

## Native controls and follow-up

The [33 runs](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/release/details.tsv) used the same original proof, bank, work cap, memory cap and pricing mode. Each reached the solver's numerical stopping criterion. The existing 11,007 receipt was retained throughout. The reported endpoints below are for each separate attempt from the earlier 11,006 premise. An equal admission cap allows different work, especially because only improvements incur certificate publication.

| Offered set and pricing assignments | Native mode | Admitted | Endpoint | Charged work |
|---|---|---:|---:|---:|
| Original five, original panel | Violating | 4 | 11,006 | 1,199,402,258 |
| Original five, original panel | Combined | 5 | **11,007** | 1,651,623,196 |
| Original five, earlier deletion panel | Violating | 5 | **11,007** | 1,643,267,025 |
| Full pool, original panel | Violating | 8 | 11,006 | 982,061,311 |
| Full pool, earlier deletion panel | Violating | 8 | 11,006 | 940,083,612 |
| Full pool, new panel | Violating | 8 | **11,007** | 1,636,765,383 |
| Full pool, new panel | Combined | 8 | **11,007** | 1,612,290,945 |
| Full pool, new panel | Violating | 6 | **11,007** | 1,634,235,266 |
| Full pool, original panel | Combined, unrestricted | 64 | **11,007** | 1,621,553,134 |
| Full pool, original panel | All | 71 | **11,007** | 1,530,217,453 |

The regenerated panel reduced the number of offers needed by the greedy policy. Importing the complete pool was cheaper in native work than either eight-row success. Offline counterexample generation adds cost. These results establish a selection mechanism and a minimum size for one fixed pool. They supply no general speed advantage.

Starting with the full import, the [continuation](shift_points_refresh.py) refreshed 16 prices at 11,007 after each expansion. Each panel redistributes one exact assignment across interchangeable sites. Each round excluded all 16 incoming assignments and found another at 11,007. Both numerical solves in each round converged. The exact packing reached 11,007 before a modular increment in all three. The first, second and third checkpoints contained [16,847](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/refresh/round-0/result.json), [17,202](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/refresh/round-1/result.json) and [17,204](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/refresh/round-2/result.json) rows. The [final assignment](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/refresh/round-2/answer.txt) rules out any higher endpoint from that final bank alone.

## Two other checkpoints

The same [integer search](shift_points_limits.py) found a [checked assignment on d3](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d3/stop.txt) at 7,935 satisfying the first 10,906 rows and all 59 historical offers. On d4 the first 10,217 rows plus 16 offers remained [unresolved at 24 seconds](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/pricing.log). Requiring additional archived projection rows left 2,169 active variables on d4. A [48-second retry](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/pricing4b.log) also timed out. These searches do not establish an integer ceiling on d4.

## Verification

Run from the checkout with the archived SciPy and NumPy environment and sibling results. The checks verify arithmetic and prices without invoking integer search. They replay the published proofs on the original source and check the archived ledgers.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD
P="$Q/points"
L="$Q/combined/install/bin/larch3"
python -B docs/atg/shift_points_test.py
python -B docs/atg/shift_points.py "$P" --check
python -B docs/atg/shift_points_learn.py "$P" --check
python -B docs/atg/shift_points_run.py "$P" "$P/release" "$L" --check
python -B docs/atg/shift_points_refresh.py "$P" "$P/refresh" "$L" --check
python -B docs/atg/shift_points_round.py "$P" "$P" "$L" --check
python -B docs/atg/shift_points_limits.py "$P" --cases d3 --check
~~~

For fresh runs, set P to a new directory and omit the check switches. Numerical time limits and solver tie breaks can change proposed assignments. Independent pricing also produced the 59-row d3 and 16-row d4 inputs to the companion record experiments.
