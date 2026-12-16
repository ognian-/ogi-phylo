# Iterative separation and recovery of a packing

The [earlier search](phase_counter.md) could exclude all the sampled counterexamples while leaving the best proof unchanged. It reused stale site preferences across rounds and kept only the subset of proposals needed in a successful receipt. Two changes let us isolate the causes. A restart can carry every admitted inequality across calls, including unpaid cut ingredients. A separate pricing option can spend longer reconstructing a basis for a known feasible packing before opening the enlarged row set.

## Native interface

~~~sh
larch3 joint --widen-counter SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
  [WITNESS] [--panels TIPS COUNT] [--bank-out NEW [--bank-in OLD]] [--converge] --points FILE
~~~

Keep the **original** source, receipt and witness for each continuation. Give each new output its own unused path. Retain all previously verified receipts and compare the highest verified endpoint across runs. A checkpoint does not carry an incumbent packing. A new proof must strictly improve the supplied receipt and survive ordinary independent replay. A tie leaves the proof output absent. Check the reported status and both publication flags. The snapshot can be written before final publication of the separate receipt. A snapshot on its own earns no bound.

1. With `--bank-out`, set ROUNDS to zero to export or repack without adding rows. An ordinary `POINTS1` file with a single zero vector suffices for an initial export. Full pricing still runs on the initial bank, and the meter includes intake, discovery, replay and output work.
2. Solve the exported integer constraints externally. The [replacement generator](construct_records_bank.py) attempts to find feasible assignments at the target budget, then checks every coefficient and recomputes the objective. A repaired point above the target can guide discovery. Record the original target as unresolved whenever its feasibility remains unknown.
3. Pass full assignments in `POINTS2` and the last snapshot via `--bank-in`. Use one round for a clean feedback boundary. Re-evaluate the survivors and regenerate against the new bank. In a multi-round invocation the admitted bank only grows. Previously eliminated full assignments stay excluded.
4. Optionally add `--converge` to reprice the same bank at zero rounds or search with the extended solver. Pricing affects which inequalities are generated. Compare snapshots byte for byte before attributing a difference solely to the solver.

### Exchange formats and checks

`POINTS1` retains the previous site-only semantics. The new `POINTS2 COUNT COLUMNS` takes 1 to 64 dense unsigned 32-bit assignments in bank order, with the same whitespace and 64 MiB limits. Every assignment includes site excess and the occurrence variables. The objective tested externally is the base plus the sum of site coordinates. Larch3 accepts any objective and tests all inequalities using checked signed 128-bit sums. It discards stale assignments before proposing a row, retires each covered point immediately, then checks survivors again on every rebuilt bank. It skips discovery when none survive. Neither feasibility in this relaxation nor a solver timeout demonstrates the existence or absence of a topology.

With `--bank-out`, `point_initial` and `point_stale` describe the initial full assignments. After each repack, `point_eliminated` and `point_live` partition those initially feasible. The elimination count includes incidental exclusions from incidence and mixed rows. The site-only `point_covered` metric is specific to direct projection pricing. `pack_n/pack_d` gives the last available packing's exact total including the base, and `pack_extra/pack_d` gives the modular increment with modulus `pack_prime`. A zero denominator indicates the final solve did not supply a packing. The prior proof can still be stronger.

Each `BANK1` file is canonical ASCII, with one space between fields and one LF per line. Its size limit is 256 MiB.

~~~text
BANK1 SITES COLUMNS BASE PRIMITIVES CUTS
R RHS DIVISOR COUNT column value ...
P KIND INDEX COUNT block tip ...
K DIVISOR COUNT row multiplier ...
~~~

* The first section contains PRIMITIVES + CUTS integer inequalities, in that order. Each `R` means the sum of its signed integer coefficients times the coordinates is at least RHS. The divisor scales both sides for fractional packing. Column IDs start at zero. Site excess occupies the first SITES columns. Block occurrences follow by block ordinal and distinct genotype in order of first observed rank, including the fixed reference last in the rank sequence.
* The next PRIMITIVES lines encode weight, clause, bridge, incidence or shared shape as KIND 0 through 4. For incidence, INDEX is the debit and the pairs are block and representative rank. Their order matches the corresponding row columns. For a shared shape, INDEX counts leading pairs of zero and rank. The remaining pairs give one-based site and positive factor.
* The final CUTS lines give the rounding divisor and the sparse multipliers on primitive ordinals. No cut can reference another cut.

On import, the [reader](../../src/topology_certify_counter_bank.cpp) restores the original receipt and ordinary banks first. It considers only proposed extra incidence and shape recipes and additional cuts on primitives. The native implementation rebuilds every row including shared shape prices, recalculates cut coefficients and compares the entire serialized snapshot byte for byte. Invalid recipes, stale coefficients or modified prefixes cannot silently replace the premise. The snapshot covers all **admitted** inequalities. The earlier unfiltered nomination trace remains a different and larger experiment.

The [CLI regression](../../tests/topology_certify/counter_cli.py) enumerates a replacement binary site support after every step on a four-triangle fixture. With one new point and one stale point per call the endpoints were 16, 16, 16, 18 and 20 including the start. The final zero-round reimport also reached 20. The test rejects tampered coefficients and recipes, preserves existing files, checks interruption, and distinguishes identical sites whose occurrence assignments differ on a bridge.

## Exact limits of the fixed LPs

For the [record comparison](construct_records.md), we saved [32 rational covering assignments](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/ceiling). Each assignment has nonnegative entries and satisfies every integer inequality in its own snapshot. If the rows are $Ax\ge b$ and $c$ charges one per site and zero for occurrence variables, then any nonnegative packing $y$ with $A^T y\le c$ satisfies $b^T y\le c^T x$. This gives an upper limit on the plain packing objective on these rows. Fractional assignments do not restrict gains from additional integer cuts or modular inference.

The [price checker](construct_counter_ceiling.py) reconstructs rational values from a numerical LP solution, repairs any deficits, and checks all original coordinates with integers. It matches each snapshot hash and exact objective to the [independently graded rational packing](construct_records_grade.py). Equality held in **all 32 comparisons**. The table shows exact LP values including the base before any modular adjustment.

| Case | First | Refreshed second | Frozen control | Refreshed third |
|---|---:|---:|---:|---:|
| d1 | 33017/3 | 11006 | 11006 | 11006 |
| d2 | 488 | 488 | 488 | 488 |
| d3 | 249835272/31489 | 249835272/31489 | 249835272/31489 | 47358417/5969 |
| d4 | 2848711/258 | 2848711/258 | 2848711/258 | 2848711/258 |
| d6 | 838 | 838 | 838 | 838 |
| d7 | 4203 | 4203 | 4203 | 4203 |
| d8 | 2207 | 2207 | 2207 | 2207 |
| d10 | 602 | 602 | 602 | 602 |

This isolates d1's pooled improvement. None of its four individual banks can give 11,007 by rational packing and a final ceiling alone. On d4 adding the independently checked modular bonus of 82/129 raises the rounded result from 11,042 to 11,043. On the other five open cases the plain packing maximum is below the standing record. Existing proof owners therefore remain essential on restart.

## Why a warm solve could lose the improvement

The [repacker](../../src/topology_certify_repack.cpp) first checks the supplied rational packing, retaining the stronger of it and any new reconstructed solution. The numerical search still starts from the slack basis. By default, the first phase prices only the supplied rows and slack variables for at most as many pivots as there are paid rows. It then admits the entire set of columns. A support of $k$ rows may require more than $k$ pivots to recover a good solution.

On d3 the initial solve converged in 3,164 pivots. The extended bank consumed the next solve's full 4,096-pivot allowance and retained the incumbent. Raising the cap alone to 16,384 in a [scratch relink](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/pivot/d3/stdout) made no difference to that outcome. Both expanded snapshots were byte-identical to the ordinary first-round bank. The [instrumented readback](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/warm/stderr) at the larger cap showed a raw objective of 7,801.362989 and a capacity-checked reconstruction of 7,801.362974. The original feasible packing was 7,933.583366. Starting without warm pricing returned only 7,712.148611. Spending more effort on rounding would have recovered little on these trajectories.

`--converge` keeps the warm subset active until its numerical pricing test finds no improving variable. The full phase then opens. The two phases share one 16,384-pivot limit per solve, the existing work and memory budgets and the wall deadline. The option never guarantees convergence. The field `converged` counts solves ending at a numerical stopping criterion. The separate `converge=1` and `pivot_limit=16384` fields identify this requested policy. The default policy remains available unchanged.

## Installed release follow-up

The [native rerun](construct_counter_run.py) used the original record receipt and the same full assignments on each dataset. The fresh arm built its own bank from scratch and ran one discovery round. The fixed arm imported the default first-round bank and requested zero discovery rounds. Both used width 16, 24,000 groups, 120 billion work units, 4 GiB of budgeted memory and a 480-second deadline. Each solve reached its numerical stopping criterion. These are exploratory runs chosen after the earlier comparison exposed a packing shortfall.

| Dataset and arm | Admitted rows | Pivots | Exact packing before residue | Endpoint | Charged work | Peak bytes |
|---|---:|---:|---:|---:|---:|---:|
| [d3 fresh](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/release/d3/fresh/result.json) | 10,906 | 6,549 | 7934.03951604 | **7935** | 6,068,962,185 | 86,440,562 |
| [d3 fixed](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/release/d3/same/result.json) | 10,906 | 5,617 | 7934.04908955 | **7935** | 4,738,354,580 | 92,329,892 |
| [d4 fresh](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/release/d4/fresh/result.json) | 10,213 | 1,588 | 2848711/258 | 11043 | 3,202,432,804 | 65,692,800 |
| [d4 fixed](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/release/d4/same/result.json) | 10,217 | 1,021 | 2848711/258 | 11043 | 1,291,171,280 | 69,907,610 |

Both fixed-arm snapshots were identical to the default first-round snapshots. Both fresh snapshots differed because the initial packing also affects discovery. Costs include the current invocation and its checkpoint output. Prior generation of input files and the extra independent replays are separate.

**On d3 the native implementation reproduced the external 7,935 record.** The original supplied lower receipt certified 7,934. Positive fractional mass beyond that value was sufficient without any modular bonus. A second native replay and the [independent arithmetic checker](response_proof.py) verified each new receipt. Neither used the newly admitted shared shape, even as a cut ingredient. The fixed-bank solve was within $0.000007$ of the exact rational optimum. The d4 solves both recovered the same optimum and modular bonus as the external refit. Both preserved the existing 11,043 proof.

A useful next experiment is to carry a feasible basis across additions. New columns can enter with zero mass. An implementation would need to handle changed compression classes when a new inequality distinguishes previously identical site columns. The slack-basis restart and the extended pricing mode provide two controls. Test on unseen banks and count the cost of restoring the basis and verifying the resulting packing.

## Reproduction

Run from the repository root with the archived [record study](construct_records.md) available.

~~~sh
Q=../ogi-phylo-results/atg-construct.Ds7nvgQZ
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
python -B tests/topology_certify/counter_cli.py "$Q/release/install/bin/larch3"
python -B docs/atg/construct_counter_ceiling.py "$Q" --check
python -B docs/atg/construct_counter_run.py "$Q" "$Q/counter/release" --check
~~~

For new output, omit `--check`, give the price checker a new directory via `--out` and supply the native driver a new second positional path. The price checker matches each exact upper witness against the recorded packing on the same input hash. The native driver rechecks every improved receipt in a temporary directory containing only the original source, ordinary proof and verifier script, then reconstructs its price in Python.
