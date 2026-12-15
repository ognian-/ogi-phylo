# Which partner histories are worth keeping?

**Keep the identities of previously active contacts first.** On the Startmat path HB → FHB → FHBX, knowing which contacts had previously helped any partner recovered the observed turnover counts on all 572 surviving active pairs. This failed on the next step. It missed all 32 earlier changes among 268 pairs evaluable through FHBXY.

[Driver and exhaustive small checks](diverge_natural.py) · [Endpoint availability](../../../ogi-phylo-results/atg-diverge.J37CS3H5/natural/report/masks.tsv) · [History comparisons](../../../ogi-phylo-results/atg-diverge.J37CS3H5/natural/report/retention.tsv) · [Current predictors](../../../ogi-phylo-results/atg-diverge.J37CS3H5/natural/report/static.tsv) · [Indistinguishable cases](../../../ogi-phylo-results/atg-diverge.J37CS3H5/natural/report/aliases.tsv)

## An inexpensive safeguard against missing history

Use the [previously reconstructed prefixes](flow_natural.md). F, H and B are the three historical Startmat donors, X and Y two subsequently added checked witnesses. Each timestamp has one symmetric binary matrix per root partition. Its entry \(A^r_{ij}\) is one when the optional pair beats **both** optional singletons at that root. Every price comes from optimizing a single coherent derivation. A nonzero entry does not guarantee simultaneous compatibility with a third contact. With \(M_{ij}=\{r:A^r_{ij}=1\}\), turnover counts roots in the symmetric difference on the common root dictionary.

Match contacts by named partitions and child slot. A contact missing from the preceding catalog is unknown. A known contact absent from the active list has a proved all-zero row. This distinction matters when forecasting from two snapshots. The task is to rank currently active pairs by whether their support set changes on adding the **next** donor. Record the predictions before loading the historical outcomes. Remove pairs no longer available to price from the graded denominator and report that coverage separately.

For the measured old menu, let \(L\subseteq M_{ij}\subseteq U\). If either old contact was inactive, both sets are empty. If both were active, take an empty lower set and allow every common root in the upper. For the current support \(N\), the earlier-to-current turnover satisfies

\[
 |N\setminus U|+|L\setminus N|\ \leq\ |N\triangle M_{ij}|\ \leq\ |N\setminus L|+|U\setminus N|.
\]

These are bounds on historical turnover only. The lower endpoint can match reality without the endpoints meeting. On the HB path, 182 later-evaluable pairs had an inactive endpoint in HB. All 182 gained support in FHB. The other 390 had zero measured turnover, which the activity list alone could not establish. On adding X, 336 of the 572 pairs lost support. Ranking by the lower endpoint achieved AUC .771 and 64 hits at 64 checks. The [fuller history control](flow_natural.md) based on prior slack had higher AUC .936 and 62.86 expected hits at 64 checks. On H → FH → FHB, the same activity list recovered all 349 comparable numerical turnover counts, but ranking by turnover had AUC .417 and only 3.67 hits at 64.

## Retaining selected partner columns

For each root, save every edge touching a selected contact, then one activity bit per remaining vertex for the **residual graph**. A residual edge can exist only between active vertices. Exactly two residual active vertices force that edge. This gives stricter bounds. We checked them on every four-vertex graph and every selection of columns. A greedy vertex cover is a lossless limit, since it leaves no residual edges.

The old HB graph has 95 active contacts, 485 distinct edges and seven roots. Their active IDs take 1,425 bits with 15-bit local marks. This assumes the named dictionary and old availability mask remain accessible. Beyond that shared cost, seven residual activity bits per contact take 665 bits, a packed sparse edge list takes 10,185 bits, and eight selected columns with residual bits take 5,733. Sixteen columns already cost more than the sparse list. These are idealized bit counts, excluding indexing, headers and runtime overhead.

At eight columns, choosing highest degree certified exact turnover for 393 of 572 pairs, compared with 270 by spectral leverage. Leverage sums the squared leading left singular vectors of the contact by (root, partner) matrix, keeping all ties at the requested rank. For each root we also estimated the unobserved matrix by \(CW^+C^\top\), with retained columns \(C\) and their principal block \(W\). We thresholded at one half and imposed the hard interval. This estimate missed 106 turnover counts with degree selection and 93 with leverage. Spectral estimates remain advisory. Storing only the active IDs was sufficient here for the numerical lower estimate.

## Which ties do richer contexts break?

Among the 572 FHB pairs still available after X, 6,593 positive–negative contrasts had identical current root-wise singleton and pair prices, allowing simultaneous endpoint reversal. Adding the sum of endpoint degrees left 76, adding both degrees separately left 16 and adding degrees per root left 14. For each other possible partner, attach its two root support masks, one per endpoint. Keep this multiset while forgetting the partner names. Even this joint context leaves the same 14 contrasts. Two spectral estimates also leave them tied.

The 14 contrasts occur in two classes of sizes eight and three. Their respective two and one positives have **neither endpoint active in HB**, while all eight negatives have both endpoints active. Prefix activity thus separates the residual ties. The class containing (556,4046) and (6342,10654) gives one example. This is a conditional, post-hoc check. The full labeled price table also distinguishes these pairs. The driver checks whether endpoints can be exchanged while preserving every singleton and pair price with every third contact. This tests single transpositions only.

This finding does not carry over unchanged to the FH prefix of the same target. Only 290 pairs have two comparable previous endpoints, 188 have one and 94 have none. Among the 290, earlier turnover is identically zero despite 190 later changes. Treating every unknown as an inactive endpoint would invent movement.

## Spectral priority and higher-order completion

For each root truncate its symmetric binary matrix by largest absolute eigenvalues, preserving cutoff ties. One contact set gets the maximum over its supporting roots of the minimum reconstructed entry over its pairs. A simple alternative counts common neighbors summed over these roots. For completion first prefer sets supported at two or more roots and use each ranking to break ties. Uniform tie breaking gives the following expectations. The menus and outcomes were previously examined. These are exploratory controls.

| Secondary priority | FH pair completions at 10 of 663 | HB triples at 64 of 816 available | FHB support losses at 64 of 572 |
|---|---:|---:|---:|
| Smaller degree sum | 10 | 54.33 | 42 |
| More common neighbors | 3 | 54.67 | 30 |
| Rank two | 8 | 54.67 | 64 |
| Rank four | 10 | 54.38 | 30 |

The FH positives are old pairs that a newly available third contact completes in a triple beating all proper subsets on FHB. The HB task instead takes all 969 triples of individually profitable contacts. Of the 816 surviving after F joins, 68 now beat all proper subsets even though each proper subset ties baseline. H provided **one prior endpoint on 28 positives and two on 40**. Demanding three prior endpoints leaves 220 proposals and loses all 68 positives. Retain the current representation when the history is incomplete.

Rank two was useful in one loss forecast. Its sensitivity to truncation and the strong direct controls give no case for replacing exact sparse masks. The two FHB prefixes share outcomes. The ten [historical d-series](../../../ogi-phylo-results/atg-diverge.J37CS3H5/natural/report/dseries.tsv) provide 160 search commits with zero productive singleton or pair responses at any root. They offer no independent positive test. This experiment measured retrospective forecasts, with no change to search, verified scores or topology bounds.

[Reproduction commands](../../../ogi-phylo-results/atg-diverge.J37CS3H5/natural/README.md)
