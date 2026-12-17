# Predicting access after a tied winner

The most accurate forecast for two actual producer jobs was **no change in access**. One of 64 paired founders gained more recombinations with broader rights. Neither grammar improved on the best incoming literal on any of the 64. A second, deliberately different set of candidate trees exposed more changes in access. It still produced identical admission optima across the two arms. The structural test was useful for avoiding repeat pricing even when there was no score effect to learn.

## What was held fixed

The [primary design](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/plan.json) trains on 45 of 64 seed-7719321 founders whose sparse and shared openings published byte-identical winning witnesses. Label debt could differ on that older panel. Fresh seed 7719322 holds the two donor topologies, total label debt, winning score and ordered winning tree fixed while varying shared internal labels. There were 64 matched founders, 63 also matched byte for byte. Test-055 differs only in serialization. The [fresh predictions](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/predictions.tsv) and [input hashes](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/lock.json) were sealed before continuing the two branches. The controlled comparison includes all 64 with a byte-identical sensitivity panel. Restoring a grammar can change the published tie representative. Test-044 alone changed ordered incumbent on the first restore, in both arms. All 64 restored pairs had byte-identical witnesses. The forecasts retain the pre-restore witness. The same grammar may therefore face a slightly different next producer.

The probes in [preserve_signal.py](preserve_signal.py) take the best four improving rooted NNIs by gain, breaking ties by the named split mask. Each is evaluated as a physically labeled tree and then extended by its best improving NNI if one exists. Probes cost no native search jobs. They are proxies for the paid path producer. The predictor receives initial rights, exact witness overlap and the number of new complete derivations for each probe and reply. It sees neither the native continuation nor a fresh target label.

For each probe, the vector of literal gain, first and reply mixed counts, matching edges and two nonzero indicators forms one row of X. The first four features are log-transformed with a unit offset. Normalize X Xᵀ by the inverse square roots of its row sums floored at one, obtaining S. With v the log-one-plus mixed count per probe and w proportional to positive gain, the access heuristic is wᵀv. The filtered variant uses wᵀ(I − S/2)⁻¹v. The [shared models](memory_shared.py) fit founder-centered responses to centered log features. The direct fit uses ridge. The spectral fit uses normalized signed incidence and quadratic probes, residual fits this lift to direct errors and shuffle permutes those errors within founder.

The primary target is the broad minus thin difference in log(1 + total number of new mixed derivations). Secondary targets are extra chart gain beyond literal, score saved from the common opening, and actual producer work. These are differences within a founder, never absolute score estimates. For scalar controls the error table fits one historical slope through zero, an analysis choice after freezing the primary models. Higher predicted access is not assigned positive score utility by assumption.

## Pricing the new part only

Let A be the already priced grammar and B the incoming tree. On their physical union give each edge bit 1 if it is absent from A and bit 2 if it is absent from B. Every slot sums alternatives and every required set of children combines their masks with OR. A leaf has mask zero. A complete derivation has mask 3 exactly when neither old language contains it.

[The new incremental evaluator](preserve_signal_delta.py) first computes integer counts per mask. It then requests only mask 3 at the root. At every vertex it constructs the sets of masks reachable from suffixes of its required slots. A partial selection is expanded only if some remaining suffix can complete the requested mask. Conditional parsimony messages are computed for those selected subtrees with one coherent derivation across all patterns. The reference is fixed at the universal ancestor. Previously known root classes never need another price. Required fragments of old paths can still enter the new messages.

For these biallelic panels the new optimum is the minimum of the old exact optimum, the incoming free-state tree price and the mixed scores. This relies on preservation of the old rights and exact prior prices. The implementation is bounded to 65,536 new complete derivations per event. The number of count states is fixed but pricing can still be exponential in the new paths. Coverage below measures complete root prices avoided. It is not a native runtime speedup.

[The publication audit](preserve_signal_real.py) reconstructs each successive physical union, checks every settled optimum and matches the entire final edge set. Incoming producers were new single derivations. The path increment beyond the literal arrivals therefore equals the mixed count. Figures count root occurrences at each event, so a path available across two events can be skipped twice.

| Sample | Actual offers | Complete root occurrences | Skipped | Priced mixed | Mixed beating cached minimum |
|---|---:|---:|---:|---:|---:|
| [Prior matched](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/old-coverage.tsv) | 180 | 28,585 | 28,230 | 355 | 2 |
| [Fresh matched](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/fresh-coverage.tsv) | 256 | 4,857 | 4,797 | 60 | 0 |

Historically one founder provided all nonzero between-arm contrasts. On test-030 the second publication cost 259. Sparse had 15 new paths and stayed at 259. Full sharing had 328 and two of them cost 258. On the fresh panel test-004 alone changed access. Its thin and broad branches created 12 and 36 new paths across two offers. Both settled at 304 then 299. In all, thin created 18 paths and broad 42. Each produced six new ties with the cached minimum. Every founder tied on two-job score savings and producer work.

## What persisted through eight jobs

The [checkpoint audit](preserve_signal_identity.py) compares both arms after opening, at each restart and after each job pair. Each snapshot retains the exact physical rights. It also computes a second representation of each derivation as the set of its internal clades with named tips. These clades determine the rooted topology after ignoring sibling order and internal labels. Each side sums over its 64 founders. The common column counts the physical paths realizable in both arms, using absence mask zero.

| Jobs complete | Thin physical | Broad physical | Common | Thin named | Broad named |
|---:|---:|---:|---:|---:|---:|
| 0 | 408 | 1,780 | 111 | 408 | 1,780 |
| 2 | 554 | 1,950 | 257 | 542 | 1,920 |
| 4 | 663 | 2,064 | 366 | 647 | 2,028 |
| 6 | 716 | 2,117 | 419 | 700 | 2,081 |
| 8 | 721 | 2,122 | 424 | 705 | 2,086 |

Every thin topology remained available in broad. Nevertheless each founder had exclusive physical derivations on both sides. Thin retained 297 such paths in aggregate. Neither arm acquired a new exclusive edge. Combining shared extensions with preexisting rights still produced more paths on the broad side. On [jobs three and four](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/follow4-actual.tsv) test-004 alone differed again, with three mixed paths against eight. No founder differed in new mixed counts on [jobs five through eight](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/follow8-actual.tsv).

[All 512 paired checkpoints](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/identity8.tsv) agreed within each pair on score, ordered winning tree, canonical topology and physical winning edge set. At job eight only 60 of 64 agreed byte for byte. Within each arm, an equal-price restart changed the ordered incumbent on 1, 64 and 48 founders after opening, job two and job four, respectively. All changes after the first restore were child-order changes. Forty-eight founders experienced a change at least twice. This is relevant to producers with traversal-order tie breaking. These restarted branches provide a paired control and do not establish equivalence to continuous search.

## Reusing topology prices

The [exploratory quotient](preserve_signal_quotient.py) goes further when internal states are freely optimized. Reconstruct the set of named rooted topologies in the physical union. Subtract the union of the two prior topology sets. Each remaining topology needs at most one price regardless of how many distinct labelings can generate it. For the same fixed reference and site weights, one can further identify isomorphic trees after replacing each leaf name with its full observed sequence. A child permutation or identical-tip exchange preserves every conditional score by induction up the tree. Physical rights must still be retained for later combinations.

| Producer stream | Events | Root occurrences | Mixed physical | New named | New sequence classes | Chart gain |
|---|---:|---:|---:|---:|---:|---:|
| [Prior jobs 1–2](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/quotient-old.tsv) | 180 | 28,585 | 355 | 15 | 15 | 1 |
| Fresh jobs 1–2 | 256 | 4,857 | 60 | 18 | 18 | 0 |
| Fresh jobs 3–4 | 180 | 3,999 | 43 | 33 | 33 | 0 |
| Fresh jobs 5–6 | 72 | 1,738 | 34 | 34 | 34 | 0 |
| Fresh jobs 7–8 | 4 | 66 | 6 | 6 | 6 | 0 |
| [Fresh total](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/quotient-fresh.tsv) | 512 | 10,660 | 143 | 91 | 91 | 0 |

All native settlements were recovered. On prior test-030 the thin side's 15 mixed paths contributed zero new topologies. The broad side's 328 contributed three, one of which captured the gain. On fresh test-004 across four jobs the thin side contributed zero new topologies and broad contributed nine, with no gain. Identical-tip exchange gave no further saving. These counts describe root prices. The quotient enumerates topology sets on mixed events and may spend more time on comparisons than it saves. A practical next test would cache canonical subtree identifiers on high-multiplicity events and compare total work against mask-only pricing.

## Frozen errors

Values below are paired root mean squared errors in log access. [Native errors](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/errors.tsv) include 64 founders. [Challenge errors](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/stress-errors.tsv) include the 34 with additional eligible moves. The model rows use the same primary historical fit in both columns. The scalar controls re-estimate their slope on the corresponding historical domain.

| Predictor | Actual two jobs | Held NNI challenge |
|---|---:|---:|
| Zero difference | **0.130746** | 1.140 |
| Total probe edge overlap | 0.130760 | 1.025 |
| Initial path count | 0.134 | 0.919 |
| Sum of probe counts | 0.159 | 0.890 |
| Gain-weighted access | 0.157 | 0.8061 |
| Filtered access | 0.155 | **0.8055** |
| Direct | 0.391 | 0.999 |
| Normalized | 0.356 | 0.990 |
| Spectral | 0.297 | 1.023 |
| Residual | 0.382 | 1.000 |
| Shuffled residual | 0.467 | 0.961 |

On the 63 byte-matched founders the native errors for zero, spectral and residual were 0.132, 0.288 and 0.362. The learned models all identified the direction of the one nonzero contrast and all predicted a difference on every actual tie in the full cohort. The edge-overlap control essentially tied zero by abstaining on the positive case. The score-saving difference was identically zero, with errors 0.123 for direct, 0.089 for spectral and 0.120 for residual. Training offered only one positive example, so these results cannot distinguish stable generalization from an accidental match to one case. The primary forecast pass took 7.20 CPU seconds after 4.89 for historical feature extraction. The independent replay of fresh publication prices took 11.02 CPU seconds. Native acquisition, proof and replay costs are accounted for separately by the rights experiment.

## Additional interventions

The [secondary plan](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/stress-plan.json) was recorded before fresh continuation. Strict NNI moves five through eight were kept separate from the first-move probes. They are alternatives from the same starting tree. Their changed topology can coincide with a reply elsewhere in a larger search. The [stress model](preserve_signal_stress.py) also fitted separate historical challenge models on 22 eligible founders and [locked them](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/stress-lock.json) before generating held challenge labels.

* Across [90 held matched alternatives](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/stress-test.tsv) on 34 founders the algorithm priced 331 mixed roots and skipped 2,824. Broad produced 231 new paths against 100 for thin. Aggregate access rose on 14 founders, tied on 19 and fell on one. On test-044 rank six, broad produced 35 new paths against 57 for thin despite having 101 total after admission versus 91. A change to the physical labels alters which further contacts are possible.
* Both arms gained two points over the incoming literals in total and had identical admission optima on every challenge. The only gains were on test-044 at ranks five and six, each 280 to 279. Historical native-trained direct and residual models both ordered all 15 nonzero access contrasts correctly, yet predicted differences on all 19 ties. The challenge-trained spectral model had error 0.867 versus direct 0.917 and residual 0.937. The unfiltered and filtered access controls differed by only 0.0006. These data offer little reason to pay for a fitted correction.
* [Sixteen native runs](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/paid.tsv) on the eight founders with largest observed gain or access contrasts confirmed the candidate bytes, exact prices, physical edge unions and path counts. The eight donor literals summed to 2,500. Both charts reached 2,499 with the same winning witness bytes within each pair, then 2,367 after two more jobs. Native work was 210,911,187 for thin and 208,967,998 for broad. The 32 proof records were checked by external replay. These cases were selected for mechanism checks after observing challenge exposure.

The practical use is selective repricing. Preserve both the old optimum and physical identities. Skip old root classes, then test reachable mixed alternatives. An increase in path count alone is weak evidence for spending extra search work.

## Reproduction

Use the archived panel, frozen rights openings, eight-job continuations and sibling bundles release. All paths below start at the repository root. Check mode validates existing receipts, pins and analytical tables. The scripts do not change production code.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
T=$(realpath ../ogi-phylo-results/atg-preserve.NpNf9xFy)
"$P" -B docs/atg/preserve_signal_test.py
"$P" -B docs/atg/preserve_signal.py "$T" --train --check
"$P" -B docs/atg/preserve_signal.py "$T" --check
"$P" -B docs/atg/preserve_signal_real.py "$T" --train --check
"$P" -B docs/atg/preserve_signal_real.py "$T" --check
"$P" -B docs/atg/preserve_signal_follow.py "$T" --horizon 4 --check
"$P" -B docs/atg/preserve_signal_follow.py "$T" --horizon 8 --check
"$P" -B docs/atg/preserve_signal_identity.py "$T" --check
"$P" -B docs/atg/preserve_signal_quotient.py "$T" --check
"$P" -B docs/atg/preserve_signal_stress.py "$T" --check
"$P" -B docs/atg/preserve_signal_pay.py "$T" --check
"$P" -B docs/atg/preserve_signal_grade.py "$T" --check
"$P" -B docs/atg/preserve_signal_grade.py "$T" --stress --check
~~~
