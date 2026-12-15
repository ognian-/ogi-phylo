# Predicting search outcomes from physical donor choices

**The best immediate physical action was inexpensive to price on these small grammars.** Across 60 held founders it saved 99 points on installation over carrying forward the best folded pair. After another donor and two native searches its advantage was 55 points, with an interval spanning zero. Adding the full signed filter to the first correction changed 18 decisions and cost 19 terminal points. There is no reliable terminal advantage for the filter here.

## Held outcomes

The [native intervention study](realize_actions.md) submitted every option and independently replayed its proof and witness. The [frozen policies](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/choices.tsv) each take one observed outcome per founder. Smaller chart and checked terminal scores are better. The lower-bound sum was 7,504 for every arm, and verified upper bounds equaled terminal checked scores. Work is in millions of native meter units. These figures exclude fitting, scoring the unused offers and external evidence checks.

| Policy | On installation | After next donor | Terminal | Gap | Work | Packed / split / graft |
|---|---:|---:|---:|---:|---:|---:|
| Hold | 25,563 | 25,520 | 20,852 | 13,348 | 542.3 | — |
| Anchor | 25,537 | 25,506 | 20,855 | 13,351 | 456.3 | — |
| Cross-root | 25,509 | 25,486 | 20,835 | 13,331 | 399.1 | — |
| Random | 25,500 | 25,485 | 20,896 | 13,392 | 443.5 | 19 / 18 / 23 |
| Carry | 25,521 | 25,493 | 20,846 | 13,342 | 463.1 | 60 / 0 / 0 |
| History | 25,522 | 25,497 | 20,825 | 13,321 | 452.2 | 60 / 0 / 0 |
| Temporal | 25,515 | 25,489 | 20,828 | 13,324 | 459.5 | 60 / 0 / 0 |
| Cheap | 25,473 | 25,461 | 20,876 | 13,372 | 500.3 | 7 / 12 / 41 |
| Greedy | 25,422 | 25,415 | 20,791 | 13,287 | 484.6 | 29 / 10 / 21 |
| Physical | 25,437 | 25,429 | 20,844 | 13,340 | 484.3 | 7 / 17 / 36 |
| Direct | 25,445 | 25,433 | 20,840 | 13,336 | 505.1 | 8 / 19 / 33 |
| First | 25,447 | 25,435 | 20,843 | 13,339 | 486.5 | 11 / 22 / 27 |
| Spectral | 25,460 | 25,448 | 20,862 | 13,358 | 460.8 | 15 / 20 / 25 |

The [paired comparisons](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/contrasts.tsv) use 4,000 percentile bootstrap draws of whole founders. Intervals describe totals over 60 founders. The primary comparison is spectral minus first. Others are exploratory and do not adjust for multiple comparisons.

- **Spectral versus first.** Eight partner changes and 15 packaging changes affected 18 founders, including five changes in both. The terminal difference was +19 [−43, +78], with three wins, 51 ties and six losses. Omitting any single founder left a cost of 5 to 41 points. The immediate difference was +13 [3, 25]. [Twenty of 32 shuffled fits](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/nulls.tsv) matched or beat the spectral terminal score.
- **Immediate versus terminal pricing.** Greedy minus carry was −99 [−123, −76] on installation and −55 [−183, +68] at the terminal literal. The exact physical features improved the fitted model over cheap features by 36 points immediately and 32 at the end [−138, +66]. Choosing the best realized terminal action retrospectively among the nine would score 20,563. That outcome is unavailable to a prefix policy.
- **Changing the donor only.** A [secondary check](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/packaging_checks.tsv) keeps carry's partner and grafts the same topology. Grafting saved 82 immediate points [59, 105] with 33 wins and no losses. It saved 69 terminal points [−43, +187], scoring 20,777 with 15 wins, 32 ties and 13 losses, at an additional 69.8 million work units. Splitting carry's pair scored 20,846. The [restricted policies](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/restricted.tsv) reselect the partner separately under each packaging. They answer a different question from [holding each nomination fixed](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/same_partner.tsv).

## What one action buys

At a fixed prefix, a named production identifies a root partition, a child cover and a partition inside that cover. A physical donor also supplies the parent's stored genome and choices in the other slots. Two proposals with identical named rights can therefore produce different sets of trees.

In this study every founder has two possible top partitions and eight triplets with two states apiece. The uppermost partition includes the root-specific anchor grouping. Each descendant partition fixes its complete topology, so free ancestral relabeling leaves a finite chart indexed by a top partition and eight bits. For each **exact** top key $g=(r,\gamma)$, with named partition $r$ and full stored genome $\gamma$, pool the slot rights of the literals with that key into $M_g$. Let $D(b)$ be the eight rights required by bit string $b$. The exact physical price in this family is

$$
   \min_{g=(r,\gamma)}\ \min_{b:\ D(b)\subseteq M_g} F_r(b).
$$

The code computes all 512 free Sankoff scores $F_r$ on original sites, including the fixed reference edge. Stored labels constrain which sibling choices can combine. They need not minimize the score of the resulting tree. General DAGs with unresolved choices below these children would also need recursive compatibility checks.

[The implementation](realize_geometry.py) decodes root and triplet labels from the proposed literal files, checks reference and named leaves, and prices complete assignments separately for every root key. The **folded** control pools all top genomes of one named partition. The **greedy** control chooses the smallest physical chart price after the action. Both use the current prefix only.

## Matched forecasts

[The plan](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/PLAN.json) fixes the comparison. Each founder has one anchor and three distinct same-root partners chosen using two consecutive price snapshots. Selection uses the latest best partner, the preceding best among those left, and a seeded remaining partner. Each pair can be packed in one optimized donor, split across two individual donors, or grafted into a donor whose root genome matches the earliest incumbent with that top partition. Other internal labels in a graft minimize cost given that root genome. The same nine actions are available to all fitted policies. Hold, anchor alone and a separate cross-root offer supply fixed comparisons. Label-blind ties prefer packed, then split, then graft. A seeded partner digest breaks remaining ties.

The 80 training founders supply 720 same-root action outcomes. We fit within-founder differences in **negative terminal checked score** using ridge regression with penalty 0.05 after training-only scaling. Each training target and feature is centered across all nine choices. This removes arbitrary offsets common to a founder. All nine prefix offers are known when centering the held features. Neither the next donor nor any outcome on the 60 held founders enters the fit. Four further pilot founders exercise the physical chart tests. [The lock](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/freeze.json) pins choices, restricted choices by packaging and 32 shuffled fits before opening held results.

| Policy | Input for ranking |
|---|---|
| Carry | Current folded price of the named pair |
| History | Two snapshots of conditional gains, interactions, root margins, eligibility and entry into the menu |
| Temporal | History plus direct signed paths in the folded graphs |
| Cheap | History plus literal costs, root label distances, matched root and child labels, shared sibling support and donor count |
| Greedy | Exact immediate physical price |
| Physical | Cheap plus immediate price change, loss against folding, assignment excess and number of additional supported topologies |
| Direct | Physical plus folded temporal features, activation prices and direct signed paths at each exact parent key |
| First | Direct plus the first quadratic correction |
| Spectral | First plus the part of the resolvent left after training projection onto the earlier features |

## Coherent activation and the signed filter

At both preceding snapshots, attach the same proposed package to the then-current prefix as a hypothetical comparison. At each offered top key, keep all current slots and the package's non-target choices. Withhold the requested rights, then price the effect of enabling zero, one or two of them. A third, currently missing production on that root may enter these comparisons as a hypothetical slot choice. Such comparisons describe possible local interactions. Only the submitted rights enter the actual installation. The incumbent remains available if a support lacks a complete sibling assignment.

Spillover from one target to its neighbors can matter even when the two targets are in different keys. Compute a separate graph at each key and sum its incoming and outgoing contributions. A direct path between the two nominated rights requires both to be in the same graph. No path crosses a genome mismatch. The same named rights at the same top key are linked across the two counterfactual snapshots.

[The signed operator](frontier_geometry.py) uses one directed graph of enabling and complete suppression and another of signed interaction. Positive edges preserve a sheet of the double cover and negative edges exchange sheets. Same-sheet minus opposite-sheet responses retain the sign. Direct controls include degree, positive-negative cross terms, short walks and the raw response from $-L$ for the local edge Laplacian. First uses the corresponding block of $L^2$. Spectral adds the residual response from $(I+L)^{-1}$, after projection on the first model's training columns. The shuffled fits permute these response vectors within founder, keeping either the partner or the packaging fixed. These diagnostics do not change proof or admission rules.

## Coverage, cost and limits

The physical chart matched native installation prices for all 720 same-root training options and 540 held options. In the held split, packed and grafted donors each supported both contacts at one top key in 180 of 180 cases. No split submission did. Split can improve the price through either target separately. The [observed strict improvements](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/summary.json) numbered 30 packed, 50 split and 90 grafted. Loss against the folded price summed to 329, 302 and 166 respectively. These 180 comparisons per format are clustered within 60 founders.

Only 143 of 540 held options produced any nonzero filter channel. After projection onto the earlier features, 0.358% of the standardized training energy remained. Rescaling this small residual was unstable. The [root mean square of the predicted centered utility](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/prediction_scale.tsv) grew from 2.92 training to 7.47 held, compared with 2.78 to 3.42 for first. The largest absolute held spectral prediction was 68.94 points against 18.80 on training. This suggests testing shrinkage of poorly supported residual directions on fresh founders. The reported decisions retain the original penalty.

The [Python CPU counters](../../../ogi-phylo-results/atg-realize.tKbsBRi2/geometry/timings.json) sum both workers over 140 founders. Reading and decoding donor labels and reconstructing observations took 7.77 seconds. After that shared preparation, cheap attributes took 0.105 seconds. Initializing the 512-score tables and computing the original chart took 0.752 seconds. The extra current-price lookups took 0.085 seconds across 1,260 options using a shared cache. The folded feature pass took 5.47 seconds and the coherent activation pass 6.96 seconds. Both include directed block construction and solve time. These are offline measurements on a small exhaustive family. General deployments would need to charge acquisition of each proposal as well.

## Reproduction

Use Python with NumPy from the repository root. Set `ROOT` to the [study archive](../../../ogi-phylo-results/atg-realize.tKbsBRi2) and run the complete replay. It checks all four pilot founders by explicit sibling products, reconstructs the physical prices, refits using only the training table, verifies the nomination lock and compares all deterministic outputs.

```bash
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/realize_geometry.py "$ROOT" check --workers 2
```

For a fresh experiment, generate the [physical menus](realize_trials.py) and run the [native training pass](realize_actions.md). Run `prefix --workers 2` and then `freeze` in place of `check --workers 2`. The held native grading pass requires the resulting lock. Run `score` after that pass. Timings are excluded from byte comparisons.
