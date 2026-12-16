# Closing three finite systems and then surpassing them

The [previous comparison](shift_records.md) left three integer questions open. **Each of those banks admits an integer assignment at its old record.** The same records can nevertheless be improved with additional shared-topology constraints. The strongest verified d3 endpoint rose from 7,935 to 7,938. The d4 endpoint rose from 11,043 to 11,044.

[Historical intervals](resume_records_intervals.tsv) · [Integer searches](resume_records_int.tsv) · [Receipt owners](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/extra.txt)

## What the assignments settle

Write the finite bank as $Ax \ge b$, with nonnegative integer $x$ comprising site excesses and occurrence columns. The cost is $B+c^Tx$, where $B$ is the singleton baseline and $c$ charges only site coordinates. The [search](resume_records_int.py) takes an exact packing $y$ with $A^Ty \le c$ and a matching rational cover. If the goal is $G$, every admissible assignment at that cost must satisfy

$$
(c-A^Ty)^Tx + y^T(Ax-b)=G-B-b^Ty.
$$

Both sums on the left are nonnegative. Dividing the remaining room by each positive coefficient and rounding down bounds the corresponding integer column or integer row slack. The code works with integer-scaled rows and accounts for recipe divisors before applying this identity. It merges identical columns of the same role, then tries three heuristics in order.

1. Round each positive fractional cover coordinate up or down. Keep integral coordinates fixed.
2. Free the positive support within the packing limits.
3. Include the support of the previous feasible, more expensive assignment.

| Fixed bank | Inequalities | Earlier assignment | Search that succeeded | Columns retained | Fixed within search | Checked integer cost |
|---|---:|---:|---|---:|---:|---:|
| d3 expanded | 12,954 | 7,988 | Rounding | 466 | 296 | 7,935 |
| d4 combined | 10,230 | 11,076 | Rounding | 449 | 216 | 11,043 |
| d4 expanded | 12,265 | 11,103 | Union of supports | 650 | 0 | 11,043 |

On expanded d4, the solver rejected the restricted rounding box and reached a 30-second limit on the positive support. The third search succeeded. Every accepted vector was expanded to original coordinates, checked by direct Python integer dot products and checked again by sparse substitution. The [assignments](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/primary/) forbid stronger consequences of these individual integer systems. They need not be trees. The valid all-topology lower bounds continue to come from checked receipts.

## A ceiling for every two-site projection

We merged the two prior import banks called **all** and **expanded** with the earlier **third** and **frozen** checkpoints. Primitive witnesses are deduplicated and each rounded-cut reference remapped. The resulting analysis files support repricing. A newly issued proof carries its selected recipes and must verify against the original source.

For a pair of characters, form a bipartite graph on their observed states, including the fixed reference. A distinct two-site profile supplies one edge. Write $e$ for edges, $v$ for vertices and $k$ for connected components. The minimum joint excess is precisely the cycle rank $e-v+k$.

* On any tree, contracting the constant regions for either site gives a collection of connected regions. The incidence graph between the two collections of regions is a tree. One proof starts at the root and attaches leaves one edge at a time. If an edge changes both characters, subdivide it into two single-character changes first. Every new region adds one vertex and one incidence. Identifying regions with equal states can create at most one independent cycle per identification. Removing unobserved incidences cannot increase cycle rank. The total identifications equal the sum of the two excesses.
* To attain the bound, choose the more expensive site. Within each connected component, join the observed profiles sharing one expensive-site state, changing only the cheaper site. Contract these groups and connect them along a spanning tree using shared cheaper-site states. Connect the components with one change of each site. This uses exactly one fewer expensive-site change than its number of states, and puts all excess on the cheaper site. Attach repeated labels at zero cost and root at the reference profile. Resolving multifurcations by zero-cost edges preserves the cost.

Consequently any positive weighted pair has minimum weighted excess equal to its cycle rank times the smaller weight. Restricting observations to a tip subset deletes edges, so a cover for the full unweighted inequality also covers every such weighted subset. States observed once cannot enter a cycle. The [independent checker](resume_records_pairs.py) tests all pairs of sites having at least two repeated states. The remaining pairs have zero cycle rank.

| Merged inputs | Bank rows | Informative pairs | Positive cycles | Maximum rank | Exact fractional optimum before and after every pair |
|---|---:|---:|---:|---:|---:|
| [d3](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/pool/d3/union.audit.json) | 26,027 | 2,639,253 | 138,267 | 3 | 9521089/1200 |
| [d4](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/pool/d4/union.audit.json) | 22,160 | 1,072,380 | 263,539 | 9 | 1203601/109 |

The proof compares a feasible packing on the merged bank alone with a matching rational covering vector satisfying that bank **and all full pair inequalities**. The common denominators are 1,228,800 on d3 and 1,744 on d4. This caps unrounded fractional packing on these systems. It leaves room for integer strengthening, new higher-order constraints and different bank construction.

## How triples changed the result

We retained the merged bank and repeatedly repriced up to seven named tips with a common topology, using [the projection generator](resume_bridge.py). The LP accumulated pair and triple candidates, including binary contrasts within multistate sites and triples with one doubled coefficient. After each refit the next pass used the updated site prices. For selected checkpoints, only positively charged additions were materialized. Each admission required an exact Sankoff calculation on the named tips and fixed reference, followed by rational packing reconstruction, modular correction and ordinary certificate replay.

| Snapshot | Total proposed rows in LP | New paid rows | Exact charge | Modular increment | Verified lower |
|---|---:|---:|---:|---:|---:|
| [d3 after five refits](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/new/d3/summary.json) | 20,635 | 5 | 15871/2 | 167/274 | 7,937 |
| [d3 after nine refits](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/stronger/d3/summary.json) | 25,905 | 31 | 543656729/68496 | 838/4281 | 7,938 |
| [d4 after thirteen refits](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/new/d4/summary.json) | 17,489 | 14 | 29021885/2628 | 161/1314 | 11,044 |

The first five d3 rows are unit-weight triples. Their packing reached 7,935.5 and the modular correction crossed a second integer boundary. In the later d3 portfolio 28 of 31 additions are triples and two of those double one coefficient. Thirteen of 14 d4 additions are triples. The two-site ceilings isolate a contribution from higher-order agreement in the unrounded objectives. These retrospective checkpoints establish proof strength. They give no guarantee of finding a minimum support or predicting the best stopping point.

The [pair pricing pass](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/price.py) used a persistent HiGHS covering LP, adding a most violated pair per anchor before each resolve. The [d3](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/tri-long.py) and [d4](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/tri.py) triple passes seeded a fresh LP with that catalog and kept earlier constraints during each subsequent solve. The original d3 attempt reached a 130-second limit, then succeeded with a 480-second allowance. The published d3 checkpoint was taken before the last refit. Both the pricing snapshots and their selected supports are archived. The dense pair screen and the simplex trajectory are discovery aids. Independent integer checks and native proof replay establish the conclusions.

An exploratory four-site [follow-up](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/star.py) retained earlier positive supports and added star-shaped projections. The d3 numerical objective reached 7,937.3274 before timing out on the third refit. The d4 numerical objective was 11,043.4463 after nine refits. Neither produced a further verified gain. These numerical objectives are excluded from the ledger.

### Native transfer on d4

We offered the same [14 recipes](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/new/d4/pool.txt) directly through the [previously installed projection importer](../../../ogi-phylo-results/atg-shift.vh99z6DD/final/install/bin/larch3), with zero discovery rounds, full admission and convergence enabled. The original 16 advisory assignments were stale on the combined and expanded starting banks. Full admission in input order uses no live-point ranking. All 14 rows were admitted in every arm.

| Starting bank | Charge | Increment | Retained lower | Native work |
|---|---:|---:|---:|---:|
| First expansion | 5167733/468 | 49/117 | 11,043 | 1,644,754,579 |
| Combined historical import | 140338597/12708 | 1/9 | 11,044 | 2,733,868,168 |
| Expanded binary import | 5167967/468 | 49/117 | 11,044 | 2,738,243,268 |

The two successful arms included publication and replay costs. The [direct comparison](../../../ogi-phylo-results/atg-resume.GAZBbePV/records/direct/d4/) excludes discovery and the earlier merged-bank refits. The transferred bundle was valuable specifically with complementary retained rows.

## Reproduction

The following commands run from the source checkout. They verify the original assignments without a new mixed-integer search, independently check the full pair ceiling, and reconstruct sparse proposals from saved prices. The [separate ledger replay](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/records/grade/receipts.tsv) covers all 24 historical receipt entries and twelve additional publications. It checks full proof scope and dataset identity. It accepts a new owner only for strict improvement over the previous ledger.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=../ogi-phylo-results
Q="$A/atg-resume.GAZBbePV"
T="$Q/records"
python -B -m unittest discover -s docs/atg -p 'resume_records*test.py'
python -B docs/atg/resume_records_int.py "$A" "$T/primary" --check
python -B docs/atg/resume_records_pairs.py "$A" "$T" --check
python -B docs/atg/resume_records_project.py "$T" d3 "$T/new" --check
python -B docs/atg/resume_records_project.py "$T" d4 "$T/new" --check
python -B docs/atg/resume_records_project.py "$T" d3 "$T/stronger" --check
python -B docs/atg/resume_records.py "$A" "$Q/final/install/bin/larch3" "$Q/final/records" --check --jobs 3
~~~

For fresh integer searches, use a new output directory and omit the check flag. For fresh recovery from a saved LP snapshot, pass its enclosing directory with the snapshot option and write to a new output. For fresh ledger replay, supply a new output directory and the entries from the archived list.

~~~sh
D=$(mktemp -d)
python -B docs/atg/resume_records_int.py "$A" "$D/primary"
python -B docs/atg/resume_records_project.py "$T" d3 "$D/reissue" --snapshot "$T/stronger" --binary "$Q/final/install/bin/larch3"
python -B docs/atg/resume_records.py "$A" "$Q/final/install/bin/larch3" "$D/replay" --jobs 3 --extra $(cat "$T/extra.txt")
~~~
