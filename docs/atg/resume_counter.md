# Target-aware pricing and minimum projection portfolios

**A target can be much easier to retain than a maximal fractional packing.** Native Larch3 now goes from 73 historical d1 offers to five checked additions, reproducing 11,007 from the earlier 11,006 premise. The five remain together when all 73 are offered again with a fresh feasible assignment. The new native target stage reaches 30 of 2,048 additions on d7 and 15 of 2,048 on d8 while preserving their maximum fractional charges. Further offline analysis proves the exact minimum sizes **28 and 15** respectively. Native reimport also attains the 28-row d7 value.

The [strongest unrestricted lower bounds](resume_records_intervals.tsv) are now **11,015, 4,217 and 2,213** on d1, d7 and d8. The gains on d1 and d7 come from separate work extending or changing the proof system. These retention trials use the older inputs for controlled comparisons. The size certificates below apply to a fixed finite set of inequalities at specified rational charges. They place no restriction on proofs using new cuts or other information.

## Using the native solver

~~~sh
larch3 joint --widen-counter SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
  [WITNESS] [--panels TIPS COUNT] \
  [--bank-out NEW [--bank-in OLD] \
   [--projections FILE LIMIT MODE [--target N D]] [--rounded FILE]] \
  [--converge] --points FILE
~~~

The [projection format and the three admission modes](shift_counter.md) remain unchanged. Set ROUNDS to zero to isolate a repack. Pass a full projection pool in `all` mode with LIMIT large enough for it. LIMIT and `proj_kept` refer to the slate considered **before** thinning. With no target the admitted slate remains intact.

* `--target 0 1` keeps new rows with positive mass in the full checked packing. This makes a useful control and continuation checkpoint.
* `--target N D` for positive integers asks for total charge N/D including the base and **before** modular correction. For a strict increase from B, try a target a little above B. For example, `--target 132073 12` asks for 11,006 + 1/12.
* Specify `--rounded` after the target. Its primitive ordinals refer to the **compacted** bank. The requested target guides the projection stage before these additional cuts. The subsequent ordinary repack includes the checked cuts.
* Use the original receipt and source on each continuation. Import the last bank via `--bank-in`. Only newly admitted projection rows can be dropped. Previously retained projections, old cuts and every ingredient survive. Each round of further discovery can add rows to that bank. The checkpoint stores the inequalities. The next process reprices them.
* Keep the best separately verified receipt for each historical source. A low requested target can deliberately give up some fractional charge, even an integer endpoint relative to the full exploratory fit. A proof is published only on a strict gain against its own input receipt and only after independent verification. A bank snapshot alone earns no bound.

## How thinning works

The [native revised simplex](../../src/topology_certify_repack.cpp) first maximizes charge over the admitted slate. Let y be nonnegative row masses on the integer-scaled rows, b their right-hand sides, A the coefficient matrix and c the site capacities with zeros on occurrence columns. Let h = N/D minus the base. When the preliminary checked charge reaches the target and numerical pricing converged, add the single slack for

\[
-b^T y\le-h,\qquad A^T y\le c.
\]

The new slack starts in the basis, leaving the old active inverse intact. The solver minimizes total mass on the new projections. It then minimizes the same mass weighted by \(1/(y_i^{(1)}+1/200)\), using the unscaled first-pass solution. Only the objective and reduced prices change between passes. This reuses the costly basis. The coefficient row encoding the target lives entirely inside the pricing solver.

[Support retention](../../src/topology_certify_target.cpp) compares replayed rational packings using integer cross products. Start with the full fit. Replace it only with a strictly smaller new support that reaches the target exactly or exceeds it. If the full checked charge falls short, keep its positive support and report a miss. Failure to reach the target does not establish infeasibility.

A numerical solution can nominate zero new rows but lose a fraction during exact capacity repair. If no checked candidate already meets the target with zero additions, one recovery solve maximizes charge with the entire candidate slice disabled. The same exact test guards its admission. On d1 the original pilot had proposed zero new rows on restart and still added seven because the repaired charge missed the requested margin. Recovery reproduces the prior five-row bank byte for byte.

Finally the importer remaps old cut ordinals, checks live points on the retained rows and runs ordinary repricing with a checked warm selection. This recomputes capacities and scores without the target constraint. Points violated only by discarded proposals remain available for future search. The standard modular DP and independent ordinary receipt verifier run on the real inequalities. No floating estimate or requested charge authorizes publication.

| Diagnostic | Interpretation |
|---|---|
| `target_n`, `target_d` | Requested total rational charge, or 0/1 |
| `target_full_n`, `target_full_d` | Initial checked packing before thinning. Zero denominator indicates no packing |
| `target_passes`, `target_solved` | Penalty solves attempted and numerically converged |
| `target_first`, `target_second` | Positive new row counts after conversion on these passes. Check the pass counts for skipped solves |
| `target_kept` | Number of retained new proposals |
| `target_stage` | 0 full, 1 unit penalty, 2 reciprocal penalty, 3 recovered prefix |
| `target_fallback` | Full checked packing unavailable or below a positive request |
| `target_reached` | Checked ordinary charge after compacting and any rounded imports reaches the request |
| `proj_covered`, `point_eliminated` | Advisory coverage on the initial slate and actual retirement on the final bank |

The pivot limit applies separately to each solve. `solves`, `pivots` and `converged` include all stages. They share the original work budget, memory limit and deadline. At zero discovery rounds this costs at most five solves. The [CLI tests](../../tests/topology_certify/counter_cli.py) cover an unattainable request, positive-support retention, fractional and low targets, input validation, retirement after pruning, continuation and interruption.

## Evidence at fixed budgets

The [replication driver](resume_counter.py) uses the [same initial banks](shift_records.md), original pricing assignments and offers with width 16, 24,000 groups, zero discovery rounds, extended pricing, 120 billion work units, 4 GiB and 480 seconds per call. All target runs include a full solve before attempting compression. The controls compare retained size, charge and total work. The native timings exclude the separate Python verification and offline proposal work.

| Case and method | Retained new rows | Unrounded charge | Native work |
|---|---:|---:|---:|
| d1, 11,006 + 1/12 | 5 | 66,037/6 | 3,890,309,712 |
| d1, same request on restart | 0 | 66,037/6 | 2,580,966,227 |
| d7, all | 2,048 | 16,821/4 | 1,951,602,283 |
| d7, paid support | 31 | 16,821/4 | 1,974,822,996 |
| d7, exact target | 30 | 16,821/4 | 1,985,603,618 |
| d7, same request on restart | 0 | 16,821/4 | 1,982,656,058 |
| d7, offline minimum reimport | 28 | 16,821/4 | 1,889,205,437 |
| d8, all | 2,048 | 2,208 | 510,980,686 |
| d8, paid support | 16 | 2,208 | 512,435,397 |
| d8, exact target | 15 | 2,208 | 657,637,213 |
| d8, same request on restart | 0 | 2,208 | 649,339,890 |

On d1 the unit pass kept seven rows. The reciprocal pass found five. The final ordinary refit added a modular 1/3 to 66,037/6. A separate verifier process and independent arithmetic checked publication at 11,007. This reproduces the [minimum cardinality](shift_points.md). The earlier full import consumed 1.53 billion work units. Here compression cost more than importing the whole panel.

On d7 and d8 the ordinary target runs needed no modular increment. The offline d7 reimport changed basis and added 1/4. Both d7 outcomes round to 4,206. The old independent cutoff proofs remain stronger. The restart tests use a fresh assignment satisfying all offers at 11,007, 4,206 and 2,208 respectively. All three compacted snapshots round-trip byte for byte on reoffering the complete menu.

## Certifying minimum size on a fixed score face

The [offline checker](resume_counter_face.py) supplies a practical steering technique. Consider all feasible rational packings with charge at least the requested target. For every new projection j, at least one unit of a site capacity is consumed per unit of mass and all site coefficients in the entire system are nonnegative. Hence \(0\le y_j\le1\). Two further LPs per queried coordinate can sharpen these ranges on the target face.

1. Minimize y on the coordinate. If the minimum is positive, every qualifying portfolio must pay for that row. Collect such rows in F.
2. Maximize y on other promising coordinates to get upper bounds \(u_j\). One is always a safe default. Remove any coordinate certified to have zero maximum.
3. Solve one final LP minimizing the sum of \(y_j/u_j\) over optional **new** rows, with zero fees for F and the starting bank. Every positive optional coordinate pays at most one. Therefore the minimum support is at least
\[
|F|+\left\lceil\min\sum_{j\,\mathrm{optional}} y_j/u_j\right\rceil.
\]

This lower bound can meet a sparse primal solution. Its value requires neither uniqueness of a selected basis nor an integer solver's declaration of optimality. For a penalty vector λ, each LP archives a packing and a nonnegative cover x with scalar \(t\ge0\) satisfying \(Ax+\lambda\ge tb\). The checker verifies every original column and row and equality of the objectives \(\lambda^Ty=ht-c^Tx\) using rational arithmetic. A negative unit fee certifies a maximum. An independent covering assignment also caps each full bank's unrounded score.

* **d8** has minimum total new mass 15 at 2,208. Unit capacities already require 15 rows. The compact native bank has exactly 15, with an independent reconstructed packing at that charge.
* **d7** has minimum mass 147/8 at 4,205.25, giving only 19 rows by the unit argument. At this same target 21 rows have strictly positive minimum masses. Six optional recipes at zero-based positions 64, 69, 71, 92, 93 and 99 have certified upper bounds 1/8, 1/4, 1/4, 3/8, 1/4 and 1/4. Pricing with these six bounds and zero fees on the mandatory rows yields **7** as the exact minimum optional objective. The attaining packing uses exactly 28 rows. A native refit from these 28 proposals reproduces the full charge.

The [certificate summary](../../../ogi-phylo-results/atg-resume.GAZBbePV/counter/min/minimum.json) records the positive minima and the attaining d7 indices. The discovery loop starts at unit fees, solves coordinate maxima only for fractional active rows, and reprices with the improved upper bounds until the next support reveals no more limits. It then tests positive minima in the last support. A shortlist of coordinate solves is enough for a valid bound. Missing a useful limit can weaken it. The complete search and the shorter witness-only check both use exact substitution.

This suggests a next native experiment. Reuse the active basis to probe a few row extrema after a first sparse solve, beginning with fractional rows shared by several tied supports. Spend more probes only if the weighted estimate of necessary size remains below the smallest recovered support. Compare amortized restart work, additional proof opportunities and retained bytes. These experiments establish small support and repeatability. They have yet to demonstrate a net speedup or a stronger unrestricted lower bound.

## Reproduction

The [d1 trials](../../../ogi-phylo-results/atg-resume.GAZBbePV/counter/d1/trials.tsv) used the component build with prefix recovery. The [integrated release](../../../ogi-phylo-results/atg-resume.GAZBbePV/counter/d1-final.log) replayed both proofs. It also produced the [d7 and d8 trials](../../../ogi-phylo-results/atg-resume.GAZBbePV/counter/release/trials.tsv). With the previous and current archives installed beside the repository, run the following checks from its root.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
A=../ogi-phylo-results
Q=$A/atg-resume.GAZBbePV
D=$Q/counter
L=$Q/final/install/bin/larch3
python -B docs/atg/resume_counter_face.py "$A/atg-shift.vh99z6DD" "$D/min" --check --discover
python -B docs/atg/resume_counter.py "$A" "$D/d1" "$D/retry/larch3" --check \
    --cases d1 --branches sparse resume --verifier "$L"
python -B docs/atg/resume_counter.py "$A" "$D/release" "$L" --check \
    --cases d7 d8 --minimum "$D/min"
python -B tests/topology_certify/counter_cli.py "$L"
~~~

Omit `--discover` to check just the short support proof. To repeat the numerical searches omit `--check` and use fresh output directories. Include `--discover` for coordinate discovery. Different LP bases can change the support and the diagnostic path. The native script also offers an exploratory sweep of d1 margins when no branch filter is given.
