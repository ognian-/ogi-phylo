# E3. Which disagreement loops survive a changing grammar?

A triangle of three interacting contacts can disappear, persist or fill in when another choice becomes available. Following the contacts alone cannot distinguish those events. The [zigzag extractor](flow_zigzag.py) instead follows components and independent loops through three paid grammar snapshots. It uses no information about later admissions or how any search finished.

## What qualifies as an edge or face

At each stage use the named missing contacts as vertices, retaining isolated vertices. The contact identity includes the named top partition, child cover and requested resolution. Work separately within each top partition. The two competing roots never supply opposite sides of a triangle.

The measurement domain is the **folded grammar** of the binary triplet experiment. It pools installed slot choices under each named partition. This abstraction allows the three packaging methods for a fixed contact bundle to share the same features. The direct and physical controls provide the packaging information. A folded witness alone cannot establish that the current physical labels support its tree.

For a root let $B$ be the unmarked minimum and $C_i,C_{ij}$ the optional prices for one or two choices. Retain a measured pair only if a complete assignment can use both choices and

$$
|D_{ij}|=|C_i+C_j-B-C_{ij}|\ge 1.
$$

The threshold is the smallest positive integer score difference. Both enabling and displacement qualify. A negative interaction can arise from bypassing one of the two choices, so each edge also requires an explicit feasible joint assignment. The signed sum and absolute magnitude are separate direct features.

The implementation pays for all 512 assignment scores per founder, with freely optimized ancestral states and the fixed reference edge. For each stage and root let $F(S)$ denote the least score of an assignment whose **exact** missing support is $S$. Sorting complete assignments by this set gives all required values for $|S|\le3$. We verify the unmarked, singleton and measured optional pair prices against these buckets.

Fill the triangle on $i,j,k$ only if all three edges qualify and

$$
F(\{i,j,k\})\le\min(C_{ij},C_{ik},C_{jk}).
$$

The right side is the cheapest proper bypass. Thus at least one minimizing assignment under the three grants uses all three. Ties count. An unpriced edge cannot create a filled triangle. A retained loop measures a failure of these particular witness triangles to fill a chain over the field of two elements. It conveys no all-topology lower bound, and it need not imply a beneficial move.

## Exact persistence through the two intersections

Use the five positions

$$
K_0 \leftarrow K_0\cap K_1 \rightarrow K_1
\leftarrow K_1\cap K_2 \rightarrow K_2.
$$

Intersections keep precisely the same vertices, edges and faces present on both sides. Compute ordinary $H_0$ and $H_1$ over $\mathbb F_2$ using global coordinates for vertices and edges. In degree zero quotient vertex chains by edge boundaries. In degree one take dependencies of the edge boundary columns and quotient those cycles by triangle boundaries. Reduce each source generator against the destination quotient basis for every inclusion. A representative may change without killing the class.

For each contiguous subpath $[i,j]$, solve the compatibility equations $x_v=f_{uv}x_u$ along every arrow. Separately quotient the direct sum of all spaces in that subpath by the relations identifying $x_u$ with $f_{uv}x_u$. Project compatible sections onto their first component in this quotient. The resulting rank $r(i,j)$ counts intervals containing the subpath. On one interval summand the map has rank one exactly when that summand spans the whole subpath. Otherwise a zero component makes the common image zero. Additivity gives the count on the entire representation.

The multiplicity of the exact interval $[i,j]$ is

$$
r(i,j)-r(i-1,j)-r(i,j+1)+r(i-1,j+1),
$$

with out-of-range ranks zero. This uses the interval structure of [zigzag persistence](https://arxiv.org/abs/0812.0197). An interval reaching position 4 is still alive at the observation boundary. Its future death is unknown.

## Action readouts

The output follows the 11 non-hold action rows of [the common panel](flow_panel.py). The shared five-column age vector counts intervals ending at position 4 by birth position 0 through 4, once for components and once for loops. An odd birth index denotes the intersection of two consecutive slices.

| Block | Width | Interpretation |
|---|---:|---|
| `raw` | 27 | Nine counts or signed statistics per stage, including observed coverage, coherent opportunities, threshold degree and filled faces incident to the bundle |
| `age` | 10 | Restrict each panel to the union of components meeting a currently observable bundle vertex, then take its age vectors |
| `deletion` | 10 | Full age vectors minus the vectors obtained after removing the candidate vertices and every incident cell at every stage |
| `control` | 20 | Local ages with no interaction threshold, then local ages with the threshold and a common measurement mask |

The common mask intersects the available vertices, measured feasible pairs and probed feasible triples over the three stages **before** threshold or optimality decisions. This separates genuine changes of a paid response from a change of coverage. Deletion differences can be negative, for example when removing a connecting vertex splits a component. They are changes in multiplicities and do not assign canonical names to individual loops.

## Coverage and checks

Across [all 260 E3 training prefixes](../../../ogi-phylo-results/atg-flow.32u9r9gL/zigzag/train260/summary.json), every one of the 22,360 paid within-root pairs had a feasible joint assignment. The threshold retained 5,283 edges over three stages. Of 29,900 coherent triple probes, 4,891 tied or beat their proper bypass. Only 400 of the **1,537** eligible threshold triangles satisfied the joint witness test. Automatically filling every clique would have inserted 1,137 unsupported faces.

The [complete prefix interval counts](../../../ogi-phylo-results/atg-flow.32u9r9gL/zigzag/train260/prefix.tsv) give these live classes on the full complexes, counted once per founder.

| Class | First panel | First overlap | Middle panel | Second overlap | Current panel | Total alive |
|---|---:|---:|---:|---:|---:|---:|
| Component | 1,181 | 116 | 51 | 175 | 102 | 1,625 |
| Loop | 38 | 3 | 80 | 4 | 212 | 337 |

Thirty founders had a loop spanning all five positions. An action-local loop was present for 142 founders, and at least one deletion changed the loop age vector for 136. These counts establish variation in the features. They do not measure their predictive value.

All 2,860 historical action rows matched the frozen panel arrays. Extraction on already decoded prefixes took 4.93 CPU seconds in this audit, including assignment pricing. Separately, the [original 200-founder split](../../../ogi-phylo-results/atg-flow.32u9r9gL/zigzag/summary.json) had 250 surviving loops, 33 of which spanned the prefix. Neither diagnostic uses the fresh outcome files.

[Six tests](../../../ogi-phylo-results/atg-flow.32u9r9gL/zigzag/tests.log) include 40 direct sums of known intervals under random changes of basis and arrow orientation, cycles with changed representatives, filling and reopening a loop, and equal snapshot Betti numbers with distinct persistent classes. The archive audit independently checks components by set merging and cycle dimensions by dense binary elimination. Reversing the candidate roster and removing prices outside the paid stages does not alter the feature rows.

```sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/flow_zigzag_test.py -v
python3 -B docs/atg/flow_zigzag_test.py \
  --panel ../ogi-phylo-results/atg-geometry.ymScrxGV --all-prior \
  --frozen ../ogi-phylo-results/atg-flow.32u9r9gL/panel --out /tmp/zigzag-audit
```
