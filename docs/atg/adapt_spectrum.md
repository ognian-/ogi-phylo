# Spectral forecasts of trajectories and complementary branches

What can a decomposition predict once the same arrival has already been
propagated through every action? On the fresh mixed panel the spectral
filters failed to improve any primary endpoint. Preserving the identity of
the selected topology through the forecast looks more promising for
estimating error, although it did not yet improve the chosen pair.

## Design

[The lock](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/freeze.json)
was pinned by both native launch records before observing their results.
We trained on the previous 120 pure menus and their 32 matched mixed
continuations. All 96 new founders (seed 7719309) had distinct identifiers,
observations and prefix keys across both panels. Each offered eleven
interventions plus hold. All received four pure jobs and the first 48 also
received a longer mixed continuation, with the same four initial jobs. This
changes both horizon and producer. We cannot separate their effects here.

For each prefix, the proxy maps each of 50 common weighted donors and twelve
actions to a topology word and a five-entry price path from arrival through
four pure jobs. Actual donor bytes are hidden until grading. Gain is the
terminal price of hold less that of the action. The **law** uses weighted
gain, chance of strictly positive gain and the expected maximum gain of
two distinct actions under the same donor. One branch maximizes forecast
gain or holds if none is positive. Two branches maximize the pair forecast
with stable ties. This is a fixed, simultaneous purchase. A second member
can tie the first in every scenario. We charge both even then.

* **Direct** adds ridge corrections from action means and spreads at each
  step, tails, prefix features, pair maxima, disagreement, order probabilities
  and absolute separation. Mixed gain correction learns mixed minus pure
  gain. Pure correction learns observed minus expected pure gain. Chance
  and pair corrections have separate targets, with pair value bounded below
  by the larger predicted gain. Standardization uses historical founders.
* **Raw** also reads five action Gram matrices. They capture same-word
  probability, centered price paths, centered changes, covariance of
  terminal gains and covariance of strict wins. Each has unit mean diagonal
  when nonzero. Readouts are diagonal, hold entry, transfer of the centered
  gain forecast, pair entry and squared distance.
* **Spectral** adds those readouts after applying the eigenvalue filter
  λ/(1+λ) and the top-two positive eigenspace projector including tied modes.
  **Shuffle** replaces only the filtered block with an equal-size control.
  It permutes entire paths and words within equal donor mass by action,
  keeping identical columns aligned. This preserves each marginal law.
* **Word** variants first regress mixed corrections on differences of
  distinct realized topology words within each historical founder. They
  integrate the corrected response over common donors before predicting
  wins and pair values. Raw and filtered word features capture co-occurrence
  under the same action and the same donor. The filter here is λ/(1+λ).
  These secondary forecasts preserve equal responses to identical words.

## Held-out mixed results

[Complete forecast and work metrics](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/producer/summary.tsv)
cover 48 founders. All losses and terminal sums are lower-is-better. The
hold total was 15,705 and taking the best verified branch of all twelve
gave 15,575. Residual MSE measures the change in gain after the first four
jobs. The Brier loss measures strict improvement over hold after eight jobs.
These two metrics average eleven interventions per founder.

| Forecast | Residual MSE | Brier | Pair gain MSE | Single sum | Pair sum | Pair work, millions |
|---|---:|---:|---:|---:|---:|---:|
| Law | 4.955 | .04167 | 5.982 | 15,601 | 15,580 | 725.92 |
| Direct | 5.207 | .04630 | 8.045 | 15,597 | 15,584 | 746.24 |
| Raw | 5.415 | .04642 | 8.300 | 15,597 | 15,583 | 746.33 |
| Spectral | 5.637 | .04740 | 8.469 | 15,601 | 15,583 | 741.24 |
| Shuffle | 5.493 | .04796 | 8.380 | 15,601 | 15,583 | 743.03 |
| Word direct | 4.298 | .03955 | 4.726 | 15,604 | 15,584 | 723.03 |
| Word raw | 4.999 | .03989 | 6.565 | 15,609 | 15,583 | 727.99 |
| Word spectral | 4.857 | .04192 | 6.291 | 15,607 | 15,583 | 726.80 |
| Word shuffle | 4.948 | .04215 | 6.539 | 15,607 | 15,583 | 727.58 |

The [three prespecified contrasts](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/producer/paired.tsv)
use 5,000 paired whole-founder bootstrap resamples with seed 813327.
Raw loss minus spectral loss, with 98⅓% intervals to adjust for three tests,
was −0.221 [−0.690, 0.095] for mixed residual MSE, −0.00099
[−0.00355, 0.00121] for Brier and zero [0, 0] for pair sum. An empirical
tie on every founder cannot exclude differences on new founders.
The exploratory word-direct improvement of 0.656 in residual MSE versus
the law had a wide interval [−1.121, 3.372]. It changed five purchased pairs,
winning once and losing once. Branch work includes native proof and replay.
These comparisons exclude fitting and forecasting cost. No speed or
global lower-bound improvement follows from this panel.

## What carries forward

Of 528 interventions, 89 changed gain during the longer continuation but
only 11 changed strict-win status. All 1,836 pairs that had identical
forecast word columns agreed on terminal score, yet differed in work.
The action-level regression split 1,830 such ties. After revealing the
donor, 2,384 pairs shared the actual arrival topology and all agreed at
termination. Conditional word-direct MSE fell to 3.829 versus 6.280 for
the uncorrected path, but its single-choice regret was 22 versus 12.
[This audit](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/context/profiles.tsv)
conditions on information unavailable at selection.

A better target for a subsequent experiment is the decision boundary
between genuinely distinct topology trajectories. Estimate the chance of
an ordering reversal there, and retain separate branch-specific prices for
work and proof. Include richer grammar histories where equal topology can
lead to different future rights. Here only the selected pure witness is
propagated by the proxy. The small number of observed switches and the
restricted synthetic grammar limit what we can infer.

## Witness audit

One founder, test-031, had seven unexpected words at realized donor 12.
A chart frontier slot first held word 65 at baseline 315. Word 69 later
replaced it at 313 with the same minimizing root masks. It retained that
slot and won a total-price tie at 344 ahead of word 5. Tuple ordering in
the original proxy instead chose 5. This changed downstream scores and
can make an observed response have zero mass under the forecast.
See the in-place replacement in [the native chart](../../src/dag_fitch_chart.cpp)
and the experimental [profile-order proxy](adapt_spectrum_ties.py).
All frozen analyses retain the original responses and all founders.

The experimental correction changed 21 of 57,600 proposed words, all for
test-031. At the observed donor exactly the seven affected branches
changed. The other 14 changes are unobserved counterfactuals. The
[retrospective audit](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/ties/report.json)
matched all 1,152 actual pure arrival witness topologies and all 5,760
stage prices with the revised rule. This check is
limited to the two-root, eight-slot benchmark. A production predictor
should carry the native chart's retained profile identity.

## Matched pure comparison

The [same 48 founders](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/matched.tsv)
permit a comparison with the shorter pure endpoint. The table gives
**terminal regret** summed across founders, relative to buying all twelve
branches under that regime. The corresponding optima were 15,917 and
15,575. A value of zero means that the forecast pair always contained a
menu winner. Each learned model uses coefficients trained for its regime.

| Model | Pure single | Mixed single | Pure pair | Mixed pair | Pure Brier | Mixed Brier |
|---|---:|---:|---:|---:|---:|---:|
| Law | 20 | 26 | 0 | 5 | .02756 | .04167 |
| Direct | 20 | 22 | 10 | 9 | .02651 | .04630 |
| Raw | 18 | 22 | 10 | 8 | .02649 | .04642 |
| Spectral | 18 | 26 | 10 | 8 | .02660 | .04740 |
| Shuffle | 18 | 26 | 10 | 8 | .02677 | .04796 |

On [all 96 pure founders](../../../ogi-phylo-results/atg-adapt.WyorJsxv/spectrum/oracle/summary.tsv)
hold cost 31,998 and best available cost 31,641. With four jobs the
mixed-minus-pure correction target is identically zero, so the table
uses gain prediction MSE directly.

| Model | Gain MSE | Brier | Single sum | Pair sum | Pair work, millions |
|---|---:|---:|---:|---:|---:|
| Law | 6.577 | .03527 | 31,690 | 31,651 | 1,380.87 |
| Direct | 6.646 | .03572 | 31,696 | 31,651 | 1,392.02 |
| Raw | 6.704 | .03600 | 31,694 | 31,662 | 1,397.82 |
| Spectral | 6.703 | .03631 | 31,689 | 31,662 | 1,401.83 |
| Shuffle | 6.745 | .03623 | 31,689 | 31,662 | 1,394.38 |

Spectral improved one founder's single choice by five points versus raw,
with 95 ties. The matched shuffle attained the same total. All 3,313
equal-word column pairs agreed on terminal score and differed in work.
The 576 matched branches passed alignment on prefix, action price, arrival
identity and price, and scores after two and four pure jobs.

## Reproduction

Run in the repository root with the archived evidence in the adjacent
results checkout. Verification regenerates the prospective forecasts,
checks native receipts and launch pins, then recomputes all endpoints.
The recorded launch pins include absolute paths.

```sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-adapt.WyorJsxv
python3 -B -m unittest discover -s docs/atg -p 'adapt_spectrum_test.py'
for name in adapt_spectrum_menu adapt_spectrum adapt_spectrum_grade \
            adapt_spectrum_context adapt_spectrum_match adapt_spectrum_tiecheck
do
    python3 -B "docs/atg/$name.py" "$Q" --verify || exit 1
done
```
