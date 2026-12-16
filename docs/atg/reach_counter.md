# Restart a packing from its combinatorial basis

**Larch3 reproduced the earlier d1 bound of 11,015 using only 1,190 row IDs and 1,190 binding column IDs as a restart hint.** The new native path reconstructed all rational masses, checked all capacities, repriced the bank and published an ordinary v5 all-topology receipt. Independent replay and a separate arithmetic audit agreed. The matched positive-only basis produced exactly the same proof bytes. Including **310 extra basic variables at zero mass** reduced native work by 69.1% and turned a pivot-limit stop into numerical convergence on the first pricing scan.

This result concerns the [prior merged d1 bank](resume_points.md). It adds no new global score record. The experiment paid for an external floating LP to nominate the basis. That setup cost is separate from the native work figures. The comparison tests information to preserve when transferring a solved problem into the native loop.

## Why preserve zero mass?

Let A contain the cleared integer inequalities, b their right sides and c the site capacities, equal to one for sites and zero for occurrence variables. The packing variables are y. The covering problem prices variables x. The constraints are

\[
y\ge0,\quad A^Ty\le c,\qquad x\ge0,\quad Ax\ge b.
\]

A primal point can have several bases. Its positive variables suffice for an arithmetic proof. Tight constraints also determine the dual prices used to value additional rows. Keeping a full basis can save the simplex solver from searching across many equivalent representations of the same primal solution.

The [hint generator](reach_counter_hints.py) solved the covering LP on representatives of identical columns. It needed 2,580 representatives for the 21,409 original columns. For the fresh full basis it took the nonbasic covering rows and the basic covering columns, mapping each column back to one original representative. The two sets have 1,190 members each. The positive-only ablation used the **same numerical fit**, dropped the 310 zero-mass rows and used pivoted QR to select 880 independent columns among the 1,190. Neither file supplies scores, inequalities, row masses or prices.

The triplet below uses [one executable](../../../ogi-phylo-results/atg-reach.AOhb4FEy/basic/install/bin/larch3), 4,096 pivots including basis installation, 120 billion total work units, 4 GiB, 480 seconds and zero discovery rounds. All runs start with the same 11,006 premise and the same reconstructed 17,761-row bank. The supplied point was stale on that bank and was retired.

| Restart | Paid rows in output | Pivots | Pricing scans | Converged | Verified endpoint | Native work |
|---|---:|---:|---:|---|---:|---:|
| [Inherited only](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/matched/cold/stdout) | 0 | 4,096 | 4,098 | No | 11,006 | 3,261,798,372 |
| [Positive basis](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/matched/positive/stdout) | 880 | 4,096 | 3,217 | No | 11,015 | 4,924,207,772 |
| [Full basis](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/release/highs/stdout) | 880 | 1,190 | 1 | Yes | 11,015 | 1,519,808,216 |

The full hint occupied 14,921 bytes. Its peak metered memory was 104,362,812 bytes. Its 1,190 simplex pivots installed the starting basis. The next pricing scan found no improving variable. The [broader control table](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/release/trials.tsv) also includes the previous integrated build. Reimporting 881 checked rational weights or reconstructing them from a square system on the earlier support both reproduce 11,015. Each hit the pivot cap. The positive-only control in that table predates the zero-mass extension and cost 880 fewer units than the matched run above.

## What was certified

The [native receipt](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/release/highs/proof.txt) gives the unrounded charge 519724206301/47187365 including base 4,934. An [independent rational cover](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/cover.json) has exactly this cost and satisfies all 17,761 inequalities. Thus the charge is the **exact optimum of plain fractional packing on this fixed bank**, by weak duality. This argument uses the inequalities in the original coordinates and is independent of the reported numerical convergence. The modulus-five correction adds 127144/47187365. Both the uncorrected and corrected charges round up to 11,015. The cover limits only the original fractional problem. Additional inequalities and integer consequences can improve it.

## Refit after discovery

A [combined run](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/combined/highs/stdout) added `--modular 2 32 --separate-projections 2 64` after the full hint. The 64 cuts and 128 triple projections enlarged the bank to 17,953 rows. The native run retained the earlier proof. A [fresh basis](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/combined-refit/highs/hint.txt) on this bank installed 1,197 basic variables and converged on one scan. The [verified refit](../../../ogi-phylo-results/atg-reach.AOhb4FEy/counter/combined-refit/highs/stdout) increased the raw charge from about 11,014.054 to 11,014.105, or 8263445336330/750260256. The modulus-three correction adds 1242844/750260256. The ceiling remains 11,015. This difference suggests that the first priority for repeated separation is to preserve or repair the dual basis across row insertions. Comparing only the integer endpoints would have hidden the fractional gain.

## Native interface

~~~sh
larch3 joint --widen-counter SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
  [WITNESS] [--panels TIPS COUNT] --bank-out NEW [--bank-in OLD] \
  [--projections FILE LIMIT MODE [--target N D]] [--rounded FILE] \
  --warm HINT [--modular PASSES LIMIT] [--separate-projections PASSES LIMIT] \
  [--converge] --points FILE
~~~

`--warm` is optional and requires an output bank. Use the existing [bank protocol](construct_counter.md). The restart refers to the current bank **after** projection selection and rounded import and **before** new discovery. Give one whitespace-delimited file up to 64 MiB in either format.

~~~text
WARM1 SITES COLUMNS BASE PRIMITIVES CUTS COUNT
M ROW NUMERATOR DENOMINATOR
~~~

Supply COUNT strictly increasing zero-based row IDs, counting all primitives before the cuts. COUNT is 1 through 65,536. Each fraction is strictly positive and weights the original inequality. For its cleared integer form divide that weight by the row's stored divisor.

~~~text
BASIS1 SITES COLUMNS BASE PRIMITIVES CUTS COUNT
B ROW COLUMN
~~~

Here COUNT is 1 through 2,048. Both lists are strictly increasing and zero-based. The pairing on each line only transports two equally sized sets. The [native solver](../../src/topology_certify_restart.cpp) reconstructs the square system \(A_{I,J}^Ty_I=c_J\) over the field of order \(2^{64}-59\), then applies rational reconstruction with numerator and denominator bounded by \(2^{31}-1\) on cleared-row masses. Singular systems in this field or values outside the supported range may require another basis or explicit rational input. Zero basic masses are allowed. The positive support must be nonempty.

The original bank is reconstructed before either hint is parsed. The native checker recomputes every site and signed occurrence capacity, all rational arithmetic and the total objective, and checks exact tightness for every named column. A weaker raw charge leaves the inherited selection in place. Input dimensions do not authenticate a bank. A changed hint could describe another valid packing, which is independently checked in full. Malformed or infeasible restarts fail without publishing a new bank. Publication still requires a strict improvement against the supplied receipt and full independent verification.

The [revised simplex](../../src/topology_certify_repack.cpp) installs named rows at the largest available named pivot in absolute value, including degenerate pivots. It sets basic values and residual slacks from the checked rational point. If numerical installation cannot complete, ordinary pricing can restart from the checked support within the remaining budgets. A successful installation is used for the first fit. Later refits reuse checked support. Further basis transport across changed banks remains open.

The `warm_` fields give bytes, hint count, basis mode, field-elimination pivots, checked numerator and denominator (`warm_n`, `warm_d`), acceptance (`warm_used`) and numerical basis installation (`warm_restarted`). The ordinary pivot count includes numerical installation. All stages draw on the shared meter and memory budget. [Regression tests](../../tests/topology_certify/restart_cli.py) include a degenerate basis, a singular matrix, excess load on an unnamed column, an all-zero solution, malformed weights, joint imports, resource stops and replay after deleting the hint.

## Reproduction

The first command checks the [archived trials](reach_counter.py), covering witness, matched controls and all distinct published proofs. The second regenerates the hints using the internal HiGHS interface bundled with SciPy 1.18.1. The native executable has no such dependency. A different LP implementation can choose another optimal basis.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
Q=../ogi-phylo-results/atg-reach.AOhb4FEy
L=$Q/basic/install/bin/larch3
python -B docs/atg/reach_counter.py "$Q" --check
python -B docs/atg/reach_counter_hints.py "$Q" "$Q/counter" --check
python -B tests/topology_certify/restart_cli.py "$L"
python -B docs/atg/reach_counter.py "$Q" --issue --out "$(mktemp -d)" --binary "$L"
~~~
