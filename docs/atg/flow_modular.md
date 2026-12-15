# The 64 residue comparisons on small conflict graphs

**Modulo four recovered a point missed by every prime on ten of 120 evaluation prefixes.** All ten contain seven mutually incompatible selected columns. Direct enumeration of just 128 vertex subsets solves each graph. The result illustrates the arithmetic and gives no reason to replace that direct check on tiny problems. No published interval, certificate or search outcome changes.

The [experiment](flow_modular.py) uses the 260 development and 120 evaluation prefixes of the [flow panel](flow_panel.py). It reads no search outcome. Take the first distinct nonconstant binary columns in original order, encoding a state by disagreement with the reference. Repetitions receive no extra credit. We screened five, six and seven columns, then chose seven for the grid **after seeing the arithmetic results**. All comparisons are exploratory. The 64 [grid rows](../../../ogi-phylo-results/atg-flow.32u9r9gL/modular/grid.tsv) use the residue keys of the [design](geometry_design.py). Their targets are DP work and residual price, separate from the forecast of a search action.

## What the arithmetic measures

Include the fixed reference endpoint in the four-gamete test. A nonconstant binary column costs at least one change. If it costs exactly one, it defines an edge split. Two splits showing all four joint states cannot both have one change on the same tree. Thus the original excesses obey $x_i+x_j=1+s_{ij}$ with nonnegative integer slack on each conflict. For $m$ edges and maximum degree $D$ (at least one by convention),
$$
D\sum_i x_i=m+\sum_i(D-d_i)x_i+\sum_{ij}s_{ij}.
$$
For modulus $q$ assign each vertex a residue in $0,\ldots,q-1$ and price every slack by $(x_i+x_j-1)\bmod q$. Taking residues cannot increase a true payment. If the minimum residual cost is $r_q$, the rounded charge on the selected excesses is $\lceil(m+r_q)/D\rceil$. Use one charge at a time. No grammar action restricts this calculation.

The exact integer optimum of the edge inequalities alone equals minimum vertex cover. Positive excess vertices must cover all edges and each cover gives a binary solution. Such a cover need not be attainable by a tree. The [screen](../../../ogi-phylo-results/atg-flow.32u9r9gL/modular/screen.tsv) records original positions and all these quantities.

| Selected columns | Larger residual, train / test | Larger rounded charge, train / test |
|---|---:|---:|
| 5 | 180 / 82 | 0 / 0 |
| 6 | 209 / 99 | 0 / 0 |
| 7 | 232 / 109 | 65 / 41 |

Each comparison is four versus two. The [additional prime controls](../../../ogi-phylo-results/atg-flow.32u9r9gL/modular/prime_check.tsv) reduce the seven-site advantage to 20 / 10 against the best of 2, 3 and 5. Modulo four reached the graph cover optimum in all screened cases. No zero-cost obstruction changed between two and four. The signal comes from minimum **positive** payment.

For example, the first seven columns of `7719304/test-115` form a clique. Here $m=21$ and $D=6$. Every odd prime admits zero slack with all residues $(q+1)/2$. Modulo two a balanced bipartition leaves nine equal pairs to pay, giving five after rounding. Modulo four the minimum is 13, attained by two zeros and five ones. Enumerating all 120 histograms of seven residues over four values verifies minimality. The charge is six. A clique inequality gives the same answer immediately.

## Variable order and price prediction

After assigning each vertex, eliminate every slack whose second endpoint has arrived. Keep exactly the assigned vertices with an unassigned neighbor. If there are $b$ such vertices, every assignment extends since future slacks remain free. Each boundary vertex has a crossing equation remembering its value. Hence the number of extendible syndromes at this grouped cut is exactly $q^b$, also at composite moduli. The [tests](flow_modular_test.py) check the Smith image formula independently. A step attempts $q$ transitions per incoming state. The [order log](../../../ogi-phylo-results/atg-flow.32u9r9gL/modular/orders.tsv) includes peak, integrated log width and attempted transitions. Every selected order was actually priced and checked against enumeration. Repeated orders on a given graph share their replay.

Place the seven variables at their proof-incidence rows with unused capacity $D-d_i$. Append any subset of the following blocks.

* Site uses the binary state word including the reference.
* Grammar uses each selected site's minimum and mean cost over available tuples for each root and each of the 12 proposed packages including hold. The named menu pools labels.
* Physical uses the same queries with common parent labels enforced. The [site oracle](geometry_forecast.py) prices the fixed-reference assignments on the selected original columns. The labels used for support remain those of the full observations.

At each placement, center each block across vertices and scale to unit Frobenius norm when nonzero. Use the current snapshot or all three and their consecutive differences. Proof and site are static. Project on eight fixed Gaussian directions shared across occurrences of each block. Select the order minimizing peak states, then transitions, then integrated log width and lexicographic ID. Compare eight uniform orders with the same selection, a breadth-first walk, a forward min-fill sequence, a greedy minimum next boundary and all 5,040 orders.

| Order | Mean test transitions mod 2 | Mean test transitions mod 4 | Mean peak mod 4 |
|---|---:|---:|---:|
| Exhaustive | 92.87 | 3,896.0 | 715.9 |
| Proof projection | 95.80 | 3,968.9 | 717.5 |
| Eight uniform | 97.53 | 4,011.0 | 719.1 |
| Walk | 100.10 | 4,347.6 | 768.7 |
| Greedy boundary | 99.67 | 4,380.8 | 775.1 |
| Min-fill | 126.97 | 6,342.0 | 1,065.6 |

Proof alone achieved the smallest mean test work among the projected placements. Adding all views with lags gave 97.45 and 3,995.5 transitions. This counts DP operations only. The order search and feature extraction were not charged as solver work.

The [deficit estimates](../../../ogi-phylo-results/atg-flow.32u9r9gL/modular/forecasts.tsv) target $r_q/D$. Fit ridge on training-standardized graph degrees, neighbor degree sums, pair distances, squared vertex norms and a Smith obstruction indicator. Mean absolute test errors for proof alone were 0.0338 / 0.0552 at moduli two / four. Divisibility plus the training mean positive charge gave 0.2740 / 0.4126. The best grid error at four was 0.0523 with grammar history. A stronger control simply looks up the training mean for the sorted degree sequence, falling back to the overall mean. It recognized 109 of 120 panels and gave **0.0205 / 0.0396**. Distinct founders frequently reuse the same graph structures.

## Replay

The [independent check](flow_modular_check.py) rebuilds the graph from reference-oriented splits, computes cover via independent sets and enumerates each modular payment with a separate floor-division formula. The tests include all 1,024 labeled five-vertex graphs. Replace the destination with an empty directory and omit both verification flags to generate new results.

~~~sh
export OPENBLAS_NUM_THREADS=1
r=../ogi-phylo-results/atg-flow.32u9r9gL
python3 -B docs/atg/flow_modular_test.py -v
python3 -B docs/atg/flow_modular.py "$r" "$r/modular" --verify
python3 -B docs/atg/flow_modular_check.py "$r" "$r/modular" --verify
~~~
