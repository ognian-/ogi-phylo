# Does a shared proof shape improve contact discovery?

[Question and cubic](spectral-discovery.md#connect-the-two-objectives-through-one-topology) · [G4](shared-topology.md) · [Sealed trial](d2_shapes.py) · [Independent score check](d2_shapes_report.py) · [Results and literal trees](../../../ogi-phylo-results/atg-d2.oLQh8lMS/shapes/README.md)

**Keep the signed pair estimate and direct scoring as controls.** In this prospective synthetic experiment, conditioning a rank-three contact score on the correct rooted triple yielded **8.849** held-out changes saved per owner at four proposals. Unconditioned scoring yielded **8.870** and incorrectly matched shapes averaged **8.940**. The hypothesis that correct alignment improves discovery failed both planned comparisons. Scoring the same visible columns directly yielded **10.375**. The G4 proof itself remained useful on its own scope.

## What was hidden

Each owner has twelve tips named `t00` through `t11`, a fixed all-A UA, and 64 distinct binary A/C columns. A random partition gives four covers of three tips each. One exterior joins the four covers in any of 15 rooted binary resolutions. Each cover independently has three resolutions. The founder takes option zero everywhere. Every other complete local resolution has one distinct marker. Thus the product of menus has 1,215 derivations. Restricting to degree at most three gives 527 distinct named trees, comprising one founder, 22 single changes, 136 pairs and 368 triples. Each legal marker set specifies a unique tree. All proper subsets are legal.

We drew a latent genealogy by coalescing pairs on the twelve tips. In 96 **free** owners, all current pairs were equally likely. In 96 **grouped** owners, a pair entirely within one of the four covers had relative weight six. Neither generator selected a winner from the menu. Each column sampled a non-root internal clade, then flipped 0, 1 or 2 distinct tip states with probabilities 1/4, 1/2 and 1/4. We rejected duplicate columns, all-C columns and columns with fewer than two C tips. A further 96 **shift** owners used free coalescence with a second genealogy for the hidden columns. The exclusion of duplicate masks across panels still applies in this stress test.

The proposer saw ten pilot columns $S$ and ten proof columns $P$. The experiment sealed the plan and all lists before drawing a fresh random key for 44 hidden columns $H$. The [seal](../../../ogi-phylo-results/atg-d2.oLQh8lMS/shapes/SEALED.json) binds the plan, input hashes, visible costs, proofs and offers. The [reveal](../../../ogi-phylo-results/atg-d2.oLQh8lMS/shapes/reveal.json) records the key and hash of the seal. This is a staged local experiment without external preregistration.

A purchase is one **exact** triple with every remaining role fixed to the founder. Each policy supplied prefix lists of 1, 4 and 8 distinct triples with the same per-owner randomized tie order after rounding to nine decimals. The primary outcome is the largest decrease in $H$ among the four paid triples or zero from retaining the founder. This measures coverage of hidden improvements. We separately report the best total decrease on $S+P+H$ and the hidden change of that full-score winner. The selected trees can differ.

## What the shared index measures

A native G4 producer chose three ranked anchor names and disjoint projected blocks using $P$ alone. The native verifier checked the receipt from the original ten-column literal. In sorted rank order $a,b,c$, the shapes are $ab|c$, $ac|b$, $bc|a$. For each tree, we restricted its clades to these anchors and identified the unique pair, allowing other tips below the same branch. The G4 cells $f_\sigma$ bound $P$ conditional on this shape. We checked $P(D) \ge f_{\sigma(D)}$ on every candidate. Each receipt applies only to its ten original columns.

Let $g_A = S(0)-S(A)$ for any legal set $A$. For a triple $t$, use $W_t = \max(g_t,0)$. Each triple occurs in exactly one channel $W^\sigma_t = W_t \mathbf{1}[\sigma(t)=\sigma]$ and we check that summing the channels recovers $W$. Aligned scoring multiplies by $2^{-(f_{\sigma(t)}-\min f)/2}$ and normalizes by the largest multiplier on positive pilot support when present. The two wrong-label controls rotate the three cells by one and two positions. Their reported average is the mean of two separately budgeted outcomes.

The explicit $231 \times 22$ matrix places each triple in the three entries indexed by an unordered pair and the remaining contact. Repeated and illegal indices are zero. The decoder averages those three readings from $MVV^\top$, with $V$ the first three right singular vectors, retaining all modes whose Gram eigenvalues are within $10^{-10} \lambda_{\max}$ of the third eigenvalue. Only legal triples are eligible. Of 192 main owners, 176 retained rank three, two retained rank four and 14 had zero positive weight. We used the complete matrix to isolate whether the shared shape and truncation help ranking.

The signed score is $g_{ij}+g_{ik}+g_{jk}-g_i-g_j-g_k$, the second-order expansion at the founder. Degree sums the three incident contact masses in $W$. Direct uses unprojected positive weights. Pilot uses raw gains including losses. Proof uses the shape multiplier alone. Visible controls use $S+P$ in place of $S$. They expose whether the same extra columns carry more information as exact prices.

## Paired results

The [comparisons](../../../ogi-phylo-results/atg-d2.oLQh8lMS/shapes/analysis/comparisons.tsv) preserve one independent unit per owner. The 95% percentile intervals use 5,000 paired bootstrap resamples preserving the sizes of the free and grouped strata. Positive differences favor aligned SVD. The first two comparisons and two superiority checks were specified before reveal. Additional comparisons are exploratory, without multiplicity adjustment.

| Comparator at four proposals | Mean hidden gain | Aligned SVD minus comparator [95% interval] | Wins / ties / losses |
|---|---:|---:|---:|
| Unconditioned SVD | 8.870 | −0.021 [−0.203, 0.156] | 15 / 159 / 18 |
| Mislabelled SVD, mean of two rotations | 8.940 | −0.091 [−0.354, 0.141] | 29 / 132 / 31 |
| Direct aligned | 9.474 | −0.625 [−1.000, −0.266] | 26 / 112 / 54 |
| Raw gains on all visible columns | 10.375 | −1.526 [−2.011, −1.089] | 31 / 70 / 91 |
| Signed on all visible columns | 10.313 | −1.464 [−1.938, −1.010] | 39 / 65 / 88 |
| Direct on all visible columns | 10.359 | −1.510 [−1.995, −1.078] | 30 / 74 / 88 |
| SVD on all visible columns | 9.443 | −0.594 [−1.047, −0.172] | 43 / 81 / 68 |
| Degree | 9.906 | −1.057 [−1.599, −0.547] | 37 / 75 / 80 |
| Raw pilot gains | 9.708 | −0.859 [−1.266, −0.484] | 31 / 92 / 69 |
| Direct pilot | 9.677 | −0.828 [−1.224, −0.458] | 30 / 98 / 64 |
| Signed pilot | 9.578 | −0.729 [−1.167, −0.313] | 32 / 90 / 70 |
| Mislabelled direct, mean of two rotations | 9.492 | −0.643 [−1.044, −0.258] | 38 / 84 / 70 |
| Proof only | 6.125 | 2.724 [2.036, 3.396] | 113 / 43 / 36 |
| Random | 5.948 | 2.901 [2.234, 3.562] | 119 / 36 / 37 |

**The index often has no choice to make.** Sharing one shape across projected blocks raised the G4 floor above independent block minima on 111/192 owners. Yet only 114 had multiple attainable triple shapes and only 89 had unequal proof cells among positive pilot triples. Even within those 89, aligned minus unconditioned was −0.045 [−0.427, 0.337], and aligned minus mislabelled was −0.197 [−0.730, 0.320]. The aligned and unconditioned four-element slates coincided on 122/192 owners. On the separate shift controls their mean hidden gains were 4.042 and 4.167.

**Exact full-score consequences.** At four proposals, full-score gains averaged 14.031 aligned, 14.0625 unconditioned, 16.432 signed visible and 16.604 raw visible. The aligned full-score winner saved 8.776 on hidden columns. An exhaustive choice among all 368 exact triples plus the founder saved 17.823 total on average. For 145 owners the best triple beat the best of every single, pair and founder. Aligned SVD found a triple beating its own proper subsets on 93 owners, versus 128 for raw visible. Only 21 triples across 13 owners improved while every proper subset failed to improve. No four-proposal method found one. If every proper subset were also enabled and priced, mean full-score gains would be 15.052 aligned and 17.172 raw visible. These extra evaluations are outside the four-purchase budget.

**Scope and cost.** The instrument prices all 527 trees on each visible panel, then all 527 on hidden and total columns for grading. It checks every site by a separate two-state Sankoff pass and validates the literal founder on $P$ and aligned full-score winner by named clades, observations and fixed-UA scores. Four-state Sankoff checks include the full founder and best exact triple. The [owner records](../../../ogi-phylo-results/atg-d2.oLQh8lMS/shapes/analysis/owners.tsv) separate native production and replay work from Python process time. Median visible pricing was 4.69 ms per main owner, combined nomination 2.42 ms, and hidden plus total grading 6.72 ms, excluding I/O, native proof work and audit. Policies share a proposal budget and have different construction costs. This small enumeration measures ranking, with no speed or new-language claim.

**Next test.** Gate optional conditioning on multiple attainable prices. When all reachable positive channels have one price, normalization gives the original matrix exactly. Where prices differ, compare a direct signed correction from each proposed tree's exact $P$ cost against any new compression. A shared proof cell is a minimum over possible completions and can discard variation among the actual trees in that cell. Require a fresh held-out improvement over direct scoring and a cost advantage before using the shape vector for steering.
