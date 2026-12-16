# C3 and G4 on the same site capacities

[Command syntax](../../README.public.md#extend-a-verified-certificate) · [C3](diverge_wide.md) · [G4](diverge_quartet.md) · [Mixed packing](hybrid.md) · [End-to-end fixture](../../tests/topology_certify/shape_cli.py)

A new optional search, `larch3 joint --widen-shapes`, produces shared-shape inequalities directly from the named observations of an ordinary verified structural receipt. The existing mixed packing can pay for such a row, allocate a fraction of a site to another kind of row, or include it in an integer cut. A separate G4 receipt still contributes by maximum when imported. No earlier global bound is added to the new objective.

## A sharper projected price

Let $b_s$ be the number of observed states at site $s$, including the fixed reference, minus one. For a full tree $T$ write $y_s(T)=c_s(T)-b_s$. For a subset $R$ of named tips, include the reference edge, compute its own distinct-state floor $b_{s,R}$ and let $U$ be the induced rooted tree. Then

$$
y_s(T) \ge c_{s,R}(U)-b_{s,R}.
$$

To see this, take a minimum-cost labeling of the full tree. On the states that occur in the labeling, connect two states when some edge changes between them. This graph is connected. Grow a spanning forest from all retained states simultaneously, giving each component exactly one retained root. Relabel every vertex by its component root. This leaves the retained leaves and the reference fixed. It removes at least one mutation for each state absent from the projection, because every forest edge came from a different change. Restriction, suppression of unary vertices and reoptimization cannot increase the cost. The number of removed changes is at least $b_s-b_{s,R}$. This proves the inequality. A multifurcating tree admits a common binary refinement by duplicating its internal states on new edges, preserving the original cost before reoptimization.

The [six-name example](response_proof.md#why-subtracting-the-projected-singleton-matters) shows how a projection can retain excess even when excluded observations introduce two more states.

For positive integer site factors $a_s$ and a selected support $S$, the new row is

$$
\sum_{s\in S}a_s y_s \ge
h(R,a) = \min_{U\in\mathcal T(R)} \sum_{s\in S}a_s\left(c_{s,R}(U)-b_{s,R}\right).
$$

All sites of a row use one tree index $U$. Different rows may use different projections. Their minima can be incompatible, which weakens the bound but preserves its validity. The [native kernel](../../src/topology_certify_shape_prices.cpp) enumerates 15, 105, 945 or 10,395 rooted trees for four through seven named tips. Each subset split puts the least rank on the left. The implementation shares partial calculations across trees and scores sixteen DNA sites per machine word.

## What the receipt actually proves

The version 5 primitive `kind=q` carries a tip count and a list of pairs. For example, a payment of one half on a four-tip row might read

~~~text
topology_certify_hybrid S ordinal=0 kind=q index=4 n=1 d=2 terms=0:0,0:2,0:3,0:4,1:2,2:1
~~~

First come exactly four zero-prefixed, strictly increasing zero-based named ranks. The remaining terms are strictly increasing original site numbers, starting at one, with integer factors from 1 through 65,535. The support may contain 2 through 64 sites. Only rows with positive recomputed excess are admitted. In this example the payment uses all of site 1 and half of site 2. Thus a bridge needing a whole further unit on site 1 cannot be paid.

The [decoder](../../src/topology_certify_hybrid.cpp) supplies the raw terms to the [row builder](../../src/topology_certify_hybrid_rows.cpp). There is no field for a trusted debit. The builder recomputes $h$, stores integer site coefficients and uses divisor one. The [capacity checker](../../src/topology_certify_hybrid_math.cpp) adds the actual signed coefficients of all active inequalities. Original sites have unit capacity and genotype occurrences have zero capacity before bridge credits. A primitive with zero direct mass can still be required to reconstruct a rounded cut. Check every ingredient even then. The [residue calculation](../../src/topology_certify_hybrid_dp.cpp) can certify additional unavoidable slack. Add the single best completed residual and round once. The assembled candidate has to pass an ordinary independent replay before publication. No LP dual or optimizer prediction is a proof premise.

The [nine-name proof](response_proof.md#a-test-where-the-joint-proof-is-stronger) combines a bridge and a six-tip row to close the final unit of a verified interval. The test also checks legitimate fractional sharing, overdrawn capacities, malformed terms, unpaid invalid ingredients and incomplete work.

## Choosing projections

The [separator](../../src/topology_certify_shape_search.cpp) filters uninformative columns, prioritizes unused site capacity and low numerical prices, and samples ranks witnessing cycles in two state partitions. Additional ranks can expose further conflicts. When the complete family fits the panel allowance it can enumerate all rank subsets. If all informative sites fit within 64 coordinates and their distinct non-reference observation profiles fit on the named tips, one projection suffices. Identical profiles can attach by zero-cost edges and all-reference profiles can attach at the reference. Every discarded uninformative character attains its singleton cost on any tree. This shortcut can expose an exact row. Publication still depends on the checked packing.

When more than 64 active sites remain, the search limits each panel to 24 representative site patterns. Starting at zero, average each site's excess over the current cheapest trees, subtract its numerical price, then prefer slopes with available capacity and the sampled conflict. Add a unit on the chosen coordinate, at most twice per site. Recompute the true weighted minimum after every step. Retain the best normalized violation in the first four additions and across the full path. The most attractive slope need not give the largest gain after the minimizing topology changes. At most 512 proposals per size per pass survive this stage. The row bank keeps the original site numbers through all later solves, including when a primitive insertion shifts existing cut ordinals.

## Cross-checks and limits

* The [independent Sankoff enumeration](../../../ogi-phylo-results/atg-response.ipIBLdJA/prices/README.md) covered every canonical DNA state partition of 4–7 named tips and the fixed reference, on every supported rooted tree. All 29,750,100 cells matched. The permanent [native test](../../tests/topology_certify/shape_prices.cpp) also checks monotonicity on single-tip extensions.
* The [finite-bank tests](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-pool/matrix.tsv) added 3,224 violating inequalities to three previously studied LPs. After reoptimization, rational dual witnesses leave exactly zero further LP gain on d1 and d4 and less than $10^{-12}$ on d3. These are ceilings for the specified row banks. New projections, integer cuts and other relaxations remain possible.
* This primitive eliminates the shared tree index within each panel. It does not impose equality of induced triples across different rows. The earlier G4 message solver can transfer signed prices across panels. Reusing its global result as another payment here would double count sites. A future extension could combine a collection of local rows and cancelling messages into a single inequality with its full vector of site coefficients.
