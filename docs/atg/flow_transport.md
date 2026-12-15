# E3. Following an offer through three price menus

**A competing root hid some of the singleton gain in 684 of 2,108 physically flat development offers.** The raw and filtered histories therefore carry different information from the latest whole-grammar price. Across those 2,108 offers the filtered comparison detected movement in 267 cases with zero raw action discrepancy. Restricting the graph to matched contacts before filtering reduced the total number with a nonzero response from 1,238 to 972.

These are coverage counts on the 260 development founders. They do not measure forecast accuracy. The [operator](flow_transport.py) uses the three observed menus ending immediately before the choice. Its inputs are the prefix, the proposed packages and the observations. No arriving donor, subsequent search result or action outcome is used. The clocks here are donor stages. They do not measure elapsed work or completed search jobs.

## Keep the competitor visible

Run both calculations below for each action. Within either calculation keep every context separate until after computing all three steps.

* **Root.** Use the recorded singleton and pair prices for each top partition that receives a requested contact. These named prices pool choices within that root.
* **Physical.** At each stage attach the same proposed package hypothetically to the then-current prefix. Match the top partition and its full stored genome. Keep the donor's other siblings, withhold the requested rights and quote every measured singleton and pair on this exact parent. A slot lacking all alternatives makes that assembly infeasible. The cheapest intact prefix assembly on the same root remains a fallback. A separate indicator records whether that label was already present. No path joins distinct top labels, even if they carry identical contact names.

A physical sequence measures the response of one fixed hypothetical package to changing inputs. It does not assert that the package existed at the earlier stages. The [finite chart](realize_geometry.py) prices complete assignments using all original sites and the reference edge. We checked all 2,860 active installation and prefix quotes against the archived prices. If two labels supply separate parts of an offer, take the best complete price, then sum their feature vectors. When the two roots differ, each uses the other intact prefix root as its rival.

In one context let $B$ be the baseline, $B'$ the rival price and $C_i,C_{ij}$ the optional prices. The requested singleton gain is $s_i=B-C_i$. The part visible through competition is $b_i=\max(0,s_i-\max(0,B-B'))$. The `raw` block records signed margins, deficits, available and targeted contacts and separate positive and negative incident responses. For each adjacent transition it adds matched, new and retired counts, a change of lead including ties, and total increases and decreases of $s$ and $b$ separately on matched contacts. A change in the rival alone can erase a visible gain while leaving the whole within-root operator unchanged.

## Roles and time

The signed disagreement is $I_{ij}=C_i+C_j-B-C_{ij}$. Let $A_{ij}$ measure the response at $i$ to $j$. For $i\ne j$ set $A_{ij}=I_{ij}$, doubling it when $s_i=0$ and $C_j-C_{ij}>0$, or when $s_i>0$ and $C_j=C_{ij}$. This emphasizes complete enabling and complete suppression. Set the diagonal to zero. The opposite role uses $A^\top$. By contrast, the difference between the two conditional savings alone equals $C_j-C_i$ and therefore sums to zero around a closed path.

Let $D_r,D_c$ be the diagonal matrices of one plus the absolute row and column sums. Use the fixed filter
$$
F=(I-\tfrac12 D_r^{-1/2} A D_c^{-1/2})^{-1}.
$$
The normalized matrix has operator norm at most one by weighted Cauchy–Schwarz. The reverse filter is $F^\top$. The signed operator is advisory. Neither its output nor the prices on this finite menu prove a global topology bound.

For both adjacent transitions let $T$ map the common, observed identities from old to new. Ambiguous names fail the check. New or retired names have no matched history. The action vector $J$ puts $1/\sqrt{k}$ on each measured target at its actual context, where $k$ is the total number of requested contacts. An unseen contact contributes nothing until it is measured. The competitor load is $b$.

### Disagreement square

On the measured intersection, compare old spatial propagation followed by transport with transport followed by new spatial propagation. In current coordinate order the difference acting on $J$ is
$$
d = (T F_{\rm old} T^\top - P F_{\rm new} P) J,\qquad P=TT^\top .
$$
Read $J^\top d$, $\|d\|^2$, $b^\top d$ and $b^\top T F_{\rm old}T^\top J$. Keep both directions and both transitions. The last coordinate is transported response and can be nonzero even for a zero defect.

| Block | Comparison |
|---|---|
| difference | Replace both filters by raw $A$. Exact identity transport then gives the signed finite difference. |
| square | Filter each full menu first, then compare only matched coordinates. |
| common | Restrict raw prices to the common subgraph first, then recompute degrees and filters. |
| square_shuffle | Permute old matched names before the full comparison. Keep the measured domain, codomain and prices fixed. |

The full comparison permits a path through a newly arrived or retired neighbor within a slice. Restriction after filtering retains that path's effect on a common target. A change can also come from degree normalization. The `common` control excludes both effects.

### Causal recurrence

In each direction use two columns $U_t=[A_t\mathbf{1},J_t]$ for disagreement and impulse. The [three-step recurrence](flow_transport.py) is
$$
X_0=F_0U_0,\qquad X_t=F_t(U_t+\gamma T_{t-1} X_{t-1}).
$$
For final columns $x,z$ read $J^\top x,J^\top z,\|z\|^2,b^\top z,\|x\|^2$. The full `causal` calculation uses $\gamma=1/2$. The `zero` control uses $\gamma=0$, `ema` replaces every filter with identity, and `shuffle` randomizes the matched names at $\gamma=1/2$. The exponential control is an unnormalized decayed sum. Both shuffled controls use the same deterministic ordering by SHA-256 of the transition index and name with prefix `flow-715`. No shuffle moves a value to a different root or parent genome.

## Development measurements

The [aggregate receipt](../../../ogi-phylo-results/atg-flow.32u9r9gL/transport/summary.json) and [offer rows](../../../ogi-phylo-results/atg-flow.32u9r9gL/transport/coverage.tsv) cover seeds 7719301–3. Each offer counts once in each applicable row. Flat and gain refer to the current physical installation. Three packages often have identical root vectors. Treat founders as the unit of replication.

| Signal observed in either direction | Physical flat | Physical gain | Root flat | Root gain |
|---|---:|---:|---:|---:|
| Offers | 2,108 | 752 | 2,108 | 752 |
| Target gain partly or fully hidden by rival | 684 | 345 | 1,152 | 455 |
| Raw finite difference on target | 971 | 363 | 1,604 | 647 |
| Filtered square | 1,238 | 552 | 1,715 | 704 |
| Filtered square on common graph | 972 | 365 | 1,618 | 658 |
| Filtered square with zero raw discrepancy | 267 | 189 | 111 | 57 |
| Causal response differs from zero-memory control | 1,355 | 665 | 1,665 | 706 |
| Causal response differs from shuffled transport | 1,339 | 660 | 1,773 | 713 |
| Causal response differs from exponential history | 1,386 | 685 | 1,750 | 728 |

The square rows use squared defect above $10^{-9}$ on at least one transition. The recurrence rows compare $J^\top x$ at absolute tolerance $10^{-9}$. All offers have both arrivals and retirements somewhere in the designed prefixes. Their mere presence cannot distinguish offers. No thresholded subcomplex was fitted here. The fixed unthresholded graph and its matched restriction test temporal ordering without selecting a threshold on outcomes.

## Checks and reproduction

[Six tests](flow_transport_test.py) compare the recurrence with an explicit block lower-triangular solve, perturb future inputs, check a competitor switch, match the direct rectangular square and show a newly arrived neighbor affecting only the full filtered square. They also cover two histories with the same current slice, reordering invariance, malformed prices, physical packaging and mismatched quotes. Run from the checkout with NumPy and SciPy.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/flow_transport_test.py -v
python3 -B docs/atg/flow_transport_coverage.py \
  ../ogi-phylo-results/atg-geometry.ymScrxGV \
  ../ogi-phylo-results/atg-flow.32u9r9gL/transport --verify
~~~

For a new coverage table, replace the destination with an empty directory and omit `--verify`.
