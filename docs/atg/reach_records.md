# Closing d2 and d8 with all-terminal genotype partitions

The all-topology lower bounds now meet the verified tree scores on both
datasets. The proof on d8 uses a different source tree (score 2,311)
from the earlier 2,217 witness. Both use the same observation and reference
hashes, fixed-reference UA and free internal states.

| Case | Previous strongest | Added projections | Exact mixed charge | Accepted lower | Best tree |
|---|---:|---:|---:|---:|---:|
| d2, 24 passes | 490 | 123 | 4914274983027/10000000000 | 492 | 493 |
| d2, 48 passes | 490 | 133 | 492091551459/1000000000 | **493** | 493 |
| d8, before rounding cut | 2,213 | 288 | 22159999998321/10000000000 | 2,216 | 2,217 |
| d8, one rounding cut | 2,213 | 288 | 4432093949749/2000000000 | **2,217** | 2,217 |
| d10, 24 passes | 604 | 0 | 602 | retain 604 | 629 |

Every improvement passed native verification and independent arithmetic
replay. Native verification used 132,446,976 work units for the final d2
proof and 390,335,025 for d8 on the study installation. The discovery
code runs outside the verifier. These exploratory trials used different
pass counts and give no evidence of equal-cost superiority. On d10
4,254 generated rows had zero selected mass. The attempted weaker frame
retained 604 and failed the study's improvement check. The replay script
now skips publication on this branch.

## Why the d8 assignment survived

The frozen expanded bank contains 4,900 rows. For each site let y be its
excess over the distinct-state floor on the same 2,217 tree. Restriction
cannot increase excess. Contract a forest in the state transition graph
rooted at retained states, then discard unneeded leaves. Each omitted
observed state saves at least one change. On a panel of n terminals
including the reference, with j retained states, assigning the most
frequent state to every internal vertex gives excess at most
`n - ceil(n/j) - j + 1`. Maximize over j up to the site's alphabet size
and clip y to that limit. At n = 9 these limits are 0, 3, 4 and 4
for sites with one through four observed states.

This gives 2,206 before completing the frozen constraints. Moving a unit
from site 11903 to 3493 in the prior 2,213 integer assignment dominates
the clipped vector and satisfies every bank row. Restricting that one tree
bounds *any* nonnegative weighted shared projection on up to eight sampled
tips and the reference. On that same tree each of the 216 projected block
words, treated as a categorical character, has Fitch cost exactly its
number of distinct words less one. Thus each word can occupy a connected
region. For any collection of blocks the common refinement is convex
because intersections of connected subtrees stay connected. One-hot
indicators of the block regions span every observed joint cell over
GF(2). Indeed each edge separating joint regions changes a block, so
the indicator of either side is the sum of that block's region indicators
on that side. Edge-side indicators and the constant span the cells.
Deleting tuple columns or deleting labels along with all incident tuples
preserves independence. All induced incidence debits therefore vanish.

Consequently any combination of those projection and incidence extensions,
including valid integer cuts on the same variables, is capped at 2,213.
This applies to this layout and row family only. The new proofs change
the terminal extent.

## The separator and the last half-unit

A set of sites observing D joint words including the reference requires
at least D−1 total changes. A connected tree must enter each new word.
Subtract the sum of single-site floors to obtain the excess debit.
This gives a native weighted projection of kind 0, with unit coefficients,
on all terminals without enumerating topologies.

Group allele-renamed columns, keeping the cheapest representative at
current LP prices. Skip a pattern if the number of tips outside its
largest class cannot exceed its single-site floor. Starting once per
remaining pattern, refine the current word partition greedily. Score an
addition by the number of extra cells minus the site floor and LP price.
Add seeded uniform jitter in [0, 0.21) and permit negative steps down to
−1.05 after jitter. Keep the highest strictly violated prefix before the
width limit of 32. Refit and repeat. On d8 the first pass also uses the
earlier eight-terminal cap assignment with seed 123. Some passes find no
rows. In particular three consecutive empty passes at 2,215.5 preceded
another gain.

For d8 use these inputs under the sibling results repository.

1. Begin with `atg-shift.vh99z6DD/records/d8/expanded/{source.pb,bank.txt}`
   and the version 2 receipt in `records/d8/inputs/prior.txt`.
2. Reconstruct the 118 shared projections in
   `atg-resume.GAZBbePV/bridge/d8-new-pool.txt`. Append to get
   `records/replay/staged.txt` with 5,018 primitives.
3. After 29 pricing calls (including a final empty pass) the pool holds
   7,334 distinct projections. The LP selects 288. Append them to the
   original weighted premises at ordinals 1785 through 2072. The replay
   directory includes `sites.txt` with one-based supports, `premises.txt`
   with the augmented receipt and `tie/d8/bank.txt` with 5,306 primitives.
4. Refit the retained bank. Restrict tight rows to the 302 strictly
   positive columns of this numerical optimum and eliminate over GF(2)
   in descending packing mass order. An odd right side with all those
   coefficients even gives 138 ingredients. Sum the original integer rows
   including *all* columns. Divide by two and round each coefficient and
   the right side up. This is valid for nonnegative integer variables,
   including negative coefficients on occurrence variables. The new row
   has 519 nonzeros, activity 516.5 and debit 517. See `rounded.txt`.
5. Refit, round positive masses down on a grid of 1/10¹⁰ and clip to
   the actual capacities. The exact mixed charge is above 2,216. The
   integer score must reach 2,217. No modular bonus is claimed.

The LP point only guides row generation. Original observations determine
every debit, and the proof checks full coefficients independently of the
point or its support. D2 uses its own expanded bank and 4,935 discovered
projections. No additional parity cut was needed.

## Reproduction

Run in the checkout with the sibling archives present. The commands
regenerate the proofs from the saved pools and verify them in a fresh
directory. Append `--discover "$D/grow.so"` to rerun pricing. Floating LP
pivots can vary by build, so the discovery mode checks the recorded pool
order. The archive is [atg-reach.AOhb4FEy/records](../../../ogi-phylo-results/atg-reach.AOhb4FEy/records).

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-reach.AOhb4FEy
B=$Q/proof/install/bin/larch3
D=$(mktemp -d)
g++ -std=c++20 -O3 -march=native -shared -fPIC docs/atg/reach_records.cpp -o "$D/grow.so"
python -B -m unittest discover -s docs/atg -p 'reach_records*test.py'
python -B docs/atg/reach_records_cap.py "$Q" "$D/nine.txt"
python -B docs/atg/reach_records.py "$Q" "$B" "$D/d8"
python -B docs/atg/reach_records_more.py "$Q" "$B" d2 "$Q/records/d2closed.json" "$D/late" --rounds 48
python -B docs/atg/reach_records_more.py "$Q" "$B" d2 "$Q/records/d2.json" "$D/early"
python -B docs/atg/reach_records_more.py "$Q" "$B" d10 "$Q/records/d10.json" "$D/early"
~~~
