# What survives a change of projection portfolio?

**The ten verified intervals are unchanged.** On d3 and d4, admitting tight projections alongside violated ones reached the exact unrounded packing value of every available historical projection together. On d7 and d8, excluding every sampled integer assignment still missed the strongest combinations. Reimporting the small set paid by one exact packing recovered their entire value.

[Global intervals](shift_records_intervals.tsv) · [35 native trials and exact refits](shift_records.tsv) · [Deletion trials](shift_records_drop.tsv) · [Native interface](shift_counter.md) · [d1 minimum support](shift_points.md)

## Global record standard

The [previous ledger](construct_records_intervals.tsv) fixes the comparison. The installed binary independently accepted all 15 incumbent certificate owners and the earlier d1 and d3 premises used to construct the banks. Five new d3 publications and two representative d1 publications passed both fresh process verification and separate Python arithmetic. Same-source replay, scoring identity, scope over all topologies, tree provenance and strict improvement over the best prior receipt govern replacement. Ties keep their previous owner. The tree column is the best historical upper bound for this proof study.

| Case | Global lower | Tree | Gap |
|---|---:|---:|---:|
| d1 | 11,007 | 11,870 | 863 |
| d2 | 490 | 493 | 3 |
| d3 | 7,935 | 9,364 | 1,429 |
| d4 | 11,043 | 14,229 | 3,186 |
| d5 | 392 | 392 | 0 |
| d6 | 839 | 853 | 14 |
| d7 | 4,208 | 4,247 | 39 |
| d8 | 2,213 | 2,217 | 4 |
| d9 | 1,770 | 1,770 | 0 |
| d10 | 604 | 629 | 25 |

The [receipts](../../../ogi-phylo-results/atg-shift.vh99z6DD/records/grade/receipts.tsv) include both sides of each interval. The [arithmetic](../../../ogi-phylo-results/atg-shift.vh99z6DD/records/grade/arithmetic.tsv) audits the new proofs. A native publication at 7,935 relative to the d3 bank premise of 7,934 reproduces the existing record. The same qualification applies to d1 at 11,007 from 11,006. Already closed d5 and d9 received replay only.

## Experiment

Each arm restarts on the same first expansion from the [previous bank study](construct_records.md). Zero discovery rounds isolate projection import and converged packing. The command keeps width 16, 24,000 groups, the 16,384 pivot cap, 120 billion work units, 4 GiB and 480 seconds per call. Costs vary within these limits. Pricing uses full site and occurrence assignments from the following round. Their scores on the starting banks were 8,150 on d3 and 11,215 on d4, both above the record. The five smaller cases used record-cost assignments. All assignments passed exact substitution.

The base arm imports no new projections. Three policies take at most 64 distinct new inequalities in input order, by violations alone or by combined violation and equality scores. The d3 and d4 inputs hold 59 and 16 historical recipes. Seven d3 duplicates leave 52 new rows. Small cases use [new binary projections](shift_records_cells.py) sorted by cumulative positive packing mass over the pricing rounds, then by site indices. Input order is therefore an informed comparator. A separate expanded arm imports up to 2,048 new binary projections per case, including on d3 and d4 where the source of candidates changes.

The [pricing kernel](shift_records_cells.cpp) polarizes binary sites against the fixed reference. For pairs it seeks all four gametes. For triples it seeks six to eight occupied corners of the binary cube. If two pair projections each missed a cell, at least three corners would be absent. Thus every eligible triple has an anchor participating in two conflicting pairs. Bitsets enumerate those neighborhoods. With the reference providing the zero corner, one tip per other occupied corner suffices. The panel adds a spare tip if needed for the four-tip minimum. For $k$ occupied profiles on $m$ such sites the excess is $k-1-m$. At least $k-1$ state changes are needed to connect them, and the occupied cube remains connected after deleting up to two corners in dimension three. The native importer and an independent exhaustive Sankoff calculation checked each proposed debit.

Each pricing step retains a maximally violated pair and triple per site when available, then resolves the fractional covering problem. The caps were ten steps on smaller cases and four on d3 and d4. This offline discovery cost is separate from native work. Across the 35 primary trials, the importer read 34,737 proposals and kept 12,819 counting repeated arms. Each nonempty arm eliminated **all 110** incoming point occurrences across seven cases. That observation alone cannot distinguish the policies.

## Exact LP and checked charge

The table gives unrounded LP optima. Every column has a feasible rational packing and a matching rational covering assignment checked against the fixed integer bank. These upper limits on fractional packing apply only to that finite system. They do not upper-bound parsimony.

| Case | Base | Input order | Violations | Combined | Expanded |
|---|---:|---:|---:|---:|---:|
| d3 | 249835272/31489 | 9521089/1200 | 9822533/1238 | 9521089/1200 | 249835272/31489 |
| d4 | 2848711/258 | 5366513/486 | 5697467/516 | 5366513/486 | 2848711/258 |
| d2 | 488 | 488 | 488 | 488 | 488 |
| d6 | 838 | 838 | 838 | 838 | 838 |
| d7 | 4203 | 4204 | 4203 | 4203 | 4205.25 |
| d8 | 2207 | 2208 | 2207 | 2207 | 2208 |
| d10 | 602 | 602 | 602 | 602 | 602 |
| Native work in billions | 10.156 | 10.175 | 10.547 | 10.180 | 10.019 |

All native solves reported numerical convergence. The native rational charge before modular correction matched the exact LP on 33 banks. The two exceptions were d3 base and expanded, where charges of 7,934.04908955 and 7,934.04908878 fell slightly short of 7,934.04909651. All three values round up to 7,935. The first independent d3 base refit hit a 45-second solver limit and succeeded on retry with a 180-second allowance.

Adding 28 pure equality contacts to 21 violated rows raised the d3 LP by 0.04616. On d4 adding five to eight raised it by 0.60511. Both achieved the full historical pool values. The native d4 violation-only charge plus 1/3 rounds to 11,042, while combined plus 7/486 rounds to 11,043. The starting bank alone also reached 11,043 after its larger modular increment of 82/129. The command retained 11,043 throughout. The [trial ledger](shift_records.tsv) separates numerical convergence, native charge, native modular increment, candidate rounding, retained lower endpoint, independent charge, independent bonus and solver status. In the repository copy, omitted projection counters on the base arms are displayed as zeros.

## What blocks further improvement?

An integer assignment satisfying every bank row at cost $B$ caps any sound consequence of that bank alone at $B$. Such assignments need not represent phylogenetic trees. The first eight-second searches imposing equality at the record found all five smaller combined assignments and four expanded ones. Direct minimization subsequently found [integer assignments](../../../ogi-phylo-results/atg-shift.vh99z6DD/records-small/) matching the ceiling of every smaller combined and expanded LP, including [expanded d8](../../../ogi-phylo-results/atg-shift.vh99z6DD/records-caps/d8-expanded.json). Their costs in d2, d6, d7, d8 and d10 order were 488, 838, 4,203, 2,207 and 602 for combined. Expansion moved only d7 and d8 to 4,206 and 2,208. Each falls short of its independent historical cutoff proof.

The [companion d3 assignment](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d3/stop.txt) verified at 7,935 on the base and all three historical import arms. Additional 20-second minimizations returned feasible costs of 7,988 on d3 expanded, 11,076 on d4 combined and 11,103 on d4 expanded. All three reached the time limit. Feasibility at record cost remains unresolved on these three portfolios.

## Do deletion witnesses identify the useful rows?

For d7 and d8, restrict the expanded portfolio to the 38 and 18 imported rows carrying positive mass in one exact LP packing. For each of these rows, search for a point at the historical target satisfying every other retained inequality and violating just that row. The [feedback experiment](shift_records_drop.py) used 1.5 seconds per search. It found 22 checked d7 assignments and all 18 d8 assignments. Sixteen d7 searches timed out. These points isolate one deletion relative to the paid subset. They can still violate other offers.

| Case | Price panel or direct import | Cap | Paid rows recovered | Native charge | Work |
|---|---|---:|---:|---:|---:|
| d7 | Original | 38 | 10 | 4203 | 1,895,702,122 |
| d7 | Deletions | 38 | 8 | 4203 | 1,899,733,075 |
| d7 | Paid subset | 38 | 38 | 4205.25 | 1,865,593,563 |
| d8 | Original | 18 | 6 | 2207 | 421,707,789 |
| d8 | Deletions | 18 | 2 | 2207 | 422,335,620 |
| d8 | Paid subset | 18 | 18 | 2208 | 396,426,336 |

Combined ranking covered every point on both panels but selected many alternatives outside the paid subset from 2,048 offers. Importing the paid subset directly recovered the entire expanded charge. This diagnostic uses hindsight and pays for a full refit before compression. The recovered subset need not be unique or minimal. A useful next policy would preserve the previously certified combination, then rank additions using counterexamples and exact marginal packing gain. Any further proof gain on these smaller cases requires information beyond the expanded banks. Restoring the branch conditions of the incumbent cutoff proofs is a concrete next source.

## Recheck

The [archived primary report](../../../ogi-phylo-results/atg-shift.vh99z6DD/records/run.json) pins the producer, prior ledger and all files under the study. Its SHA-256 is `1afdb9bde4908a2a12e54a6c5dbfb9228692a5da85faa1539c752330e1c981ff`. The following checks replay all receipts, selections, exact solutions and supplemental assignments with the sibling results archive.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD
T="$Q/records"
L="$Q/combined/install/bin/larch3"
python -B -m unittest discover -s docs/atg -p 'shift_records*test.py'
python -B docs/atg/shift_records_grade.py "$T" "$L" --check --jobs 2
python -B docs/atg/shift_records_drop.py "$T" "$L" "$Q/records-deletions" --check
python -B docs/atg/shift_records_caps.py "$T" "$Q/records-caps" --check --d3
python -B docs/atg/shift_records_caps.py "$T" "$Q/records-small" --check --cases \
  d2-combined d6-combined d7-combined d8-combined d10-combined \
  d2-expanded d6-expanded d7-expanded d10-expanded
~~~

To repeat the primary trials, use a fresh sibling of the records directory in the same archive. The historical projection pools come from the [companion setup](shift_points.md). To repeat the supplementary runs, supply fresh output paths, omit the check switches, and pass `--seconds 12` to the small-cap run. Time-limited search outcomes may differ.

~~~sh
A=../ogi-phylo-results
T=$(mktemp -d "$Q/fresh.XXXXXXXX")
python -B docs/atg/shift_records.py "$A" "$T" --jobs 2
c++ -std=c++20 -O3 -shared -fPIC docs/atg/shift_records_cells.cpp -o "$T/cells.so"
python -B docs/atg/shift_records_cells.py "$T" "$T/cells.so"
python -B docs/atg/shift_records_cells.py "$T" "$T/cells.so" --cases d4 d3 --rounds 4 --seconds 50
python -B docs/atg/shift_records_run.py "$T" "$L" --jobs 2
python -B docs/atg/shift_records_refit.py "$T" "$L" --jobs 2
python -B docs/atg/shift_records_grade.py "$T" "$L" --jobs 2 --extra \
  d1,points/release/choice68.learned.5.all,11007 d1,points/release/pool.learned.6.violating,11007
~~~
