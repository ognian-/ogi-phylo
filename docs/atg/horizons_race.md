# When does a displaced join return?

**The shape of the next improving derivation was more predictable than the better investment.** On 64 fresh base founders, the directed operator identified the correct continuation for 92.1% of the joins that reappeared under only one short continuation and 87.6% under only one long continuation. The direct controls were already at 91.7% and 87.3%. The directed correction reduced mean absolute error in individual join credit at both lengths. Yet when the operator disagreed with four-step physical lookahead it recovered 14 points and lost 22 at the short horizon. It recovered 6 and lost 30 at the long horizon. Keep this as a diagnostic and leave the default unchanged.

## Information boundary

The [registration](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/plan.json) preceded fresh acquisition. The [historical fit](horizons_race_history.py) uses 240 short pairs from seeds 7719464, 7719465 and 7719466 plus 32 long pairs from 7719466. Each seed and founder has total weight one before a common normalization, divided over horizons and paired recodings and then over its joins. The [opening seal](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/opening.json) pins training, model, input code and features. Both paid cursor probes were available from their own early-stop folders before signing the [vote seal](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/lock.json). The 2,240 decisions and 9,092 intervention-specific join observations were locked before reading the fresh endpoints. The dispatcher could run independently during fitting.

The [physical panel](horizons_panel.md) uses seed 7719467. Its 16 four-state stress examples add four balanced columns to the first 16 base founders. We report the groups separately. Cursor IDs follow the native admission order. Each digit represents a two-job slice. Compare `0100` with `0111` under 56M and `01000000` with `01111111` under 88M. Both start with four jobs. The selector makes a single commitment at this point. [Receipt checks](horizons_race_audit.py) compare local histories, physical witnesses, chart generations, source and witness digests, and cumulative charges across the independent `01` stop and the two continuations. All 320 forced trajectories reached the requested job count. The two budgets yielded exactly the same design for a given input except for its horizon indicator. [Accounting](horizons_race_locality.py) rechecked all 480 receipts against both panel audits. The selected trial pays its own complete prefix exactly once. The additional research trajectories are independently purchased controls.

## The join and its credit

A join is the unordered pair of exact descendant masks of the two children in a rooted binary tree. The identity survives child swaps and may collapse different ancestral genomes. The input reference is attached at the root. The [extractor](horizons_race_events.py) takes the two initial local trees, four measured local job outputs, eight projected updates and three paid chart winners. Each projection takes the first minimum-price strict nearest-neighbor interchange (NNI) in a deterministic traversal or repeats a stalled tree. No projection enters the grammar. We exclude joins of the current shared winner and assign every remaining candidate to one of three classes.

* **Displaced** joins previously present in a paid chart winner.
* **Alternative** joins exposed in a physical cursor history and absent from the chart history.
* **Latent** joins exposed only on the two greedy projections.

Access means appearing in any later strictly improving chart witness. At each strictly improving publication, divide the verified price drop equally among **all** joins entering relative to the preceding published winner. This includes births outside the menu, tracked as a separate remainder. A tied publication changes the baseline for the next birth. A join can be present at a strict drop without receiving credit. Each arm satisfies total saving equals credited mass plus remainder. This is a conservative accounting convention for simultaneous changes. Only the paired intervention measures the realized consequence of continuing one cursor versus the other.

## Directed conditional response

[Geometry](horizons_race_graph.py) retains an occurrence per join per state. It orders the initial cursors together, then the admission winner, first cursor jobs, published chart, second cursor jobs, published chart, and finally both local projections at matching depths. For a join occurrence let the binary vector \(v\) mark sites where bottom-up Fitch pays one. The overlap \(q=v_i^\top v_j\) gives both singleton kernel \(q\) and same-occurrence site-pair kernel \(q(q-1)/2\). Each is scaled by the inverse square roots of one plus the corresponding self overlaps. This avoids allocating all site pairs and preserves their incidence before pooling.

The structural kernel gives 3 for exact identity, 0.5 for equal parent clade and 0.5 for immediate clade nesting, added when applicable. Directed edges weight the sum of all three kernels by \(0.65^{\Delta t-1}\) forward in time. Within a frame only child-to-parent steps are allowed. Normalize edges by the inverse square roots of one plus outgoing and incoming mass. The 51 columns of \(B\) encode birth, persistence and impending departure in each frame, regularized by one plus column counts under a square root. With adjacency \(A\) and averaging query \(Q\) for exact identities the response is

\[
 R=A^\top B+0.6(A^\top)^2B,\qquad
 Z=QR(0.35I+R^\top R)^{-1/2}.
\]

The [estimator](horizons_race_fit.py) orients the two local column blocks relative to the arm under evaluation. Direct features cover measured prices, gap, gains, chart changes, candidate class, mask sizes, trajectory incidence, response range and horizon. Fit regularized access logits, conditional credit given access and a separate whole-arm estimate of the remainder. Directed transport adds one ridge-regularized Newton update to the logits and a ridge update to the conditional amounts. The predicted gain sums predicted access times nonnegative conditional credit over joins, plus nonnegative predicted remainder. Select the higher predicted gain, breaking ties by current physical price then cursor zero.

The reversal control transposes transport while retaining the same seeds and queries. The shuffle control permutes historical residuals within seed, cohort, horizon, arm and class, in blocks of at most 32 sorted by direct access probability. Additional controls remove site pairs, singletons, both, or chart transport, or shrink the full correction to one quarter. `return` regresses total gain residual against chart-clipped greedy gain. `count` counts nominated joins present at the projected endpoint. `gains` uses the historical price-and-gain score.

## Fresh results

Lower price is better. The table summarizes [base totals](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/totals.tsv) with [paired policy comparisons](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/effects.tsv) available for each control.

| Rule | 8 jobs | 16 jobs |
|---|---:|---:|
| Current price | 19,033 | 18,881 |
| Price and gains | 19,041 | 18,904 |
| Greedy four | 19,030 | 18,866 |
| Projected count | 19,124 | 18,929 |
| Whole-arm return | 19,026 | 18,881 |
| Direct conditional | 19,032 | 18,891 |
| Directed | 19,038 | 18,890 |
| Reverse | 19,029 | 18,887 |
| Shuffle | 19,032 | 18,888 |
| Structure only | 19,038 | 18,891 |
| No chart transport | 19,040 | 18,890 |
| Better arm in hindsight | 18,996 | 18,818 |

Removing either site channel individually reproduced both directed price totals. Directed versus greedy on base gave −8 [−34, 16] and −24 [−47, −4] using 5,000 paired founder resamples, seed 7719467. The 20 initial price gaps below two contributed −2 and −8. Larger gaps contributed −6 and −16. Directed switched the direct conditional vote once short and twice long, worth −6 and +1 respectively. On the stress cohort, greedy achieved 5,762 and 5,728 while directed achieved 5,771 and 5,737. Treat all intervals as descriptive given the multiple related comparisons.

Base directed bills were 2.818B and 3.989B with independently retained floor sums 13,817 and 13,816. Greedy bills were 2.813B and 3.996B with floor sums 13,818 and 13,816. The directed bills include the 1.927B common prefix at both horizons, with full 4M planning reserve per subject. An earlier proof beat the selected branch's final proof 8 and 10 times. The stress cohort directed bills were 0.726B and 1.039B with floors 3,822 and 3,836. These synthetic trial sums do not change the benchmark proof register.

[Join retrieval](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/retrieval.tsv) compares positives and negatives only within a founder across its paired interventions. AUC weights those within-founder pairs equally. Top-three recall retrieves fraction of credited mass by taking up to three joins per intervention, averaging uniformly over cutoff ties. Exclusive accuracy uses the same join observed under exactly one arm, with half credit for a tied score. All uncertainty resamples the complete founder.

| Base | Access AUC short / long | Exclusive accuracy | Top-three recall | Credit MAE |
|---|---:|---:|---:|---:|
| Paid cursor presence | .740 / .704 | .812 / .805 | .140 / .136 | — |
| Greedy endpoint presence | .861 / .808 | .871 / .853 | .475 / .400 | — |
| Direct | .926 / .883 | .917 / .873 | .534 / .471 | .0551 / .0730 |
| Directed | .927 / .884 | .921 / .876 | .533 / .473 | .0530 / .0702 |
| Reverse | .928 / .884 | .924 / .876 | .541 / .479 | .0532 / .0708 |
| Shuffle | .923 / .880 | .917 / .867 | .515 / .451 | .0555 / .0731 |

Access events numbered 379 and 540 among 3,568 base join-arm rows at each horizon. The directed credit MAE reductions against direct were .00214 [.00138, .00290] and .00284 [.00213, .00355]. AUC and top-three differences spanned zero. Comparable reverse performance weakens the case for temporal direction itself. The two arms disagreed on access for 303 and 346 joins. The 326 latent rows supplied 68.90 of 159.17 assigned points short and 83.39 of 216.58 long. Stress-cohort latent credit errors instead increased by .0201 and .0178, offsetting improvements in displaced and alternative categories.

## Where the forecast misses

[Paired chronology](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/chronology.tsv) records six strict base reversals. The directed rule changed three choices, covering two of those reversals. On test-045, choosing cursor one swung from a six-point advantage to a five-point loss. Assigned credit difference shifted from +1 to −0.57 and the remainder from +5 to −4.43. Directed still favored one at both lengths. On test-030 it correctly switched from one to zero despite the local greedy preference for zero throughout.

An exploratory [accounting substitution](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/explanation.tsv) separates two forecast errors. The assigned credit differential had mean absolute error 1.12 and 1.15, while the remainder differential had errors 1.96 and 2.46. Giving directed the **true assigned credit** left 26 and 46 points of regret. Giving it the **true remainder** left only five points at each length. These use outcomes to locate the failure and cannot serve as prospective policies.

## Exploratory follow-up on unexplained births

What fraction of the remainder could a slightly wider menu have named in advance? The [birth census](horizons_race_birth.py) enumerates a single rooted NNI around any of the 17 frames, then a single rooted subtree prune and regraft (SPR) around either paid cursor or either greedy endpoint. The nearest category below wins. “Strict” refers to the best carrier's price relative to the tree it starts from. This measures exact join availability in a hypothetical neighborhood. A local exchange may expose a join even if reaching its eventual context requires many further changes. No suffix was used to generate these neighborhoods.

| Unassigned base mass over both forced arms | 8 jobs | 16 jobs |
|---|---:|---:|
| Current chart join returning after a later absence | 14.86 | 26.31 |
| NNI, strict / tied / costly | 16.92 / 14.47 / 45.41 | 24.13 / 37.60 / 85.35 |
| Additional SPR, strict / tied / costly | 50.99 / 10.54 / 23.47 | 104.39 / 22.80 / 64.31 |
| Outside both shells, both child clades exposed | 1.10 | 4.62 |
| Outside both shells, one child clade exposed | 28.96 | 108.14 |
| Outside both shells, neither exposed | 5.10 | 23.76 |
| **Total** | **211.83** | **501.42** |

The [coverage table](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/coverage.tsv) also asks about a single SPR made **on the chosen cursor** at the paid position or greedy endpoint. This overlapping condition covers 149.35 and 308.20, of which 75.74 and 140.57 already have strictly improving carriers. Of the 108.14 long points outside both shells with one exposed child, 72.35 accrue after two more slices. Looking only for joins between two known child clades would miss nearly all the value outside these neighborhoods.

The prospective projections contained a small menu. The broader inventory found roughly 3,790 additional joins per paid cursor at a single SPR step, typically just 12 having a strictly improving carrier. As an exploratory paired ranking, take the best SPR price directly from each paid cursor including the unchanged tree, then break ties by greedy four. Relative to greedy, it disagreed on five base founders, winning once and losing once at each length. Gross gains of 4 and 12 against harm of 1 and 3 left +3 [−3, 12] and +9 [−9, 36]. Stress results were −6 and −4. Projecting greedy first and only then comparing best SPR prices gave −17 and zero on base. These are exploratory policy effects using already verified native trajectories. The simulated move itself never contributes a reported native score.

A [paired support test](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/target.tsv) found a distinction that the single best SPR price discards. Among the 484,630 additional join and cursor combinations reachable by one SPR at the paid position, just 2,042 (0.42%) have a strict carrier. For each birth assigned to the remainder in a forced trajectory, check whether this restricted set named it on the continued cursor, the opposing cursor, both or neither.

| Base horizon | Continued only | Opposing only | Both | Difference of exclusive masses, 95% founder interval |
|---|---:|---:|---:|---:|
| Short | 45.21 | 15.61 | 17.50 | +29.60 [10.83, 50.32] |
| Long | 78.31 | 25.64 | 41.93 | +52.67 [32.21, 75.00] |
| Long after two additional slices only | 32.92 | 8.25 | 21.26 | +24.67 [9.41, 42.86] |

The corresponding exclusive differences on stress inputs were +17.12, +20.59 and +3.05. Only the last interval crossed zero there. These quantities measure how much future attribution a small observable candidate set can target. A purchase policy would need to turn this coverage into a gain on a single chosen branch. The test uses both actual branches and was designed after observing the main outcomes.

A useful next trial would forecast *birth support* for grafts. Record the cut clade, destination clade, signed price, and exterior message before and after the opposing cursor's probe. Preserve strict carriers, sample a measured subset of costly carriers separately, and test on new founders whether future one-child joins become identifiable after spending one more slice. Compare against the same physical prices and frozen reach sets without propagation. The weak reverse contrast offers little reason to increase spectral depth on the current menu.

## Compute and limits

Training data preparation and label reconstruction took 45.04 and 10.53 CPU seconds, and fitting took 3.02 seconds with peak process RSS 270,064 KiB. Per-trajectory costs use 12.5M units per CPU second rounded up. [Timed acquisition](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/cost.tsv) includes reading the model, physical witnesses and ledgers, reconstructing alignments, extracting all features, scoring all ablations and producing the vote. Across 160 queries the two phases used 26.53 and 0.94 CPU seconds. A loaded worker cost 1.770–3.404M per query with peak process RSS 110,108 KiB, within the full 4M charged in every native route. Offline archival, validation and training are separate. A [new interpreter per query](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/cold.tsv) reproduced all eight sampled votes and margins, but CPU including imports and startup cost 27.15–29.87M, peak 131,180 KiB. The reserve therefore assumes an already loaded process.

The exhaustive SPR birth inventory took 6.07–19.52M per founder. This diagnostic is outside the reserve. In [locality](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/locality.tsv), `total` is the matched arm's native receipt with 4M reserved and `inventory_charge` is the separate diagnostic cost. The inherited `scoring` and `admissible` refer to the original sealed operator. Price-only queries have independent costs in [explicit](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/spr.tsv) and [rerooted](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/messages.tsv) logs.

The [rerooted query](horizons_race_fast.py) reuses the downward Fitch message of each subtree and propagates an upward message carrying the fixed reference and all outside tips on each pruned remainder. Joining both with the detached subtree at every target prices a full rooted SPR neighborhood in quadratic tree-size work for fixed alignment length. It matches explicit enumeration on all 320 minima. An [alternating paired timing check](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/race/paired.tsv) compared each of 41,852 placements on the eight cold-sample prefixes. The messages took 0.412 CPU seconds versus 1.585 for explicit placement. Including prefix work the respective ranges were 1.54–1.66M and 2.63–5.14M. Separate full timing sweeps encountered host throttling down to 399 MHz, especially during the message sweep. Only 44/160 message and 103/160 explicit quotes met the reserve there. No unconditional budget feasibility follows from these exploratory timings.

## Reproduction

From the repository root with the archived physical runs available, the following verifies the complete frozen fit, votes, ledger accounting, diagnostics and the eight small synthetic tests. The original measurements are preserved. To time a new interpreter independently run `horizons_race_cold.py` with `--one 0` for the first base case.

~~~bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
H=$(realpath ../ogi-phylo-results/atg-horizons.MyeWrJQf)
python -B docs/atg/horizons_race_test.py -v
python -B docs/atg/horizons_race_history.py "$H" --check
python -B docs/atg/horizons_race_lock.py "$H" train --check
python -B docs/atg/horizons_race_lock.py "$H" lock --check
for step in audit cold grade birth locality spr fast compare target
do
  python -B "docs/atg/horizons_race_${step}.py" "$H" --check
done
sha256sum --quiet -c "$H/race/verified.sha256"
~~~
