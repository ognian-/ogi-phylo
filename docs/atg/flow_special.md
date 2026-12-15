# Prefix transport and persistent disagreement

[flow_special.py](flow_special.py) implements the 60 flow and 30 zigzag rows of [the registered comparison](geometry_design.md). [flow_grid.py](flow_grid.py) supplies one of 15 nonempty subsets of site, grammar, physical and proof profiles. The extraction uses the three observed slices and the eleven known offers at decision time. No later event determines a link, its weight, a threshold or a death time.

## Observations and weighting

Each vertex is an exact **root and contact** name on a measured menu. An installed or unavailable contact has no vertex in that slice. Distinct roots form disjoint blocks. Use the same signed matrix as [flow_transport](flow_transport.md). In a block with optional prices $B,C_i,C_{ij}$, let $g_i=B-C_i$, $v_{i|j}=C_j-C_{ij}$ and

$$
A_{ij}=(v_{i|j}-g_i)\left(1+\mathbf{1}\{(g_i=0<v_{i|j})\ \lor\ (g_i>0=v_{i|j})\}\right),\quad i\ne j.
$$

Columns are sources. The mixed difference alone is symmetric. The indicator doubles the magnitude for enabling a flat right or extinguishing an improvement. The diagonal is zero. There is no physical connectivity claim here. Physical and proof channels enter as inhomogeneous weights on **measured folded relations**.

For each selected view the driver standardizes with training means and scales, then divides by the square root of that view's width. Within each slice, average concatenated feature vectors over offered actions containing vertex $i$ whose complete contact bundle is visible there. Denote the result by $z_i$. Multiply $A_{ij}$ by $1/(1+\|z_i-z_j\|^2)$ to obtain $W_{ij}$. Similarly, the diagonal link $T_t$ on each exactly matched name has value $1/(1+\|z_{i,t+1}-z_{i,t}\|^2)$. Keep unit weight if either endpoint has no profile. A missing match gives zero temporal transport. This distinguishes missing profile coverage from missing contact identity. Adding another view can attenuate more edges even without increasing information, so inspect coverage with predictive metrics.

These maps commute with a simultaneous permutation of contacts or actions, and the kernels are invariant to a common orthogonal transformation and translation of the standardized vectors. The temporal comparison uses a fixed coordinate system across slices. Separate rotations at different times would need an explicit alignment. The earlier features represent the known offer panel projected back onto prefix measurements. They are unsuitable for claiming that the same actions could have been selected without seeing that panel. Packages with identical installed rights share this readout. A separate direct or physical score must break their ties.

## Four flow readouts

Define $D_r,D_c$ by the row and column sums of $|W|$ plus one, and

$$
F=(I-\tfrac12 D_r^{-1/2}W D_c^{-1/2})^{-1}.
$$

The normalized signed operator has norm at most one by applying Cauchy–Schwarz to the sum over edges with weights $|W_{ij}|$. This ensures the inverse exists. For offer $a$, let $j$ be the indicator of its claimed contacts divided by the square root of their count. Let $M$ project onto the identities shared across the current transition. The two square readouts for $t$ to $t+1$ use

$$
p=T_tF_tMj,\qquad d=p-MF_{t+1}T_tj.
$$

Both ends are restricted to matched vertices. The spatial filters can visit other priced neighbors inside their respective slices. The causal readouts use $j_t$ obtained by zeroing unavailable entries of $j$, and

$$
q_t=F_t(I+W_t)j_t,\qquad
h_0=q_0,\qquad
p_t=\tfrac12F_tT_{t-1}h_{t-1},\quad h_t=p_t+q_t.
$$

Read out $p_t$ and $q_t-p_t$ for each transition. The latter is the discrepancy between the local response and the transported history. In both constructions summarize a response $u$ by $j^Tu$, $\|u\|_2$, $g^Tu$ and $g_{\rm visible}^Tu$ at the receiving slice, where visible gain subtracts a losing root's price margin and clips at zero. Concatenate the two successive four-vectors. The signed sums over roots aggregate independent filters and may cancel. A cross-root bundle never creates a new edge.

## Two exact graph readouts

Use a simple graph $G_t$ on available vertices, retaining an edge when $\max(|W_{ij}|,|W_{ji}|)\ge 0.75$ with absolute tolerance $10^{-12}$. The cutoff was fixed before fitting, in units of the boundary-weighted mixed price. No triangular face is filled. A cycle measures redundancy of supported disagreement paths and does not prove a joint triple, a nonzero circulation or a feasible physical bundle.

For $G_0\leftarrow I_{01}\rightarrow G_1\leftarrow I_{12}\rightarrow G_2$, each $I$ is the intersection of adjacent graphs. For every suffix take the rank of the map from the limit of the homology diagram to its colimit over $\mathbf F_2$. A surviving interval belongs to that rank exactly when it spans the suffix. Consecutive differences from longest to shortest suffix therefore count endpoint bars by birth. Only the endpoint distribution is needed.

* **Components.** Identify copies of a vertex along consecutive occurrences. Give a reappearance after a gap a fresh name. The colimit components are the connected components of the union. One spanning rank is contributed per component touching both endpoint layers. To see sufficiency, take a path between endpoint component nodes in the diagram of component sets. Across every adjacent cut, sum the edge sources on that path modulo two. For a component in an intermediate layer, path conservation gives equal parity on the two cuts. The resulting section maps to one copy of the spanning component. Necessity follows because the image must have representatives at both ends. If a suffix starts at an intersection, test the initial vertices in that intersection even though all are already present in the next graph. This counts splits born at odd positions.
* **Cycles.** Every inclusion embeds the cycle space in the same edge space because graphs have no face boundaries. A compatible family uses exactly the same chain throughout, so the spanning rank equals the cycle dimension $|E|-|V|+\#\text{components}$ of the intersection. Its map to the colimit is injective by the common edge embedding. Starting at an intersection gives the same rank as including the previous graph. Only even birth positions can occur.

The **age** row keeps the components touching any offered contact at each slice before computing this zigzag. The **deletion** row subtracts the endpoint counts after deleting those contacts and all incident edges from the counts on the original graphs. Deletion can split components or move birth times, so signed changes are essential. Each readout has five component and three cycle counts. These graph shortcuts require face-free complexes. [flow_zigzag.py](flow_zigzag.py) supplies the general homology implementation for complexes with faces.

## Checks and coverage

Run from the repository root with the archived prefix. The test script reads only the prefix and measured feature tables plus their metadata.

```sh
Q=../ogi-phylo-results/atg-flow.32u9r9gL
P=/tmp/larch-atg/env/bin/python
export OPENBLAS_NUM_THREADS=1
"$P" -B docs/atg/flow_special_test.py
"$P" -B docs/atg/flow_special_test.py "$Q/panel" | diff -u "$Q/special/coverage.txt" -
```

The tests compare 500 random graph paths against general finite-field barcodes, exercise odd births and gaps, check the causal recurrence against one block triangular solve, and test common coordinate changes, reindexing and temporal direction. The archive has 260 training and 120 additional prefix records, with 4,180 offered actions. The registered 90 rows took 23.85 CPU seconds including fitting on this run. Coverage is descriptive across all prefixes, with no outcome comparison here.

| Views | Attenuated pairs of 7,762 | Weakened links of 7,980 | Edges removed | Age changed | Deletion changed |
|---|---:|---:|---:|---:|---:|
| Site | 1,501 | 2,173 | 224 | 773 | 870 |
| Grammar | 1,539 | 3,196 | 282 | 790 | 795 |
| Physical | 1,556 | 3,196 | 14 | 42 | 35 |
| Proof | 1,551 | 3,196 | 40 | 155 | 131 |
| All four | 1,559 | 3,196 | 546 | 1,300 | 1,435 |

The last two columns count changes among 4,180 offers against retaining all nonzero measured interactions. Since unmodulated prices are integral and weights stay positive, this is the no-threshold graph. Requiring vertices to persist across all three slices while fixing the all-view weights changes age for 1,714 and deletion for 2,218 offers. These controls describe the scale of the readout changes. They do not measure forecast utility, and many actions are dependent through their shared rights.
