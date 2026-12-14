# Keep pair prices attached to the physical action

[Reproduction script](paired.py) · [Earlier singleton relaxation](implicit-lift.md) · [Frozen Source inventory](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/SOURCE-LOCK.json)

**The full pair test recovered 187 of 189 diagnostic units beyond unconditional pair bounds.** The previous strongest control recovered 155. The two misses share a physical decision. Splitting on that decision and recomputing the test prices both exactly. These are restricted Source minima, with repeated overlapping projections. Neither the totals nor the improvements can be added to an unrestricted proof.

## What changes in the chart

As in the earlier eleven-panel experiment, let $e_i(D)$ be the amount an original costs on a single legal derivation above its independent minimum, including the fixed reference edge. The previous relaxation $J$ combined maxima of singleton conditional costs with unconditional pair prices $p_{ij}=\min_D(e_i+e_j)$. Instead compute

$$
p_{ij,a}=\min_{D\ni a}\bigl(e_i(D)+e_j(D)\bigr)
$$

for a candidate physical edge $a$ of a branching slot. This requires an inside and outside pass with 16 states per pair. At a parent state pair, take the best legal **common** child for that state pair, sum over sibling slots and apply the one-change cap along each axis. Seed the outside with the two fixed reference bases. At the slot replace its optimized contribution by the specified child's contribution before minimizing the whole cost over the parent states. Skip outside work below subtrees containing no choice.

On a common parse keep a vector of maximum through-costs $x_i$ on singletons and $q_{ij}$ on pairs. Initialize with $(0,p)$, combine visited actions and sibling results by componentwise maximum and retain nondominated vectors across alternatives. Bypassing a node carries no new debit. The edge that prevents access to it is already on the path. For each vector minimize $\sum y_i$ over nonnegative integers satisfying

$$
y_i\ge x_i,\qquad y_i+y_j\ge q_{ij}.
$$

Then minimize over vectors. Every actual parse obeys its own inequalities. Replacing a vector by a smaller one only relaxes the test. The result is at least $J$ since all $q_{ij}\ge p_{ij}$. A triple uses the same triangle formula as $J$, now with these three conditional pair prices. For twelve sites the script branches on the largest unsatisfied pair, distributing its remaining demand in every possible integer split. Any feasible final allocation extends at least one such split. Memoize the residual demand graph.

This is a finite application of preserving a shared index. No tensor rank or approximate factorization certifies a score.

## Held grammar checks

All 66 unconditional pair values per panel agree with the exact whole-profile frontier. For each panel the script also picks one edge and pair with the largest excess over both unconditional pair and conditioned singleton controls, deletes bypass routes to force that edge, and recomputes with the separate archived state-word solver. Every such check passed. All 2,420 triples satisfy $J\le B_{\rm paired}\le \Delta$.

| Owner | Site selection | Triple units missed by J | Missed by paired | Full 12-site excess, J / paired / exact | Root vectors, prior / paired |
|---|---|---:|---:|---|---|
| d4 early | historical | 0 | 0 | 2 / 2 / 2 | 3 / 3 |
| d4 early | witness | 8 | 0 | 7 / 7 / 7 | 12 / 21 |
| d4 early | label | 3 | 2 | 10 / 11 / 11 | 9 / 15 |
| d4 late | historical | 2 | 0 | 7 / 8 / 8 | 7 / 9 |
| d4 late | witness | 11 | 0 | 16 / 18 / 18 | 26 / 49 |
| d4 late | label | 0 | 0 | 5 / 5 / 5 | 9 / 12 |
| Startmat early | historical | 0 | 0 | 0 / 0 / 0 | 1 / 1 |
| Startmat early | witness | 0 | 0 | 0 / 0 / 0 | 1 / 1 |
| Startmat late | historical | 0 | 0 | 6 / 6 / 6 | 2 / 2 |
| Startmat late | witness | 10 | 0 | 13 / 16 / 16 | 6 / 13 |
| Startmat late | label | 0 | 0 | 4 / 4 / 4 | 3 / 3 |

The full twelve-site controls use all pair inequalities simultaneously. Four full panels tightened and all eleven matched exact. The two missed triples in early d4 had sites $(1762,1484,1390)$ and $(1764,1484,1390)$. Both relaxed to 5 with exact gap 6. A post hoc split on the physical slot at decoded node 415, group 0, produced the following lower bounds, translated back to the original singleton baseline.

| Selected child | First triple | Second triple |
|---|---:|---:|
| 417 | 7 | 7 |
| 742 | 9 | 10 |
| 743 | 6 | 6 |
| Bypass | 9 | 10 |

This covers the four events. For a required edge keep only paths to its parent and that alternative in the slot. For a bypass delete the parent and propagate empty slots as impossible upward. Recompute the prices before taking the minimum across events. The pivot was identified after inspecting the misses. This demonstrates the value of a split without providing a prospective rule for choosing it.

## Does spectral ordering find useful pair prices?

Assume that all unconditional pair costs and the singleton frontier are already available. Buy conditional costs for a subset of pairs. For unbought pairs keep their unconditional prices. An offline projection of the complete frontier suffices to grade each proposed set, since any row dominated on all coordinates remains dominated on the retained ones. The reward is the sum of improvements over $J$ across triples, at most 32 units here. This measures acquisition of tighter inequalities at equal request counts, without wall-time matching.

Form a matrix $A_{ij,k}=(p_{ij}+p_{ik}+p_{jk}-J_{ijk})_+$ on distinct indices, zero otherwise. Compare row sums, squared row norms, squared norms after a rank-two SVD, and leverage from the same left singular subspace. Include modes tied at the cutoff. The forecast control pretends that a paid pair's entire unconditional conflict recurs on top of each vector's singleton excesses, sets $q_{ij}=x_i+x_j+p_{ij}$ for that pair alone, and ranks by the resulting total predicted lift. This hypothetical price can be wrong and never enters a bound. Rankings use no conditional pair prices or triple outcomes. The grade integrates uniform ties over the cutoff rank exactly by counting selections among the three relevant pairs.

| Method | 3 pairs | 6 | 12 | 24 |
|---|---:|---:|---:|---:|
| Uniform | 2.21 | 4.34 | 8.41 | 15.72 |
| Largest unconditional gap | **13.00** | **15.32** | **19.41** | 28.20 |
| Row sum | 6.67 | 9.56 | 17.89 | 25.00 |
| Squared norm | 7.33 | 13.40 | 18.00 | 25.07 |
| Rank two | 6.00 | 10.00 | 16.00 | 24.00 |
| Leverage | 3.00 | 10.00 | 16.00 | 24.00 |
| Recurring conflict forecast | 9.20 | 10.52 | 18.93 | **28.42** |

**Use direct gap ordering as the first control.** The positive value is in attaching obligations to actual choices. The two-mode decomposition loses to a plain norm and to the direct gap. The forecast's small lead at 24 needs fresh owners.

Do not deploy the dense variant by default. In one Python run late d4 witness took 0.21 CPU s for the singleton pass and previous frontier, 0.21 s for all pair messages and 0.02 s for the new frontier, compared to 0.54 s for the exact frontier. Late Startmat witness took approximately 2.33, 1.76 and 0.15 s respectively versus 1.65 s exact. These diagnostic times exclude input, integer cover, basis preparation and checking. The best use case is a much wider Source with reusable pair messages and a cap on the exact frontier. Benchmark sparse pair updates and end-to-end costs there.

Run from the checkout with NumPy and the trusted sibling archive. A single thread is enough. An optional owner argument such as `d4-early` selects all its panels. The script prints stage CPU times, exact controls, unresolved triples, pivot results and quota averages. Its integer storage and root penalty are sized for the locked inputs.

```sh
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/paired.py
```
