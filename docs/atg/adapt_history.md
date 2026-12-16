# Does temporal filtering help choose a second contact on Startmat?

**Better probabilities did not lead to better two-partner choices.** The spectral fit reduced one-arrival Brier loss from .06809 for common-root perturbation to .05607. A direct fit reached .05529. Two checks per anchor already gave every attainable saving with either current prices or common-root perturbation. An exploratory test at a tighter budget gives a reason to study spectral selection when seeking combinations that beat both singletons.

[Prediction lock](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/lock.json) · [Prefix forecasts](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/forecasts/predictions.tsv) · [Coverage](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/report/coverage.tsv) · [Full comparisons](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/report/summary.tsv) · [Every transition](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/report/details.tsv)

## Two different savings

At a root partition, offer a missing contact pair if together they can beat both singleton chart scores. Keep both orientations. Let $C_t(S)$ minimize the cost over all roots at time $t$ with contacts $S$ enabled, including the fixed reference edge. The [exact chart](d2_frozen.py) can use any subset of the offered contacts with free internal assignments. A local signal need not survive competition between roots.

For anchor $i$ and candidate partner $j$, the **marginal saving** is $g=C_t(i)-C_t(ij)$. The **strict joint saving** is $e=\min(C_t(i),C_t(j))-C_t(ij)$. A paid choice can improve on holding its anchor simply because the partner is good alone. A positive $e$ requires a further gain from using the pair. Every menu is conditional on one anchor. A two-check score is the better of two separately optimized anchor-partner charts, with one check for a singleton menu. It does not grant a simultaneous three-contact derivation. No sum across these overlapping menus is a tree improvement.

## Shared perturbations over the observed path

The [operator](adapt_history.py) prices both savings under the [previous perturbation rule](response_history.md). Deduct one, two or three units at exactly one root for all decisions. Weight each root and amount uniformly. A column tracks that perturbation across the available prefixes. The four channels are $g$, $e$, the root-local strict gain before global competition and the indicator $g>0$. Match contacts by named partition and slot. Missing history carries an observation mask. An edge installed by a donor is already in both future charts.

For each channel, center over observed perturbations within action and time. Concatenate centered snapshots and the signed changes in original responses between consecutive comparable cells. Normalize the resulting Gram matrix $K=XX^T$ to unit mean diagonal when nonzero. Read out the diagonal, the action of the operator on centered mean marginal and strict savings, and the overlap and squared distance of two offers. The filtered variant uses $K(I+K)^{-1}$ via a Cholesky solve in column space. The snapshot ablation restricts the operator to the final observed snapshot. The matched shuffle permutes roots with identical availability per action, keeping complete trajectories and all channels together. Identical observed profiles use the same permutation.

The [fitter](adapt_history_fit.py) trains on the fourteen transitions of the [earlier A–D panel](response_history.md) with one vote per transition. For each action, regress residuals against perturbation means of $g$, $e$ and their two hit probabilities by standardized ridge with penalty .05. For a pair of trials regress the residual against the mean of the per-perturbation maximum $g$. Clip to the interval between the larger fitted marginal and the sum of marginals. The independence control integrates over two independent perturbations with exactly the same marginals.

The marginal control uses current prices, perturbation means and standard deviations. The direct fit also uses availability, trajectory averages, maxima and changes. Raw and filtered operator readouts augment the direct inputs. The pair fits share the same direct coupling statistics. The shuffle and snapshot comparisons change only the operator. Forecasts are rounded to nine decimal places with uniform ties. The [grader](adapt_history_grade.py) reconstructs all current perturbations and future savings separately with the earlier subset-price scorer.

## Transfer across donor orders

The [new paths](adapt_history_frames.py) start from the historical full graft DAG G or the earlier union H. P, R and S come from the pure, repaired grammar and SPR arms of the archived 59,443 study. B and F are the combined and far-repair literals from the earlier contact studies. The measured orders were E = GPRSBF, K = HSBFP and L = GPRFBS. Each forecast starts after at least one donor. A trial union of H with the 59,913 early grammar witness remained unfinished at [2.2 GiB resident](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/j_limit.log) and was stopped before the prediction lock. It supplies no forecast result.

All eleven one-step forecasts were saved before grading. The same models and choices face eight two-step transfers. These reconstructed orders include shared donors, common prefixes and repeated observations on one alignment. The following totals describe the directional options and menus encountered. They cannot establish transfer across independent datasets.

| Model | One-step Brier ↓ | Marginal MSE ↓ | Strict MSE ↓ | One choice ↑ | Two choices ↑ | Two-step Brier ↓ |
|---|---:|---:|---:|---:|---:|---:|
| Current | .06577 | .09086 | .01798 | 842.52 | 844 | .16544 |
| Common discount | .06809 | .09252 | .02232 | 842.52 | 844 | .15500 |
| Marginal | .05558 | .08295 | .01723 | 842.52 | 844 | .12399 |
| Direct | .05529 | .08165 | .01815 | 838.84 | 839.31 | .12305 |
| Raw | .11833 | .16799 | .01952 | 824.49 | 830.91 | .14807 |
| Spectral | .05607 | .08955 | .01946 | 840.64 | 841.31 | .12480 |
| Matched shuffle | .05566 | .08492 | .01928 | 835.84 | 836.75 | .12357 |
| Snapshot filter | .05683 | .09025 | .01883 | 840.84 | 841.31 | .12631 |

Of 13,790 options, 1,957 had marginal savings and 574 had strict joint savings at the next arrival. Only 428 of 1,153 anchors had any variation between later partner gains. Keeping the same root for both choices reduced forecast MSE for the best of two from .13328 under independent perturbations to .12604 across 138,488 candidate pairs. Both rules reached the same 844 units across menus. Discount followed by direct tie-breaking lifted the one-choice result to 843.69. A second check therefore had very little room to help.

## What an identical prefix cannot predict

On E and L the [forecast files](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/forecasts/predictions.tsv) before the differing arrival are byte-identical. Adding S versus F changed 313 of 992 marginal outcomes and 281 positive-gain indicators. With equal probability on these two futures, any predictor knowing only this prefix incurs mean squared error at least .10005 on gains and Brier loss at least .07082 on hits. For two equally weighted values, the error-minimizing forecast is their midpoint, with unavoidable loss one quarter of their squared difference. These [conditional floors](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/paths/fork.tsv) apply only to this particular fork.

For 8,952 options measurable across two arrivals, the sum of absolute changes in marginal gains was 1,769. There were no sign reversals in those changes. In an exploratory [turnover check](adapt_history_path.py), select the highest quarter of options per step by forecast uncertainty $p(1-p)$ for a positive gain. The [2,240 selected options](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/paths/summary.tsv) captured 1,188 units of movement under temporal filtering, 1,185 by direct summaries, 1,201 by shuffle and 398.06 by perturbation alone. The simple displacement of the fitted marginal from today's gain did even better with the marginal fit at 1,398. These prefixes offer no support for a reversal predictor.

## Where joint-response geometry did help

After grading the primary comparisons, we [restricted checks](adapt_history_quota.py) to the top quarter of anchors per transition, rounded up. For each anchor choose the partner with the largest predicted **strict joint saving**. Select anchors by that predicted value. The following diagnostic sums the strict joint savings of the checked options, averaging over ties. The budget counts options and excludes the cost of constructing the charts.

| Selector | One arrival, 293 checks | Two arrivals, 201 checks |
|---|---:|---:|
| Current | 157.90 | 70.48 |
| Common discounts 1–3 | 162.83 | 79.33 |
| Direct | 162.85 | 78.85 |
| Raw | 166.65 | 85.45 |
| Spectral | 167.49 | 90.29 |
| Matched shuffle | 162.85 | 80.85 |
| Snapshot filter | 167.69 | 90.49 |
| Common discounts 1–24, post hoc | 169.83 | 89.83 |
| Best possible | 172 | 97 |

[Per-step results](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/quota/details.tsv) · [Summaries and tie controls](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/quota/summary.tsv) · [Direct perturbation sweep](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/controls/summary.tsv)

Every advantage over the original perturbation on this measure came from a transition containing donor F. In the two-arrival comparison, K's first forecast contributed 4.8 extra units, E's third and L's first and second forecasts contributed 1.5 each, and K's second contributed 1.66. These observations share most of their inputs. Reaching nearly the same result with the snapshot filter shows how little attribution to temporal filtering itself is warranted. The snapshot ablation still has access to the direct historical summaries.

The [extra direct controls](adapt_history_controls.py) counted supporting roots, measured local gain and tested discounts from one to each of ten upper limits. Counts alone gave 120.44 and 54.26. The largest upper limit, 24, won the one-step comparison and came within half a point on two steps. Selecting that width used these results. It should be frozen or fitted on earlier runs before another transfer test. A natural next experiment is to predict the *distribution of root price changes* from donor provenance and earlier shifts, then use an operator to rank only residual disagreements within those price forecasts.

## Reproduction

Run from the checkout with the companion results repository, NumPy and SciPy installed. The [archive](../../../ogi-phylo-results/atg-adapt.WyorJsxv/history/) includes the reconstructed frames, locked coefficients, forecasts and full grades. The fit, forecast and scoring commands reproduced the same files byte for byte from the saved frames. The unit tests check root shocks against direct enumeration, exact partner coupling, exposure-preserving permutations, filtered readouts against an eigensolve, movement after donor installations and ridge weights.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
D=$(mktemp -d)
python3 -B docs/atg/adapt_history_test.py
python3 -B docs/atg/adapt_history_frames.py "$D/frames"
python3 -B docs/atg/adapt_history_fit.py "$D" --train
python3 -B docs/atg/adapt_history_fit.py "$D"
python3 -B docs/atg/adapt_history_grade.py "$D"
python3 -B docs/atg/adapt_history_path.py "$D"
python3 -B docs/atg/adapt_history_quota.py "$D"
python3 -B docs/atg/adapt_history_controls.py "$D"
~~~
