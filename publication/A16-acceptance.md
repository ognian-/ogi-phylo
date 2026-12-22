# A16 · Which optimal substitutions does a grammar actually admit?

[Directed test](../src/topology_family_factor_exchange.hpp) · [Independent grammar audit](../tests/topology_family/a16_accept_grammar.py) · [Exact results](A16-B16/d10-accept-summary.tsv) · [Run archive](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/acceptance/) · [A15 starting point](A15-founders.md)

**A legal swap and a score-preserving swap can be different.** In the A15 d10 splice grammar, 10,433 pairs of states have identical costs on the tested live exteriors but different sets of accepting exteriors. These discrepancies point directly to missing productions. Completing the existing state pairs gives 992 times as many named 629 trees. Repricing just the named splits of that grammar gives 1,266 times as many.

All counts below apply to explicitly specified rooted binary grammars with named tips, the original observations and the literal reference. The unrestricted score interval remains **628–629**. These experiments recover feasible 629 trees. They supply no global lower bound on how many trees minimize that score.

## Directed loss at the two nested boundaries

Use the research build with the same resolved donors on production and replay.

```bash
larch3 symbolic-topologies --source first.pb --union second.pb --exchange --compact --directed --out result
larch3 verify-symbolic --source first.pb --union second.pb --exchange --compact --directed --result result
```

The [compact exchange](A15-exchange.md) already computes the excess $d_i(c)$ above the grammar minimum when interior $i$ meets exterior $c$. For the common clades with multiple acceptance classes, compare every unordered pair of live raw inside profiles. The native [directed table](A16-B16/d10-accept-directed.tsv) records both orientations of

$$
D(i,j) = \sum_{c:d_i(c)=0} w_c d_j(c).
$$

The weights count concrete named exteriors, each once. Every combination is structurally legal in this recombination grammar, so the common lower bound implies nonnegative summands. Zero proves inclusion of the winning contexts of $i$ in those of $j$. Two zeros prove equality. The table also gives weighted counts for intersection and both differences, the weighted squared gap on all live columns, and the first witnessing column of each nonzero comparison. Use the same clade, inside row and column in `witnesses.tsv` to obtain the original mixed-radix tree ranks. Equality of prices here concerns the participating exteriors. A context that rejects every row is irrelevant to winner inclusion and absent from the menu.

* At five tips, the three raw rows give one equal pair and two strict inclusions. The more restricted state loses 604,904,351,955,639,840,276,480,000 exterior choices. Deleting its trees would still lose legitimate winners.
* At 70 tips, five rows give six equal pairs and four incomparable pairs. Each separation has witnesses in both directions. Reversing the orientation changes the loss.
* Each boundary recovers the same 2,756,148,702,220,415,328,583,680,000 optima at 629. The populations are nested. Multiplying those counts is invalid.

[Independent replay](../tests/topology_family/a16_accept.py) checks the A14 exterior prices, decodes and scores the ranked trees by Sankoff, and compares the deterministic states and all weights. The [producer](A16-B16/d10-accept-cost.tsv) spent 6,028,193 metered units against 6,024,700 in A15. Sixty small controls supplied 49 pairs including three incomparable pairs. A fresh donor pair exposed a compact propagation error. A structural ancestor of a coupled boundary could occur exclusively on losing paths. The implementation now requests live contexts only where some optimum passes through the span. All raw states remain available for losing swaps and rank decoding. A seven-tip regression and the full exterior comparisons cover this case.

## Exact acceptance on expanded DAGs

The research audit reads each response grammar bottom up, verifies every named partition, recomputes every parent Fitch vector and cost, checks state uniqueness and counts, and independently counts every marked clade by an outside pass. It rebuilds an accepting grammar by propagating one-hole contexts from the reference.

Each context at a span records the exact rerooted exterior profile, its internal cost, the set of child states accepted through that exterior and its named multiplicity. For a fixed sibling state take the union of possible child states over the permitted parents and applicable productions. Multiply by the sibling count **once**. Summing once for every possible parent would duplicate exteriors. Group equal responses and accepted sets. The audit checks the total accepting exterior weight of each state against the independent outside pass.

Two rows can share a new state when they have the same span and the same acceptance bit on every reachable column. The audit checks that each resulting child-class pair has one parent class and that its productions include the entire Cartesian product of raw child members. It then emits the reduced grammar, recounts all states, and recomputes **every named clade support numerator**. Class labels promise acceptance. A caller needing a raw Fitch response must retain the original profiles.

| Grammar | Named trees at 629 | States → acceptance classes | Rules → reduced rules | Omitted tying cells | False inclusions |
|---|---:|---:|---:|---:|---:|
| First expansion | 5.124400 × 10⁹⁴ | 11,337 → 5,862 | 78,821 → 15,627 | 0 | 0 |
| A15 splice | 4.978072 × 10¹⁰⁰ | 34,722 → 29,004 | 295,410 → 136,819 | 24,370 | 14,712 |
| Complete existing state pairs | 4.936320 × 10¹⁰³ | 34,722 → 22,716 | 439,560 → 93,652 | 441 | 409 |
| Reprice the projected splice | 6.300632 × 10¹⁰³ | 35,971 → 22,641 | 478,441 → 91,166 | 0 | 0 |
| Bounded second expansion | 1.418075 × 10⁹⁶ | 13,130 → 6,482 | 98,215 → 19,326 | 0 | 0 |

An omitted tying cell is a rejected raw profile at an exterior class that would literally cost 629 if grafted. A false inclusion counts an ordered pair where substituting the second profile throughout the first profile's winning contexts never raises the literal price, yet the receiving grammar rejects at least one of those substitutions. No tested graft priced below 629. The two restricted arms each have [materialized accepted and rejected examples](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/acceptance/analysis/) with identical exteriors and independent 629 scores. Both rejected trees appear after repricing. Across all five arms the [nested boundaries](A16-B16/d10-accept-nested.tsv) remain compulsory and need just two classes each.

The [per-pair records](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/acceptance/analysis-full/) use the two original state IDs and the first separating exterior index in the audit's insertion order. `x_only` counts exteriors admitting $x$ and rejecting $y$. `loss_xy` sums their weighted positive price increases. The two tests agree exactly on all three fully priced charts. A discrepancy on a restricted chart requires the explicit rejection symbol. No budget or legality assumption is transferred across charts.

## Using the missing choices

1. **Keep the state dictionary fixed.** Test every pair of available child states on an existing named split and admit it if its full parent response and internal cost already exist there. The strictly increasing tip sets permit a single bottom-up recount. Of [461,448 pairs tested](A16-B16/d10-accept-saturation.tsv), 144,150 add productions to the splice. One verified tree uses 58 new rules. The first expansion already passes this closure test without additions.
2. **Keep the named split dictionary fixed.** Forget the state restrictions, recompute the full minimum profile chart on the 90,566 projected splits, and trace every tie from the reference. Just 586,261 profile joins suffice. The result accepts every tree from the previous arm, plus another 1.3643 × 10¹⁰³. A larger state dictionary gives a smaller final quotient.
3. **Compare a different search direction.** Reopen the first 4,096 of the 112,444 distinct coherent contacts of the first expansion, sorting by parent, two children and sibling masks. This adds 5,547 splits. The [independent DP](A16-B16/d10-accept-second.tsv) rebuilds the exact native winner grammars from all 105 original clade sets. The raw bounded chart costs 8,029,776 joins. This arm covers a different part of the tree population.
4. **Combine only the winners' splits.** Match states across languages by named span, full profile and cost, then multiply common child counts and sum common rules. A tree has a unique such state in each grammar. Only [17.87%](A16-B16/d10-accept-overlap.tsv) of the bounded second arm belongs to the repriced grammar. Pooling both winner split dictionaries yields 92,220 splits. Repricing them in 613,329 joins gives **2.731947 × 10¹⁰⁴** named winners, 4.336 times the exact union. This last number includes the new combinations. It excludes the cost of acquiring both menus.

## Fresh donors

[Matched panels](A16-B16/d10-accept-panels.tsv) · [Witnesses and split counts](A16-B16/d10-accept-donors.tsv) · [Native costs](A16-B16/d10-accept-budget.tsv)

| Input pool | Inputs | Repriced count at 629 | Using neither historical split at the 294-tip contact |
|---|---:|---:|---:|
| 52-menu and 57-menu anchors | 2 | 9.185237 × 10⁹⁵ | 66.84% |
| Remaining anchors | 5 | 5.646655 × 10¹⁰⁰ | 83.45% |
| A15 starts | 105 | 6.300632 × 10¹⁰³ | 83.32% |
| Fourteen alternative direct witnesses | 14 | 2.670653 × 10⁹⁵ | 96.21% |
| A15 starts plus those witnesses | 119 | 1.291876 × 10¹⁰⁴ | 89.16% |
| Fresh de novo terminals | 6 | 1.791282 × 10⁹⁹ | 100% |
| All fresh terminals | 16 | 4.148425 × 10¹⁰⁹ | 99.98% |

The fourteen alternative witnesses contain eleven distinct file hashes. The 119 inputs contain 115 distinct hashes. These are acquisition histories. The grammar deduplicates identical productions. The historical alternatives are bits 2 and 4 from the [A15 rights experiment](../tests/topology_family/a15_temporal_rights.py). All listed repriced winners visit their common 294-tip span. These fractions count trees uniformly and do not estimate the probabilities under the search policy. The 16-terminal pool combines six independent de novo starts with ten starts based on R21 trees. The pools differ in size and acquisition work.

**Pure recombination already breaks the de novo plateau.** The six de novo terminal scores range from 630 to 632. Across [all 63 nonempty subsets](A16-B16/d10-accept-de-novo.tsv), 28 can reach 629 and the [three minimal sets](A16-B16/d10-accept-pairs.tsv) are the pairs of 32106 with 32101, 32104 or 32105. Adding all founder NNIs changes no subset minimum. The pair 32104/32106 alone supplies 6,442,450,944 named 629 trees. The compact and full native runs agree, and the audit materializes a tree from each pair. The launch, search and TBR work on these lineages is recorded by the [acquisition study](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/founder/acquisition.tsv).

A [second native iteration on the 16 terminals](A16-B16/d10-accept-iterations.tsv) tested 51,382,846 previously unresolved orientations, then repriced 2,511,889 splits in 27,905,523 joins. This larger constructive grammar contains **4.594495207 × 10¹²⁰** trees at 629. Its 320,888 states carry 23,992,739 productions. Construction consumed 11,443,258,815 metered units. Replay consumed 11,827,236,874 units. Both peaked at 1,456,377,305 owned bytes. The separate [offline repeat on 105 starts](A16-B16/d10-accept-repeat.tsv) reproduced the 1,279,015 projected splits but stopped at the 12 million join cap. That incomplete chart supplies no count. The [native run](A16-expansion.md) completes the same projection in 13,674,146 joins. Counts of tests skipped after both splits have been seen can depend on traversal order.

## Reproduction

```bash
tests/topology_family/a16_accept.sh /path/to/larch3 ../ogi-phylo-results \
  ../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/founder NEW_DIR
pins=$(realpath publication/A16-B16/d10-accept-charts.sha256)
(cd NEW_DIR/analysis && sha256sum -c "$pins")
```

The [driver](../tests/topology_family/a16_accept.sh) optionally takes a fifth argument pointing to the native A16 expansion folder for byte comparisons. Set `A16_REPEAT=1` for the two larger iterations. The C++ exchange and expansion commands run without Python. Independent checks and discovery here are research scripts. The [archived measurements](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/acceptance/) include replays and producer costs. Timings are descriptive, collected under shared load. The [streaming audit](A16-B16/d10-expansion-audit.tsv) independently checks the large emitted grammars and their materialized witnesses.
