# T25 · Which tied derivation should donate next?

**Keep direct pricing for donor choice.** The higher-order responses recovered a small pairwise signal on perturbations, then lost it on actual founder histories. The more promising transfer is exact. Across all ten founder groups, the same six-tree ranking survived expansion to the entire receiving history even though the number of winners could change by a factor of 90 at opening. One group shows precisely why carrying the opening multiplier forward can be wrong.

## What was held out

The [protocol](../tests/topology_family/t25_response_protocol.txt) fixes two consecutive physical calls per candidate. Each runs the pinned native T24 optimizer with one TBR pass, one thread and an exact terminal chart. Each branch starts from the same recipient. Its first witness supplies the second source. At both times the recipient receives all the branch's splits. Its score and number of distinct named winning topologies define the outcome, ordered by minimum score and then maximum count. An individual witness alone cannot establish that count.

* **Perturbations.** From R21 witnesses, apply 2, 4, 6 or 8 uphill rotations. Keep this anchor and five neutral neighbors, prioritizing contact with recent edits. The six trees must all tie at the minimum of their union. Fit on 32 menus from d2 and d10. Hold out 12 further menus each on d2, d5, d6 and d10. The fit has never seen d5 or d6. The four alignments are shared across histories and are a limited transfer panel.
* **Early histories.** An additional [transfer](../tests/topology_family/t25_response_transfer.py) uses the same fitted rule. For each of the ten T25 groups of four d10 founders, take all 12 trees at steps 0 through 2. Draw winning rank zero and five distinct uniform alternatives, recording the ranks. Test their six-tree recipient and separately reprice the same physical donors in the full 12-tree grammar. The preceding rank-zero derivation at step 1 supplies the historical view. These 41101–41140 seeds overlap the main temporal study. The new interventions here originate from sampled grammatical winners.
* **Separation.** [Two manifests](A25-B25/t25-response-locks.tsv) bind scripts, inputs, fitted ranks and scores before the respective held donors run. The transfer changes ten input blocks in the original array layout to preserve the fixed shuffle. Unused rows retain their prefix covariates only. All normalization, fitting and basis construction use training rows. No held outcomes are copied into that fit. All 540 physical sources across the training and two held sets are distinct.

The 1,080 actual donor calls yield 1,200 recipient charts including 120 full-history repricings. Native retain-splits checks each recipient minimum. Two inside recurrences check winning counts and a separate [audit](../tests/topology_family/t25_response_check.py) retains all score coefficients. Every count concerns its finite named grammar. No claim follows about a global parsimony optimum or its total number of topologies.

## What the operators know

The [response scan](../tests/topology_family/t25_response_features.py) computes every legal NNI price outside the current grammar by joining its local components to the exterior Fitch context, including the reference. It records both the full neighborhood and operations newly visible relative to the anchor. A move is identified locally by the old clade, replacement clade and parent.

* **Direct** uses neighborhood size, best gain, neutral and strict counts and positive gain sum. The unsupervised `expose` ranks newly visible best gain, strict count and neutral count lexicographically.
* **Names** uses incidence of every legal rotation, with no price or response. The alignment is part of each token. Unseen alignments have zero overlap and default to rank zero. The audit permutes tip identities and verifies that the anonymous features survive the change.
* **Relative** crosses six signed price bins with three bins for how many parent Fitch masks change. **Level** also supplies absolute counts, mask changes and direct statistics. **Current** adds a second layer. After every strictly improving NNI, it summarizes all subsequent outside-grammar NNIs, including newly opened strict and neutral operations. **Anon** adds operation gains, losses and transitions from the immediately preceding tree. Equality of operations within a history is allowed. Physical names never enter its fitted columns.
* **Combined** adds equally trace-normalized identity and anonymous kernels. **resAll** first estimates the direct component. It removes the part of the combined features explained by direct ridge regression and predicts the residual target in the top 12 training modes. This retained 32.6% of residual trace. The corresponding anonymous basis retained 73.2%. Controls keep every mode, omit the temporal or identity channels, or shuffle combined responses within each menu.

The [fitter](../tests/topology_family/t25_response_fit.py) centers observations within each six-way choice. Numeric coordinates use training RMS scaling and clipping at five units. The regression target is negative recipient score plus one quarter of log₂ volume divided by the menu's log₂ span, floored at one. Thus volume breaks score ties without reversing a strict score change. Ridge uses 0.1 times the training sample count with mean kernel diagonal one. For the residual, if \(P\) predicts direct coordinates from the training set and \(K=Z Z_{tr}^T\), the cross-kernel is \((K-PK_{tr})(I-P_{tr})^T\), rescaled before spectral truncation. Rankings break equal fitted values by the original slot.

## Forecast results

After two calls, score hits and joint hits count menus where the selection reaches the best of the six observed outcomes. Concordance compares all outcome-distinct pairs and gives half credit to a tied prediction. The [full table](A25-B25/t25-response-results.tsv) includes one-call results, panel splits and paired wins, ties and losses against the fitted direct rule.

| Rule | Perturbed score / joint hits of 48 | Joint concordance | Early score / joint hits of 10 | Joint concordance |
|---|---:|---:|---:|---:|
| Anchor | 48 / 48 | .485 | 9 / 7 | .577 |
| Random | 48 / 47 | .545 | 9 / 6 | .507 |
| Expose | 47 / 46 | .288 | 10 / 5 | .465 |
| Direct | 48 / 48 | .970 | 10 / 6 | .415 |
| Names | 48 / 48 | .530 | 9 / 7 | .500 |
| Relative | 47 / 46 | .424 | 9 / 5 | .352 |
| Level | 48 / 48 | .879 | 9 / 6 | .380 |
| Current | 48 / 48 | 1.000 | 9 / 6 | .437 |
| Anon | 48 / 48 | 1.000 | 9 / 5 | .366 |
| Combined | 48 / 48 | 1.000 | 9 / 5 | .352 |
| resAll | 48 / 48 | .970 | 10 / 4 | .380 |
| resShuffle | 48 / 48 | .818 | 10 / 4 | .380 |

[Effective support](A25-B25/t25-response-support.tsv) changes the reading. Only two perturbed menus vary in two-call score, both on d2. Six vary in joint outcome, yielding 33 different pairs of 720. Direct gets 32 right. Current, anonymous and combined get 33. Eleven exact direct feature collisions remain, all outcome ties. Richer geometry leaves only one collision but resolves no contradictory labels. On early histories there are 71 differing pairs across nine menus, with just one menu offering a score distinction. The names model chooses the anchor in all ten. The combined residual wins once and loses three times against direct, tying six. No strict pair reverses between horizons in these cohorts. The early histories create new differences at step two, especially in volume. This is weak evidence for learning long-range reversals.

## Prices and information

The [rate comparison](A25-B25/t25-response-rates.tsv) first retains the best achieved score among methods, optionally the largest volume there, then minimizes a nonnegative linear bill over TBR work, profile work and grammar work. Grammar work includes native recipient chart work. Paid runs add the complete six-candidate discovery charge, counting each Fitch join in varying sites, mask scans in 64-bit words and named training matches individually. The full breakdown is in `discovery.tsv`, `endpoints.tsv` and `fit.tsv`. Shared source generation, training, dense model algebra, file handling and independent validation are outside this sensitivity bill. These rates are work proxies. They do not predict elapsed time.

[Rational clipping](../tests/topology_family/t25_response_report.py) retains weak ties and verifies total area one, with raw rates and rates divided by the T24 allowances 8M, 5M and 10M. Equal bills share area. Areas measure sensitivity under that parameterization. At two calls, best score then volume, 11 perturbed groups have a cheapest equal-rate bill requiring parent-profile response features if discovery is free. Charging discovery removes all 11. Five paid positive-area cells in five groups remain invisible at all three pure rates. On early histories no paid positive-area cell requires the higher-order response under the same output requirement. Absolute two-call information charges across 48 menus are 137.2M for direct and 856.7M for combined, including 4.0M named lookups. A cheaper forecast should reuse the available local scans and target a downstream decision with more varied outcomes.

## A count multiplier with a checkable failure case

The [receiver comparison](A25-B25/t25-response-receivers.tsv) is a retrospective mechanism study on the same recorded donors. Denote the sampled six-tree and full twelve-tree receivers by \(S\subseteq F\). Include the same incoming productions in both. All 120 paired minima agree. Within each group, all six branches and both horizons have the same rational multiplier \(N_F/N_S\) for optimal topology count. Thus no best slot or strict ordering changes. The opening multiplier remains correct after every call in nine groups. Group 1 goes from 90 to 81/2. This suggests separating the part of the family that changes from the choices that merely multiply its count.

**A sufficient and necessary local test.** At a mandatory clade \(m\), let \(L_m\) count distinct winning interiors and \(R_m\) count distinct winning exteriors after replacing that clade by a named hole. A winning tree maps injectively to its interior and exterior. Recombination is unconstrained on those two projections exactly when \(L_m R_m=N\), where \(N\) is the number of winning topologies. First check that \(m\) occurs in all \(N\) winners. Counting all occurrences in a set of tied paths without projecting the exteriors would duplicate contexts.

The [implementation](../tests/topology_family/t25_response_scale.py) reroots the Fitch computation toward each cut. The outside at the root consists of the reference. For each oriented production, join its parent exterior to the other child's interior, retaining minimum cost and multiplicity per resulting profile. This is valid for unit unordered parsimony with the literal reference edge. Any interior and exterior with fixed profiles incur the same joining charge. A nonminimal realization of either profile can never participate in a winner. Collect each live profile once per side, summing its multiplicities to compute \(L_m,R_m\). The sum of products across best-scoring profile pairs must match the independent winning-arc visit count. This determines all three cardinalities without enumerating trees.

Every successful cut allows replacing its subtree without changing the outside choices. Mandatory clades nest or are disjoint, so these replacements can be applied successively, from ancestors to descendants. Given the immediate successful cuts \(C(m)\) below \(m\), the number of distinct local choices after contracting their interiors is

\[
B_m = L_m \bigg/ \prod_{c\in C(m)}L_c .
\]

The root has \(L=N\). Exact divisions and \(\prod_m B_m=N\) are checked in every chart. To compare times, use the same cuts in the opening and all twelve post-donor charts for both receivers. The receiver multiplier is then the product of the local ratios \(B_m(F)/B_m(S)\). This is a certificate for the observed charts. A new donor can invalidate a previously mandatory or independent cut.

| Interface criterion across all 26 charts per group | Blocks across 10 groups | Nonunit in at least one chart pair | Unchanged winning arcs among those | Changed ratio |
|---|---:|---:|---:|---:|
| One common fixed Fitch profile, plus root | 1,886 | 49 | 42 | 1 |
| Full product of projected winners, plus root | 2,144 | 52 | 51 | 1 |

The [scale summary](A25-B25/t25-response-scale.tsv) and [factor witnesses](A25-B25/t25-response-factors.tsv) locate the exception. Fixed profiles leave a 152-tip block. The product test narrows this to a **64-tip clade with 11 contracted outlets**. Its opening factor is 40/18, then either 2/2 or 4/4. The other factors contribute 81/2 throughout, so the opening 90 is exactly \((81/2)(40/18)\). This is a case where discovering independence with several admissible profiles is materially more informative than testing for a unique profile.

The next forecast target should be **which mandatory cut will lose independence, or which local ratio will change after a proposed donor**. For unchanged, independently certified blocks carry their factors. Recheck activity, projected counts and interface validity along affected paths before using a cached result. The current measurements use the complete recipient charts and establish no online saving. The single change here is too sparse to train a reliable classifier.

## Reproduction

The [driver](../tests/topology_family/t25_response.sh) reads a results root and a campaign directory. The standard-library check validates the locks and reproduces all compact tables from the archive. Audit additionally replays all 1,200 coefficient histograms, 2,183 local NNI prices, five relabeling tests, both fitted forecast passes, exact tariffs and cut decomposition. Fresh acquisition needs the pinned R21 witnesses, A23 native tool and T25 temporal lineage prefix. A new campaign can reuse an existing `temporal/lineages.tsv` or copy the named archive's prefix. The response output directory must be fresh. Use one or two workers.

```bash
root="$HOME/github/ogi-phylo-results"
campaign="$root/larch3-A25-B25.utnRMJaI"
driver=tests/topology_family/t25_response.sh
"$driver" check "$root" "$campaign"
# Audit and run used Python 3.14.10 and NumPy 2.5.5 with one BLAS thread.
export T25_PYTHON=/path/to/python-with-numpy
"$driver" audit "$root" "$campaign"
T25_WORKERS=2 "$driver" run "$root" "$(mktemp -d)"
```

The archive retains clades, ordered decisions, witness digests, work receipts and exact region vertices. Temporary native output directories are discarded after checking each branch. The historical quick check is byte-strict, including floating-point forecast receipts.
