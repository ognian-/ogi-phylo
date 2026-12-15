# Spatial grid for the three observed menus

The [module](flow_spatial.py) supplies eight readouts per selected set of views. Compute one system per snapshot and top partition. Reuse these systems across the 15 choices of views. These graphs reveal measured grammar prices even when the signal itself uses only site states. A separate unweighted control keeps contact incidence and package eligibility, removes all price loads and uses a complete unsigned graph on the measured contacts of each root. The [registered grid](flow_grid.py) uses the measured operators. The control is available through `readouts(cache, X, skeleton=True)`.

## Two prices at one edge

Let $B$ be the best score at one root and $C_i,C_{ij}$ the optional prices for the measured singleton and pair. Put $s_i=B-C_i$, $D_{ij}=C_i+C_j-B-C_{ij}$ and $b_i$ the [visible singleton saving](flow_transport.md) after the rival root's bypass. Each contact $i$ has a vector consisting of $s_i$ and one signed conditional increment $\sigma_{ij}(C_i-C_{ij})$ per neighbor. Use $\sigma=-1$ for negative disagreement and $+1$ otherwise. On the common edge, add the singleton and the conditional coordinate multiplied by $\sigma$. Both endpoints must yield $B-C_{ij}$. Subtract these restrictions and weight by $\sqrt{(1+|D_{ij}|)/2}$ to form each row of $M$.

The full price vector lies in the kernel of $M$. Consequently applying either filter to that vector alone cannot propagate new information. Instead apply heat and resolvent of $M^\top M$ to an offer probe. Set a unit at each of its measured singleton coordinates, adding the corresponding signed conditional coordinates when the two rights share an actual donor parent key. The sign of a stored conditional is a coordinate convention. Its restriction, probe and load must change with it.

## Directed stars

Make a positive edge $i\to j$ when $s_j=0$ and $C_i-C_{ij}>0$, and a negative one when $s_j>0$ and $C_i-C_{ij}=0$. At each snapshot use the [two-sheet star operators](geo_stars.md) within each root. Keep the same median positive eigenvalue of the independent star Laplacians as the divisor for both the independent and shared solves. For the sheaf use the median positive eigenvalue of its own Laplacian. Every filter uses the complete spectrum and a unit scale after this normalization.

Inject at outgoing edges of each measured offer contact and read at incoming edges with the transported sign. Double a probe weight when both endpoints are supplied under one parent label. A direction with no represented edge gets zero. Both families normalize their inputs and outputs separately to unit length across roots. The systems use named prices. A shared physical parent changes the probe and never grants a right.

## Eight numbers per readout

For each offer $i$ compute $y_i=FJ_i$. The local part keeps its marked stalks or incident edges. Transfer keeps the other coordinates. This split happens **before** projecting onto recipient offers, since excluding every offer with a common anchor would erase signals to other partners.

Local readouts start with measured target count, signed self-response at the output probe, local energy and the local dot product with the price load. Transfer starts with energy outside the marked region, the remaining price dot product, and two full projections onto visible and hidden gains. The sheaf price load uses the coherent vector above. For stars use edge interaction and signed endpoint gains.

For each part form the matrix $H$ of signed projections of the truncated $y_i$ onto recipient probes. Given the selected balanced offer rows $X$, append four scalars per row. With $z_i=\sum_j H_{ij}X_j$, these are
$$
\|X_i\|^2\sum_j H_{ij}^2,\quad \langle X_i,z_i\rangle,\quad
\|z_i\|^2,\quad\sum_j |H_{ij}|\|X_i-X_j\|^2.
$$
They depend only on the Gram matrix of the selected views and so are invariant to an orthogonal change of basis.

## Checks

Across 380 prefix records the last snapshot has 4,180 offers. The [unfiltered coverage counts](../../../ogi-phylo-results/atg-flow.32u9r9gL/spatial/coverage.tsv) compare rows of $H$ before any selected views or forecasting. Independent star transfer reached 1,040 offers. Gluing changed 953 rows across 122 founders. Heat and resolvent changed every sheaf transfer row. The complete unsigned star control also changed every row. Coverage alone gives no forecast result.

The [tests](flow_spatial_test.py) check direct conditional agreement, an explicit double-cover solve, sign conventions, order invariance, no-edge cases, unweighted controls and the Gram formulas. The following commands reproduce them and the coverage counts without opening the held outcome table.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/flow_spatial_test.py -v
PYTHONPATH=docs/atg python3 -B -c 'import sys,flow_spatial_test as f; sys.stdout.buffer.write(f.coverage(sys.argv[1]))' ../ogi-phylo-results/atg-flow.32u9r9gL
~~~
