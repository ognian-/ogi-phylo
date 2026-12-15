# When do earlier root prices break a tie?

**History distinguished which pairs would lose support after a stronger donor arrived. It did not distinguish the ten pairs that a third contact could complete.** The most useful extra feature for that task was simply the number of alternative partners each endpoint had.

[Driver and unit test](flow_natural.py) · [Prefix masks](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/report/features.json) · [Transitions](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/report/transitions.tsv) · [Comparisons](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/report/ranks.tsv) · [Aliasing checks](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/report/diagnostic.tsv)

We reconstructed the Startmat prefixes H, then FH or HB, then FHB. We subsequently added X and Y in order, the two [checked cross witnesses](expand_frozen.md). F, H and B are the same inputs as the [earlier calibration](geo_natural.md). These are retrospective donor interventions, all sharing observations. We also audited the original 16 consecutive search commits in each d1–d10 repeat arm of the [survival study](survive_natural.md).

## Forecasts with two observed snapshots

For each root partition \(r\), price a coherent optional menu \(C_r(S)\) with the fixed reference edge. Form

\[
M_{ij}=\{r:C_r(ij)<\min(C_r(i),C_r(j))\},\qquad
A_{ij}=\arg\min_r C_r(ij).
\]

A support vote requires a strict improvement over both singletons. Ownership includes **all** roots tied for the best price, even when the optional pair goes unused. A switch means disjoint owner sets. Directed increments keep the endpoint order while transporting \(C_r(i)-C_r(ij)\) and its reverse. Root and edge keys use exact named partitions and child slots under a common ordered tip dictionary. A local mark or rank may be renumbered.

The predictor takes only the preceding and current charts. It uses no future eligibility test. The driver writes these features before consulting the higher-degree census. Scoring then checks for installed or absent contacts and reports [availability separately](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/report/groups.tsv). A missing predecessor is unknown. A measurable empty support is a zero. Turnover counts symmetric differences on shared roots only. New roots are tracked separately. The grammar pools aliases, so a vote identifies only a named partition.

## Completing an old pair

The earlier ten productive FH pairs all have H histories. Among 663 eligible FH pairs, 627 have both old contacts. All ten switch owners from H to FH and **none** changes its support set. On the 627, the switch flag identifies exactly the same 17 as requiring at least two supporting roots at FH. There is no two-vote tier here. Ranking by raw vote count finds 4.17 of ten at budget ten in expectation, with uniform ties. The switch flag finds 5.88.

For an exact alias check, compare every root's baseline, each singleton and the pair price. Permit only simultaneous endpoint reversal across the whole history. There are 29 current equivalence classes and 37 after including H. All ten positives stay in one class of twelve in either representation. This limits any symmetric score of those isolated prices, including common Gaussian root probes. The two negatives are (6042,13705) and (6183,13705).

Count distinct partners with at least one supporting root, using the whole **current** price chart. Contacts 6042 and 6183 each have 17. Their productive partners each have 31 and contact 13705 has 36. A post-hoc priority requiring at least two supporting roots first, then preferring smaller sums of partner degrees, puts the ten productive pairs first among all 663. This is a lead for a new validation, with no independent claim of precision. The [separate forced-use census](geo_natural.md) excludes these from neutral admission. All productive endpoints cost two points extra forced alone in FH.

For HB, generating triples of individually profitable contacts without a future mask gives 969 proposals, 816 still available after F arrives. Of these only 220 have complete H histories. **All 68 hidden target triples lie outside that linked set.** There is no valid comparison of temporal rankers on the positives there.

## Forecasting a loss of support

At FHB take every pair with a nonempty support set. Of 720 pairs, 572 stay available on adding X. The unmarked minimum moves from 59,416 to 59,406 and changes owner. Of these 572, 336 lose votes and the other 236 keep the same set. There are no additions within this particular panel. The transition table also includes previously inactive pairs, where 19 gain support.

For the HB prefix all 572 pairs have prior histories. Define slack as \(s_r=C_r(ij)-\min_q C_q(ij)\). Use current vote count as primary score and order by a larger secondary value within ties.

| Score on the HB → FHB prefix | AUC for subsequent change |
|---|---:|
| Current vote count | .545 |
| Number of positive directed increments | .607 |
| Prior-to-current turnover alone | .771 |
| Count, then summed prior minus current slack on persistent votes | .928 |
| Count, then negative sum of prior slack over prior votes | .936 |

The last sum is zero for known pairs with no prior votes. This puts newly active pairs high in the ordering. A change in availability alone says little about the eventual score. All five priorities retrieve ten positives at ten checks. At 64 checks turnover retrieves 64, versus 62.86 for count then prior slack and 49.20 for count alone. Whole-ranking AUC and short-list yield favor different controls.

Among 6,593 positive–negative contrasts tied on the complete current pair price vector, temporal turnover gives .943 concordance counting ties as half. It resolves all 76 also tied on the sum of endpoint degrees. For an upper benchmark, assign each equivalence class its **hindsight** fraction positive. This maximizes AUC within the given partition by sorting empirical odds. Its AUC is .847 on current prices, .995 including HB history and .999 with just current prices and degree. These are diagnostic ceilings for symmetric per-pair observables, never operational forecasts. The history, degree and cutoff comparisons are exploratory.

The result depends on the donor path. With FH as predecessor, only 290 of the same 572 pairs link and none had prior turnover. From FHBX to FHBXY, all 352 active pairs stay available and none changes support. Across the six Startmat donor steps no pair both changed support and preserved its count on common roots. Set identity could matter in principle, but these histories offer no test of substitutions at fixed count.

## Actual search histories

The [160 search commits](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/report/snapshots.tsv) contain 50 distinct commit hashes summed by founder. The script checks the G1 file hashes, generation, epoch, ledger total and reference-edge cost. Every independent unmarked chart total matches. All 160 have zero locally improving singletons and zero strict local pairs, including the two-root d10 snapshots. There is no measurable support turnover to rank. None of these diagnostics certifies a new optimum, lower bound or live search improvement.

[Reproduction commands](../../../ogi-phylo-results/atg-flow.32u9r9gL/natural/README.md)
