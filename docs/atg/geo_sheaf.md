# Transporting paid contact responses between three grammar panels

The question is whether the effect of a proposed donor survives changes to the grammar. One contact can behave differently with every available partner. This experiment compares the **conditional gain against the same named partner** before and after each prefix addition. It uses only the three paid panels, the current prefix literals and the proposed donor literals. It does not read a later donor, a search outcome or a proof price.

[The extractor](geo_sheaf.py) returns one row per non-hold action in [the common forecast order](survive_predict.py). A scalar control sees one aggregate per contact. A second control keeps the multivariate signals and degrees but deliberately misaligns partner names. The direct controls retain observed disagreements and low-order responses. These are forecasting features. A filtered value cannot authorize a grammar addition or certify a score.

## One vector per contact and stage

A vertex is a stage and a named contact. The name binds the top partition, child cover and requested resolution. Write $B$ for the current unmarked minimum, $C_a$ for the optional singleton price and $C_{ab}$ for the optional pair price. These are the root envelope prices, including the reference edge. Form

$$
s_a = B-C_a,\qquad d_{ab}=C_a+C_b-B-C_{ab}.
$$

The local vector space, or stalk, has one coordinate for $s_a$ and one for $d_{ab}$ per measured partner $b$. Each pair thus has two copies, one at each endpoint. Negative interactions are retained. Across incompatible roots the pair quote measures competition with a bypass, never simultaneous use of both contacts. Unmeasured pairs have no coordinates.

Each row of the coboundary $B_1$ subtracts two restrictions to the same scalar quantity.

| Edge | Restriction at the two ends |
|---|---|
| Measured pair within a panel | $d_{ab}$ and $d_{ba}$ |
| Same contact at consecutive stages | Its singleton gain at each stage |
| Same contact with the same paid partner at consecutive stages | $(s_a+d_{ab})/\sqrt{2}$ at each stage |

The last restriction compares $(C_b-C_{ab})/\sqrt{2}$, the directed benefit of adding $a$ after $b$. The denominator gives every restriction unit norm in local coordinates. Restricting to a partner alone and restricting to its sum with the singleton give noncommuting rank-one projections. The coupled model therefore differs from solving disconnected paths separately for each channel.

For an observed section $x$ the within-panel copies agree. Its energy $\lVert B_1x\rVert^2$ is the sum of squared singleton changes and half the sum of squared conditional changes on directed overlaps. The spatial equations still affect propagation and the response to an intervention. No comparison jumps over a missing stage.

A useful check follows from the kernel equations. Singletons must agree along their observed paths. Subtracting these equalities from conditional equalities identifies the matching pair interactions. The two orientations of a pair also agree within each panel. The nullity is therefore exactly the number of contiguous singleton runs plus the number of contiguous **unordered** measured-pair runs. This count is independent of every observed price.

## Package injection and readouts

At each stage take today's proposed bundle restricted to its contacts measured there. For each such $a$, place one unit on the singleton. At partner $b$, add one unit when a common offered physical label carries both requested choices. A physical label matches only when the root partition and all stored root-genome bytes agree. Also find same-root measured partners whose alternative choice is already carried at an offered label for $a$. Spread one unit of squared weight uniformly over those partner coordinates. The two contributions can add. Normalize the resulting bundle to unit Euclidean norm, retaining an all-zero vector for a missing bundle. Historical coverage remains explicit.

Write $J_t$ for these injections, $x_t$ for the measured section restricted to stage $t$, and $b_t$ for the difference between each root-specific singleton gain and its envelope gain, supported on singleton coordinates only. These loads use current and earlier prices. The Laplacian is $L=B_1^\top B_1$. With $m$ the median positive eigenvalue, use the full heat and resolvent operators

$$
F_H=\exp(-L/m),\qquad F_R=(I+L/m)^{-1}.
$$

The zero operator uses $m=1$. Both filters retain the complete kernel. The extractor computes $y=FJ_2$ and the same 14 readouts per filter.

| Readout | Quantity |
|---|---|
| Return and spread | $J_2^\top y$ and $\lVert y\rVert^2$ |
| Current, root, competitor | $x_2^\top y$, $b_2^\top y$, and current response excluding the bundle vertices |
| Earlier return, load and root | $J_t^\top y$, $x_t^\top y$, $b_t^\top y$ separately for $t=1,0$ |
| Earlier mass | Squared norm on each previous panel |
| Far mass | Squared norm outside the current bundle and its immediate spatial and temporal neighbors |

The 21-column `raw` block reports bundle size, shared physical placement, historical attachment, both lag coverages, degree, energy, incident disagreement, the pairing of the two gradients, partner counts, current and lagged loads and first- and second-order Laplacian responses. All names and column order appear in `NAMES`. The two low-order controls use the same spectral scale, so this block does require its computation.

The `scalar` and `scalar_resolvent` blocks replace each restriction by an identity on one scalar at each vertex, keeping every incidence and its multiplicity. Project each observed load onto the normalized local all-ones vector and use the local norm of the package injection. The `shuffle` and `shuffle_resolvent` blocks instead rotate the previous partner list by one position within each partner root and temporal contact overlap. The original interaction copies, current signals, eligible overlap counts and all diagonal Laplacian blocks are preserved. The global rank can change. This is a fixed misalignment test and does not provide a permutation p-value.

## Audit

The [historical prefix table](../../../ogi-phylo-results/atg-geometry.ymScrxGV/sheaf/prefix.tsv) includes 140 earlier and 60 subsequent founders. Their paid-incidence graphs are all isomorphic after canonical ordering. This permits reuse of a factorization indexed solely by the ordered restrictions. No signal or learned parameter is cached. It also limits the diversity of this structural experiment.

* Every coupled graph has 35 vertices and 409 coordinates. Its 408 equations comprise 187 pair identities, 21 temporal singleton overlaps and 200 directed conditional overlaps. Rank 308 and nullity 101 match the run count on each graph.
* The [energy audit](../../../ogi-phylo-results/atg-geometry.ymScrxGV/sheaf/summary.json) found nonzero temporal disagreement on 191 founders. The shuffled graph has rank 369 despite matching every diagonal block. Both heat and resolvent controls changed at least one readout by more than $10^{-10}$ in every one of the 2,200 action rows. This detects a real change in the operator without establishing any benefit to prediction.
* [Six tests](../../../ogi-phylo-results/atg-geometry.ymScrxGV/sheaf/tests.log) cover missing observations and gaps, equalities and rank, repeated eigenvalues, direct matrix-function checks, local degree preservation, permutation of input contacts and candidates, and histories that differ before the last snapshot. The audit decodes the earlier protobufs again and compares the resulting features with the [independently stored panel](../../../ogi-phylo-results/atg-geometry.ymScrxGV/panel/sheaf.json) at its published eight-decimal precision.

Run from the checkout with NumPy and SciPy. Omit the optional panel argument to audit the prefix prices alone.

```sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/geo_sheaf_test.py -v
python3 -B docs/atg/geo_sheaf_test.py --audit ../ogi-phylo-results \
  --panel ../ogi-phylo-results/atg-geometry.ymScrxGV/panel --out /tmp/geo-sheaf-check
```
