# How far can arithmetic take the existing conflict receipts?

The three [long recipes](adapt_pack.md) have exact ceilings of **11,006 on d1, 7,934 on d3 and 11,043 on d4** when restricted to their stored hybrid inequalities. The [native replay](next_records.md) reaches these ceilings. On d4 the modulus-three correction increased the global lower bound by one. Continuing to change the modulus on any of these fixed packings cannot add another point.

| Case and witnesses | Packed objective | Best charge at 2, 3 or 5 | Cost of signed solution | Stored hybrid rows | Integer ceiling |
|---|---:|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/ceiling/d1.json) | 187089/17 | 0 | 13/17 | 463 | 11,006 |
| [d3](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/ceiling/d3.json) | 1748958453/220450 | 150/4409 | 91847/220450 | 557 | 7,934 |
| [d4](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/ceiling/d4.json) | 3113695/282 | 2/3 | 431/282 | 407 | 11,043 |

The two rightmost columns concern a finite proof system. The unrestricted tree problem remains open on all three datasets. In particular, the integer points below need not encode any topology. Only native replay can publish a global lower bound.

## Two complementary checks

**Signed solution for a fixed packing.** Clear each selected inequality to an integer equation with its slack. Write these equations as $Zu+Av=b$, separating zero-price columns $u$ from paid columns $v$. The packed objective $D$ already includes the singleton floor. At modulus $q$ the residual relaxation minimizes $c^T v$ over nonnegative residue representatives satisfying the equations modulo $q$.

An integer solution with signed $u$ and nonnegative $v$ gives an upper limit on the charge for every modulus. Reducing the solution modulo any $q$ satisfies the congruence and never increases the paid cost. In all three rows above, $D+c^T v$ equals the ceiling reached by one of the three native primes. Thus a larger prime, prime power or composite modulus cannot improve the rounded endpoint. The signed solution gives no additional lower bound. On d1, d3 and d4 it uses 9, 6 and 5 negative free coordinates respectively.

**Nonnegative point for the whole stored recipe.** We also recovered an integer vector of original site excesses and occurrence counts for each receipt. It satisfies every stored hybrid row, including unpaid primitives used as cut ingredients. The saved points have 364, 387 and 286 nonzero coordinates on d1, d3 and d4 respectively. Exact substitution gives the same objective as the signed ceiling. These points survive any valid combinations and integral roundings of those rows and any change of masses on them. This is stronger than the fixed-packing result. The independently generated rows omitted from the receipt, the broader structural premise and new projection witnesses remain potential sources of progress.

## Searching by the required cost

The [earlier residual study](geo_residue.md) describes the Smith reduction of the free columns and a shortest-path method in the resulting finite group. We used that method on d1 and d4. On d3, the group has invariant factors 2, 4 and 1,763,600. Exploring every group element with each of 347 moves would involve up to 4,895,753,600 transitions.

For this diagnostic we already know the cost needed to stop the search. If the best small-prime endpoint is $B$, it suffices to find *one* signed solution of cost $B-D$. On d3, 202 moves were individually affordable. The search stored partial sums indexed by exact integer-scaled cost and group element. For each partial sum it looked up the complementary cost and missing group element. Two paths of length three matched after 29,001 distinct keys had been retained. Reversing the Smith operations recovered the free coordinates. The checker verifies the final vector against the 470 original equations and 8,407 columns. A failed short search would leave the ceiling unresolved.

A useful scheduling rule is to test the inexpensive residue corrections before separation. If the same recipe keeps returning, check for a nonnegative point at the incumbent. A successful check identifies a concrete target for separation. Any improvement beyond the ceiling must enforce at least one additional inequality violated by that point, or use stronger information outside this relaxation. A single such inequality may still leave other equally cheap points.

## Reproduction

The [driver](next_conflict_residue.py) pins the three sources and receipts through [the historical intervals](adapt_intervals.tsv). Its Python reconstruction checks hybrid arithmetic on the already replayed native structural and weighted premises. The check mode computes the three small-prime charges and verifies both sets of saved solutions directly. It needs no Smith reduction, path search or integer solver run.

```bash
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
P=../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/ceiling
python -B docs/atg/next_conflict_residue.py "$P" --check
D=$(mktemp -d)
python -B docs/atg/next_conflict_residue.py "$D/ceiling" --seconds 60
python -B docs/atg/next_conflict_residue.py "$D/ceiling" --check
```

The numerical integer solver proposes points and may return different ones within its time allowance. All final equalities and inequalities use exact arithmetic. The saved files include the packed objective, prime charges, signed coordinates, nonnegative coordinates and search diagnostics.
