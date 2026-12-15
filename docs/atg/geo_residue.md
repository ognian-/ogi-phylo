# When can a higher prime power move a proof?

**Changing the modulus alone cannot improve the rounded residual bound on any of the 26 tested packings.** Eleven admit a strictly larger rational charge than the strongest of 2, 3 and 5. All eleven stop at the existing rounded value. This conclusion covers *every* modulus for the fixed residual relaxation, including two rank-deficient cases. It follows from explicit integer solutions checked against the original equations.

On the [two-copy fixture](geometry_design.md#arithmetic-and-proof-dp), modulo four does supply one extra integer unit beyond every prime. The mechanism is real. To improve the historical proof next, change the selected rows, masses, or constraints on the residual variables.

## A stopping test before a modulus search

Use the [mixed bank](hybrid.md) or [weighted packing](residue.md) after clearing each row by a positive denominator and adding its integer slack. Write

\[
   Zu+Av=b,\qquad \mathrm{TOTAL}\ge D+c^\top v.
\]

Here \(D\) includes the singleton floor and packed objective, \(u\) contains all zero-price columns, and \(v\) contains all positive-price variables including slacks. Actual counts are nonnegative integers. For a modulus \(q\), relax to residue representatives in \([0,q-1]\) and minimize \(c^\top v\) subject to the congruence. Denote the minimum by \(r_q\). The arithmetic candidate is \(\lceil D+r_q\rceil\). Different moduli may charge the same slack. Take the strongest separate result.

**A single witness can cap every modular gain.** Find any integral solution of the displayed *equality* allowing signed \(u\), with \(v\ge0\). Reducing this vector modulo any \(q\) makes it feasible and can only reduce the paid cost. Hence \(r_q\le c^\top v\) for all \(q\). If this upper limit on the relaxation gives the same rounded value as a previously priced modulus, stop. A signed solution need not describe any tree. It supplies no feasible parsimony upper bound.

The [witness checker](geo_residue_witness.py) evaluates every integer equation in the original coordinates and recomputes the rational cost. It needs no Smith transformation or shortest-path output for this check. [All 26 signed solutions](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/witness.tsv) match their strongest measured charge, and each gives the same ceiling as the strongest existing prime. The old [field trellis](residue.py) independently recomputes all 78 comparison prices.

## Finding and pricing obstructions

For Smith form \(UZV=\operatorname{diag}(d_i)\), include zero rows. The target has a free solution modulo \(q\) precisely when every \(\gcd(d_i,q)\) divides \((Ub)_i\). Failure at a prime power can occur even if all smaller powers of that prime pass. The [integer implementation](geo_residue.py) retains the action of \(U\) on targets and paid columns. It uses Euclidean operations, so no inverse of a nonunit is required.

After removing free directions the syndrome group is \(G_q=\prod_i \mathbb Z/\gcd(d_i,q)\). For full row rank, the largest Smith divisor \(e\) is the exponent of the integer cokernel. Every \(G_q\) is a quotient of \(G_e\), with the same paid moves projected. Thus \(r_e\ge r_q\) for every \(q\). This is an exact finite search for a fixed slate, but the product of the divisors can be too large. For deficient rank we use the bounded menu plus the signed-solution test.

The [pricing code](geo_residue_price.py) merges equal projected moves at the cheapest price. Dijkstra's algorithm prices adding one copy of a move per edge. A whole cycle of identical moves returns to the same syndrome and only spends more. Nonnegative path multiplicities therefore realize the modular minimum. Reverse the Smith column operations on a solution for the unpaid remainder to recover a signed witness. Failure to obtain a witness would leave the all-moduli claim open.

### Results on archived systems

The [reader](geo_residue_archive.py) reconstructs eight mixed slates, eight selected weighted slates, a d3 weighted average, the pre-cut d3 control, seven alternate d4 checkpoints and the d4 width winner. These are related packings on eight observation panels. The [full table](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/summary.tsv) compares arithmetic on each fixed slate. The last column is its rounded value and may fall below a stronger receipt on the same observations.

| Slate | Best charge at 2, 3, 5 | Best over all moduli | One attaining modulus | Both ceilings |
|---|---:|---:|---:|---:|
| d3 weighted average | 2/3 | 1 | 4 | 7,737 |
| d3 pre-cut | 1,011/1,588 | 1,605/1,588 | 1,588 | 7,858 |
| d4 original mixed | 0 | 2,265/2,693 | 2,693 | 10,663 |
| d4 alternate pass 5 | 0 | 1/2 | 12 | 10,960 |
| d4 alternate final | 1/12 | 11/12 | 36 | 10,961 |
| d4 width | 1/3 | 5,365/5,034 | 85,578 | 11,004 |

For d4 original, a Smith divisor of 10,772 has transformed target 38,762. Modulo two admits zero cost, whereas modulo four forces a charge of 1/2,693. For d4 width, the full charge plus the mixed objective equals \((5{,}365+55{,}388{,}771)/5{,}034=11{,}004\) exactly. The existing [native v5 proof](NATIVE-AB.md) already achieves that integer at modulus three. These are offline arithmetic diagnostics. No new native receipt, stronger topology endpoint or verifier change is claimed.

The [227 modular tests](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/prices.tsv) cover 2, 3, 4, 5, 7, 8, 9 and 25, plus prime-power divisors and the full exponent when finite. Divisibility filtered 168 zero-price cases. Shortest paths priced the remaining 59. An independent trellis cross-check ran on 216 combinations including zero-price controls. The other 11 exceeded the 4,096-state or 500,000 estimated-transition screen. Blank transition fields preserve these omissions.

## Exhaustive fixture and order controls

Take two disjoint copies of \(2x+y\ge2,\ 2x+3y\ge4\), minimizing \(x+y\) per copy. The variables are nonnegative integers. Mass 1/4 per row gives price 1/4 per slack and total packed value 3. The determinant 4 makes zero slack feasible modulo every odd prime. It is also feasible modulo two. Modulo four subtracting the first equality from the second at zero slack forces \(y\) odd, but the first needs it even. Both slacks have equal parity, so each copy pays at least two slack units. Choosing \(x=y=1\) in both copies attains total 4.

For an attainable target, the extendible prefix sums are a coset of the intersection of prefix and suffix images. The [trellis](geo_residue.py) predicts their count by multiplying the two image sizes and dividing by the full image size. In a product of cyclic groups the image index is the Smith index of the lattice generated by the selected columns and the diagonal moduli. Every retained syndrome keeps the cheapest price. We count each tried residue through the additive order of the column, including attempts rejected by the suffix test.

The [checks](geo_residue_checks.py) compare direct enumeration of the eight original variables with full and quotient prices, test 216 random signed systems at nine moduli, and verify all 256 subset image sizes by direct enumeration for this fixture modulo four. This permits an [exact histogram](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/histogram.tsv) over 40,320 orders. Across orders, the peak ranges from 4 to 64 and attempts from 80 to 600. Every measured order gives the same unit charge.

| Order | Peak states | Sum of cut log₂ counts | Transition attempts |
|---|---:|---:|---:|
| Component walk | 4 | 10 | 84 |
| Greedy smallest next cut | 4 | 10 | 84 |
| Min-fill | 8 | 14 | 120 |
| Interleave copies | 16 | 20 | 262 |
| Gaussian placement, mean | 32.81 | 21.21 | 299.72 |
| Random permutation, mean | 34.56 | 22.02 | 334.67 |

The [128 projected and 128 randomized orders](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/orders.tsv) give each equation a separate unit vector and place its variables at barycentres weighted by absolute coefficients. Project onto independent standard Gaussian directions. Multiplying each cut's log size by its projected spacing, summing and normalizing by \(\sqrt{2\pi}\) gives a sample mean of 13.89 bits, versus 15.34 after randomly reassigning the same projected positions. This tests the [abelian cut motivation](papers.md) on proof coordinates only. Direct component and cut orders were cheaper here. Other linked views and temporal prediction remain untested.

## Reproduce

From the checkout with the sibling results archive available, use assertions and a single available CPU. The [driver](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/reproduce.py) performs extraction, pricing, witness recovery and independent replay in separate processes and records [resource usage](../../../ogi-phylo-results/atg-geometry.ymScrxGV/residue/time.tsv).

```sh
study=../ogi-phylo-results/atg-geometry.ymScrxGV/residue
OPENBLAS_NUM_THREADS=1 taskset -c 11 /tmp/larch-atg/env/bin/python -B "$study/reproduce.py" "$(mktemp -d)"
```
