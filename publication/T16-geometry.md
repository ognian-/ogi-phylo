# T16 · which search histories expose profitable actions?

22 December 2026 · [Campaign](A16-B16.md) · [Frozen founder experiment](T16-founders.md) · [Archive](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/geometry/)

**The strongest evidence favors pooling branches early.** Consecutive single-lineage trees never improved on the best observed snapshot in 357 small union grammars. Combining the six independent-start trajectories by TBR step improved the best individual in 31 of 35 rounds. In 14 rounds it beat every pair of current trees. Two rounds required four founders. These are exact finite-menu comparisons on one dataset, with correlated windows, common donor sources in other arms and unequal proposal costs.

## A sealed comparison of ordered edits

The [protocol](A16-B16/t16-geometry-plan.txt) and [input and forecast hashes](A16-B16/t16-geometry-lock.tsv) separate the paid menu from the labels. The two `orders.tsv` entries in the lock are A15 training and A16 paid orders, in that order. On A15 only, train the original pair predictor and separately regress its within-start residual on each additional representation. Each start has weight one. Standardized ridge penalty is 0.25. For the fresh 158 starts, commit one ranking per start and method using only the paid prefix. Then pay the 22 remaining edit attempts for the selected pair, with the best paid score always available. Exhaustive labels grade all policies. The [checks](../tests/topology_family/t16_check.py) match all 46,524 direct estimates to the separate founder experiment and every direct choice. Every predicted legal third action matches the actual legality vector.

The [operator](../tests/topology_family/t16_geometry.py) uses a named cut and graft as an action. Each actually possible ordered path $A,B,C$ defines a separate face with boundary $AB-AC+BC$ on canonically oriented edges. An omitted pair is a formal edge and does not invent a legal path. Never fill a face from three pair tests alone. At the endpoint of $AB$ require both component clades to be present and their union to be absent. The [history](A16-B16/t16-geometry-history.tsv) records whether each remaining right was available at the root, after $A$ and after $AB$. Of 694,925 legal faces, 665,212 persist at all three times, 1,818 disappear and return, 13,216 activate after the first step and 14,679 activate only after the second. There are 650,751 with a full price stencil.

If all three single prices and all three ordered pair prices are available, predict the saving from $C$ by

$$z_{ABC}=(p_A-p_{AC})+(p_B-p_{BC})-(p_0-p_C).$$

On an incomplete stencil use the first available marginal in the order $A,B,0$, or zero. This fallback is a feature only. For the oriented boundary matrix $B$ and edge incidence counts $D$, apply $K=B^\top D^{-1}B/3$ twice without forming the square matrix. Its spectrum lies in $[0,1]$ by Cauchy–Schwarz on each edge. Summarize $Kz,K^2z,z-Kz$ within each ordered pair by best margin, mean, mean square, positive count and guarded upside. Compare with unsigned incidence, shuffling $z$ within each pair, the rights frequencies alone, and transport on all and complete stencils. The small matrix controls check orientation signs, relabeling, degree normalization and duplication. Forecast costs include forming these faces on the observed menus.

| Arm | First choices changed vs direct | Changes with gain available | First hits / 38 | Gain / 63 | Mean within-start AUC |
|---|---:|---:|---:|---:|---:|
| Direct | 0 | 0 | 38 | 63 | 0.978146 |
| Rights | 63 | 11 | 38 | 63 | 0.978576 |
| Price transport | 80 | 18 | 38 | 63 | 1.000000 |
| Oriented | 109 | 20 | 38 | 63 | 0.986198 |
| Unsigned | 61 | 10 | 38 | 63 | 0.972035 |
| Shuffled alignment | 118 | 28 | 36 | 61 | 0.959028 |
| Transport + oriented | 98 | 17 | 38 | 63 | 1.000000 |

All extra fits vary on all 38 informative starts, which span 13 seed groups and contain 412 productive pairs. AUC measures ranking a strict gain above a failure. It ignores the magnitude of the gain. Even transport with shuffled geometry reaches AUC 1 here. No first-choice improvement over direct is possible on this holdout. The two shuffled misses disappear by choice two. The [summary](A16-B16/t16-geometry-summary.tsv) includes ranks 1/2/4/8 and start families (`de` denotes de novo). [Lineage results](A16-B16/t16-geometry-lineages.tsv) retain the dependence structure. See the [five-tip intervention](T16-founders.md) for a separate, deliberately selected stress test.

## Actual evolution of named alternatives

These are descriptive follow-ups. For the [parent study](../tests/topology_family/t16_history.py) compress consecutive duplicate topologies in the 421 verified observations on 16 trajectories. Each of the 357 remaining transitions is to a strictly lower score. This is a sequence of recorded incumbents and may skip search steps. A snapshot carries its 590 named NNI alternatives. Of 210,630 source occurrences, 203,128 remain NNIs at the next snapshot, 7,502 leave, and only 14 returning occurrences were seen before a gap. Just 322 retained prices change in relative gain. Of 1,671 improving next-step actions, 27 are new to that transition. **None** of the other 1,644 passed from nonpositive to positive. Persistence alone cannot identify a reversal on this sample.

Build an incidence graph on the last three observed menus. Each action touches the named cut, graft, removed clade, parent and created clade in its own frame, and one shared action identity across time. Average signed savings within each incident set, then over sets, twice. Compare that normalized diffusion with the spatial walk alone and identity averaging. Use these responses to break ties in the current price. The target is a surviving action that improves the next parent, scored retrospectively. The discarded and newly acquired actions remain in the transition ledger.

Of 251 transitions with an available hit, direct hits 203 and collects 340 points. Spatial smoothing hits 207 with 332 points and the temporal operator hits 206 with 331. The [table](A16-B16/t16-geometry-window-summary.tsv) separates search and TBR. All 357 exact grammars on the current and up to two preceding trees admit several trees but only one optimum, at the best snapshot price. This panel has neither plateau trajectories nor profitable reversals among retained NNIs.

## The shared donor index changes the experiment

At each of 35 TBR indices take the current tree on each of the six de novo lineages, carrying its last tree forward once stopped. This is alignment by scan index, without assuming equal wall time. Pool their named splits and solve the exact response DP including the reference. At step 0 the best individual, pair, triple and quartet score 658, 655, 654 and 653. At step 31 the joint grammar first reaches 629. The last six-way grammar contains 254,273,975,746,560,000,000 distinct 629 trees. The three winning terminal pairs all use 32106. Earlier steps require different donors.

A [64-bit truth table](../tests/topology_family/t16_owners.py) finds all sufficient donor sets in one DP. Bit $S$ means some minimizer at this state uses only donors from $S$. A split's bit is set when any owner lies in $S$. Intersect with both child tables, replace on a cheaper price, union on a tie, then union the winning roots. A strictly costlier subtree with identical response cannot belong to a pooled optimum. Ownership multiplicity carries no arithmetic weight. [All 35 tables](A16-B16/t16-geometry-owners.tsv) agree with 2,205 separate nonempty subset solves. Masks use bits 0 through 5 for 32101 through 32106. Minimum sufficient size is one on four rounds, two on 17, three on 12 and four on two. The mandatory donors for the first two rounds are 32103 and 32104. A policy that retains only the best pair would lose structurally necessary rights.

For the [pair forecast](../tests/topology_family/t16_pairs.py), first pay for all 15 pair prices at each observed step. For each pair let its weight be its saving over its own better parent. Rank the next or fourth subsequent step by current absolute price, current weight, four-frame trailing mean, sum of other incident weights, or the length-three walk through two distinct other donors normalized by their weighted degrees. Break ties by current price then lineage. Exclude windows with no possible success. In the [results](A16-B16/t16-geometry-pair-study.tsv), four steps ahead the trailing mean captures 66 of 72 points of pair-relative opportunity versus 61 for current gain, 38 for current price and 35 for the walk. Restricting to currently unproductive pairs, the mean anticipates 6/9 new opportunities versus price's 5/9. For beating the best **population** member, current price achieves 35 of 47 points versus 11 for the mean. Different targets genuinely favor different rankings. These clocks overlap heavily and were selected after the founder study.

Next test donor retention before saturation. Freeze predictions at a paid prefix, remove future donor access except for the nominated set, and compare the eventual price and volume at equal acquisition cost. Keep a direct trailing-gain baseline and measure which minimal sufficient sets survive pruning. A new operator must predict complementary donors before their favorable joint price has already been paid for.
