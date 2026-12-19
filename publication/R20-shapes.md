# R20 · Selecting projections before a full fit

The [d1 saved opening](R20-d1.md) reached **11,031** after one fresh
fit on a bank enlarged by 3,072 shapes. The [d4 proof
restart](R20-d4.md) reached **11,061** with new triples, compact
incidences and rounding cuts. These are warm comparisons. Only a
founder solve includes the cost and decisions of reaching the opening.

Both searches produce the existing `q` recipes. A recipe names the
tips, original site coordinates and positive integer weights. Its
inequality lower-bounds the weighted excess above the singleton
floors on one common tree. The [separator](../src/topology_certify_bridge.cpp)
chooses witnesses. [Exact reconstruction](../src/topology_certify_hybrid_rows.cpp)
recomputes their debits from the observations. Proof credit requires
a feasible packing and independent replay.

## Repeated contrasts on small blocks

A binary contrast uses the reference and one alternate, each observed
at least twice including the fixed reference tip. Two contrasts conflict
if all four combinations occur. The shared reference supplies the
all-reference combination. A triple search starts with two conflicts
sharing one contrast. The occupied three-bit patterns determine the
[candidate normals](../docs/atg/resume_bridge.md), including those
with one doubled coefficient.

The `--repeated` search considers blocks of at most four sites and
columns with at most eight deviations. It keeps the original numbering
and lets a conflict cross a block boundary. It searches even when all
three current prices are high. Prices clipped at four order competing
panels, and the search can retain up to 16,384 offers before sorting.
This keeps several alternatives per contrast, including panels with
slack at the opening. The work lease and the final admission quota
can both limit coverage.

The [d4 recipe comparison](R20-d4-overlap.tsv) matched all eight
previously missing triples after generation. In the combined arm
three received direct payment and two more contributed to paid cuts.
The comparison used historical identifiers only after the solver ran.

## Updating prices on a smaller problem

On d1 the [first weighted pilot](R20-d1.md#comparing-the-generators)
often found many violations but few payments. The second pilot used
the changing prices of competing projections to select a smaller set
for the expensive full fit.

1. The [portfolio generator](../src/topology_certify_portfolios.cpp)
   selects blocks whose floor above the sum of singleton costs is at
   most 1.5 times their width. It skips blocks without a repeated
   alternate. A separate numerical problem starts with their positive
   excess floors. It has one variable per site and no occurrence columns.
2. The first sweep prices pairs. The next nine price pairs and triples,
   rotating the order and sampling at most 160 conflicting neighbors per
   contrast. The initial site prices come from the full fit, clipped
   to the interval from zero to four. Each sweep keeps strong violations
   per site or contrast, with separate slots for doubled triples. A
   pool of up to 65,536 distinct inequalities accumulates across sweeps.
   The key includes the ordered sites, doubled coordinate and debit.
3. Between sweeps a primal-dual hybrid gradient iteration updates the
   site prices and row masses. The usual schedule is 180 iterations
   per sweep and 600 on the last. The local work budget can stop a
   sweep early. The search ranks rows with estimated mass above 0.02
   for transfer to the larger bank.
4. Two additional searches preserve alternative pairs, weighted
   triples and four-site extensions. An alternate price blends a
   block's mean excess per informative site with a site assignment
   or repair hint. The four-site search looks for three guard splits
   whose combinations occur in both states of a target. Four such
   combinations give eight profiles including the reference.
   The separate quotas also admit tight and mildly slack projections.

For the gradient step let \(A x \ge h\) denote the numerical rows,
with \(A\) nonnegative. Minimize \(\sum_j x_j\) over nonnegative
site prices. Set \(T_j = 2/\max(1,\sum_i A_{ij})\) and
\(S_i = 0.45/\sum_j A_{ij}\). With elementwise steps and projection
onto nonnegative values, update

\[
x' = [x + T (A^\top y - \mathbf 1)]_+,
\qquad
y' = [y + S (h - A (2x' - x))]_+.
\]

These updates only guide discovery. The native solver implements them
with metered arrays and loops and requires no new library. The final
fit starts afresh under `--fresh-feedback`, after candidate validation.
It can change every provisional mass. On d1 the pilot offered 3,084
shapes, added 3,072 after duplicate checks and paid 920 directly.
The [trial record](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/d1/native/weighted2/producer.json)
reports three outer searches. Its ten inner price sweeps belong to
the first of those searches. A limited search includes a truncated
neighbor list and does not imply a failed fit.

## What the numerical diagnostics measured

An [offline prototype](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/shape/pdcompact160.log)
used 132 positive floors, unit-debit conflict pairs and sampled
triples. Its 2,639 selected projections gave a floating objective
of about 11,027.06 when added to the full classic bank. This estimate
motivated the native search. The native pair calculation also uses
multistate patterns and the generator runs the two supplementary
searches above. No offline prices, panels or LP outputs enter a solve.

The [native proposal-only run](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/shape/native2-full.json)
and the full fresh fit exported byte-identical `BANK1` catalogs.
A [second proposal-only run](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/shape/native3.json)
confirmed the same catalog after resetting the pair lookup table
between sweeps. This avoids reusing a partially computed entry after
a work stop. Recomputing entries added 124,065 work units here.

The [prefix diagnostic](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/shape/prefixes.tsv)
keeps the original 17,731 primitive rows and 546 cuts, appends prefixes
of the actual new rows in admission order and reprices with SciPy's
HiGHS dual simplex.

| New rows included | Numerical objective |
|---:|---:|
| 0 | 10,992.00 |
| 1,250 | 11,005.66 |
| 1,750 | 11,019.36 |
| 2,200 | 11,027.65 |
| 3,072 | 11,030.78 |

These are order-dependent estimates of the finite LP. The native
packing on all 3,072 additions gave the exact fraction
1,103,078,186,369 / 100,000,000. Integer rounding gave the
[verified 11,031](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/d1/native/weighted2/checked.json).

To reproduce the optional numerical comparison from the research
checkout, use Python with SciPy and the sibling results archive.

~~~sh
r=../ogi-phylo-results/larch3-r20.Dx7Dhp29
python3 "$r/shape/check-prefixes.py" "$r/d1/catalog/classic/run/BANK1" \
    "$r/d1/native/weighted2/run/BANK1"
~~~

The native [regression test](../tests/topology_certify/production_portfolios.cpp)
uses synthetic columns. It checks recovery from high opening prices,
independent reconstruction of the proposed terms, malformed inputs and
cleanup on a work limit.
