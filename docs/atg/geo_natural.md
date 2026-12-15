# Which pairs become useful when a donor arrives?

**Count losing roots where the pair beats each singleton.** On Startmat this retrieved all ten old FH pairs that a newly available third contact could complete after adding B. It took 17 nominations among 663 eligible pairs. The Gaussian support probe looked competitive until we integrated out sampling noise.

[Driver and unit tests](geo_natural.py) · [Coverage](../../../ogi-phylo-results/atg-geometry.ymScrxGV/natural/coverage.tsv) · [Rankings](../../../ogi-phylo-results/atg-geometry.ymScrxGV/natural/ranking.tsv) · [Transport masks](../../../ogi-phylo-results/atg-geometry.ymScrxGV/natural/masks.tsv) · [Prices and predictions](../../../ogi-phylo-results/atg-geometry.ymScrxGV/natural/predictions.tsv)

## The intervention and the mask

F is the 59,416 literal, H the graft DAG and B the combined portfolio literal. Use [the previous donor grammar](d2_frozen.md) with the fixed reference edge. Pool aliases of each named partition. A contact allows a missing edge to a child partition. For each of FH and FB compare before and after the omitted donor joins. The target FHB [D1 census](d1_results.md) has 68 triples giving 59,415, each with **every** proper subset still at the unmarked 59,416. Earlier work established their existence. This is retrospective, with no new held cohort.

Match contacts by exact parent partition, child slot and child partition using one ordered dictionary of 33,039 tip names. Distinguish newly installed edges from contacts still missing and previously unavailable ones. Rebuild all root-conditioned singleton and pair prices on original observations. Forecast using only those smaller menus and the overlap mask, before the driver reads higher-order prices. An eligible pair is still missing at destination, both its contacts individually help at least one source root, and its **optional** source price is flat. A hit means that one previously unavailable contact completes this pair in a target triple. Count the pair once even with many completions. No assumption that the pair remains flat enters its forecast.

* FH retains 13,694 missing contacts, installs 40 and gains 4,683 new options. Of the 68 triples, 40 share two old contacts and 28 share one. Each of the ten productive old pairs has four completions. Of 663 eligible source pairs, 630 stay flat in FHB. For example FH (6042,7902) becomes FHB (8117,10576). Any one of 3371, 11615, 12271 or 17878 completes it.
* FB retains 1,612, installs 94 and gains 16,765 options. **None** of the 68 triples contains even one old contact. All 21 eligible pairs are negatives. No ranker can remedy this coverage failure.
* In FH, forcing either endpoint of any productive pair costs 59,418. In FHB each endpoint of every hidden triple costs 59,417 forced alone. Independent [exact-use singleton prices](retention_frozen.md) exclude neutral admission as the route to these opportunities. Blank forced cells were unmeasured.

## An integer control and a Gaussian probe

Let \(C_r(S)\) be the minimum cost of a **single coherent derivation** with root partition \(r\) permitted to use a subset of \(S\). Let \(d_r=C_r(\varnothing)-\min_s C_s(\varnothing)\) and \(G_r(S)=C_r(\varnothing)-C_r(S)\). For each pair form the bit set

\[
M_{ij}=\{r:C_r(ij)<\min(C_r(i),C_r(j))\}.
\]

Rank by the number of set bits. For triples use the population count of \(M_{ij}\cap M_{ik}\cap M_{jk}\). These are exact integer comparisons on priced rows. The intersection does **not** prove joint compatibility. At one root each pair is a different optimization. With one root, or identical response profiles, this degenerates to the strict pair flag times root count. On globally flat pairs it then vanishes. The [native interaction probe](rank_frozen.md) collapses roots before assigning hub votes. Here all eligible pairs have zero global incremental gain. This control uses the existing per-root rows, before collapse. The old D2 generator goes further by checking compatible realization traces.

Use the same 4,096 independent standard Gaussian draws per named root for all menus. The support at a direction is

\[
H_S(z)=\max_r\{G_r(S)-d_r+z_r\}.
\]

This corresponds to one root indicator and a fixed score coefficient. The shared singleton statistic averages the minimum of the two increments over the empty menu. The pair statistic averages \(H_{ij}-\max(H_i,H_j)\). In triples take the minimum over pairs per draw. To remove Monte Carlo noise for a pair, set \(a_r=G_r(ij)-d_r\), \(b_r=\max(G_r(i),G_r(j))-d_r\). Independence across roots gives the exact expectation as

\[
\int_{-\infty}^\infty \big[\prod_r\Phi(t-b_r)-\prod_r\Phi(t-a_r)\big]\,dt.
\]

The driver uses quadrature on [−12,12] with step 0.01 and eight decimal places. For triples the integrated control takes the least of the three pair means, a different statistic. The interval is appropriate here because both maxima of the deterministic offsets equal zero.

| FH pair priority | AUC | Hits at 10 | Hits at 20 |
|---|---:|---:|---:|
| Flat | .500 | .15 | .30 |
| Lowest sum of forced costs | .897 | 0 | 0 |
| Shared singleton probe | .982 | 3.03 | 6.06 |
| Shared pair probe, sampled | .987 | 2.94 | 8.82 |
| Shared pair probe, integrated | .979 | 0 | 5.88 |
| Number of supporting roots | .991 | 4.17 | 10 |

Uniform ties are integrated at each budget. The singleton result also holds taking the minimum **after** averaging. Sampling splits ten negatives into two groups of five around the productive tier. Their integrated means are all 0.19192269, above the productive tier at 0.18563577. Counting roots puts five negatives first with four votes, then ten positives and two negatives with three votes. This count and the integration checks were added after seeing the pilot results.

## The reverse price change and an in-panel check

We added a **post-hoc donor ablation**. Removing F leaves HB, where the global baseline rises to 59,419. All 68 target triples contain only contacts that already save a point **individually** on HB. There is no new third contact completing an old pair on this path. The earlier flat filter also misses all 68. This is a different forecasting task. Which previously profitable contacts continue to matter after a cheaper root becomes competitive?

For all 816 triples drawn from the 18 transferable HB contacts profitable in isolation, [the same intersection count](../../../ogi-phylo-results/atg-geometry.ymScrxGV/natural/rebase_rank.tsv) has AUC .9919 and retrieves an expected 54.38 of 68 at 64 checks. Each of three alternatives retrieves zero at 64. These are sum of global singleton gains, best root-wise sum of singleton gains less root debit, and best root-wise half-sum of pair gains less root debit. Only smaller HB menus enter these features. HB uses the same pinned donors, with no older independent price census on that subset.

For **in-panel calibration** use FHB itself as source and allow any third contact. At least three supporting root partitions separates all 42 completable pairs among 1,953 and all 68 hidden triples among 39,711. Counting distinct root baseline prices instead of partitions preserves the FH and FHB count AUC and top-20 results. The half-sum pair rule and Gaussian pair statistic also separate the 68 triples perfectly here. The cheaper controls already exhaust this opportunity.

The panels share observations, grammar parts and the same 68 outcomes. No independent replication follows. The [d-series controls](rank_frozen.md) had no positive vote, which does not exclude root-specific savings. A comparable check needs a higher-degree reference and a donor transition with measurable completions. A practical next test would cache the root masks with losing replies and compare the number of newly verified completions at equal chart-plus-validation work on a separate founder. The masks measure availability of coherent pair responses. They do not by themselves establish physical label compatibility, future search gain or a global lower bound.

[Reproduction commands and environment](../../../ogi-phylo-results/atg-geometry.ymScrxGV/natural/README.md)
