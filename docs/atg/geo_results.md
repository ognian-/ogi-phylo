# What changes when local choices share a geometry?

The [E3–E4 follow-up](flow_results.md) now reports the temporal experiments, full registered grid, independent replication and new lower proofs. The results below describe the earlier E0–E2 study.

**Scientific progress.** No new d1–d10 or Startmat tree or global lower record. The [verified intervals](survive_record.md) stand. This initial implementation of [E0–E2](geometry_design.md) builds a reusable offline forecasting experiment, runs matched branches with the existing Larch3 executable and checks two proof mechanisms separately. The deployed optimizer and certifier are unchanged.

**Primary predictive result.** On 60 fresh generated founders the combined model saved 30 terminal points against holding. The direct model saved 48. Relative to direct, combined saved **−18** with a paired 95% interval of **−45 to +2**. It changed 11 choices, won once, lost four times and tied on the other 55 founders. The study does not establish a policy advantage for the combined model.

**Best leads.** Keep per-root pair responses before taking the best root, project conditional price changes onto feasible differences, and retain richer shape tables for proof. Each has a separate test below. A change to the decomposition alone has yet to earn a reliable terminal advantage.

[Shared panels](geo_panel.py) · [Frozen choices](geo_predict.py) · [Native interventions](geo_actions.md) · [All policies](geo_policies.tsv) · [Forecast assessment](geo_grade.py) · [Work and coverage](geo_work.md)

## E0. One prefix, complete counterfactual branches

The [decision panel](../../../ogi-phylo-results/atg-geometry.ymScrxGV/panel/manifest.json) binds 260 disjoint founders to 3,120 actions, including holds. It uses two older cohorts with 140 and 60 founders for training and seed 7719303 with 60 new founders for evaluation. Each menu has three partners with three physical realizations each, an anchor, a cross-root package and hold. The case name alone repeats across cohorts. Use the seed and case together. The [action index](../../../ogi-phylo-results/atg-geometry.ymScrxGV/panel/index.tsv) also records hashes of named observations, reference, prefix and intervention. These are local matching keys. The native evidence verifier checks the actual named basis.

[Capture](geo_panel.py) reconstructs the three price histories, decodes only the four prefix literals and admitted package files in the menu, checks all current physical and pooled quotes, and serializes the data needed by every operator. Feature extraction requires no files from future branches. It runs each component separately, labels every coordinate, checks agreement with the founder roster and records CPU cost. Arrays are rounded to eight decimals to suppress irrelevant differences in floating summation. The saved files and extractor sources are pinned.

The [new native study](geo_actions.md) executed all 720 branches. Within founder every arm faced the same next external donor and four unguided search jobs with matching seeds. The native executions finished before the prediction lock. Their outcomes were withheld from fitting and model selection. We froze [2,040 choices](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/predict/choices.tsv) and [20,460 action forecasts](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/predict/forecast.tsv), reproduced the freeze, then opened the [graded outcomes](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held.tsv). All 2,902 proof attempts passed replay. Every terminal literal matched the verified upper. Lower bounds were constant within each founder across these actions.

The [locked comparison](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/predict/plan.json) concerns job-four regret against the best measured offer including hold. The difference in regrets is exactly the difference in scores on this complete slate. The 200 training founders have only two jobs. We transferred their terminal predictor unchanged to the later jobs. Predictions at arrival and job one use separate signed ridge regressions. All secondary comparisons, including diagnostics added after grading, are exploratory. Each interval uses entire founders as resampling units. The suite does not establish transfer to unrelated biological datasets.

## What was predicted and what was selected?

The direct model uses 36 paid coordinates, including current physical and folded prices, label distances, installation facts and historical contact prices. As in the [previous forecast](survive_predict.md), each sign model separates immediate improvements from flat offers and estimates probabilities and magnitudes of wins and losses. Pick the best predicted gain strictly above half a point, otherwise hold. Break ties in the frozen action order. The combined policy averages expected gains from direct, physical opportunity, shared stars and multivariate sheaf models before choosing. Each of the latter three already includes the direct features. The control ensemble uses volume, raw paths and unfiltered sheaf signals as the three extensions.

The following savings sum checked TOTAL relative to hold on the same founders at each stage. The last column is final regret, where smaller is better. The best observed offer on each founder would save 269 points overall and improve 33 founders. The hold total was 20,090.

| Model | Act | Installation | Arrival | Job 1 | Job 2 | Job 3 | Job 4 | Regret |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Hold | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 269 |
| Immediate price, greedy | 60 | 150 | 118 | 23 | 69 | 83 | 85 | 184 |
| Direct | 39 | 110 | 77 | 26 | 40 | 36 | 48 | 221 |
| Physical opportunity | 40 | 99 | 73 | 78 | 104 | 76 | 88 | 181 |
| Local stars | 36 | 98 | 76 | 36 | 33 | 28 | 40 | 229 |
| Shared stars | 34 | 97 | 78 | 45 | 27 | 17 | 29 | 240 |
| Sheaf | 39 | 101 | 72 | 61 | 78 | 90 | 80 | 189 |
| Control ensemble | 38 | 104 | 74 | 29 | 19 | 13 | 25 | 244 |
| **Combined** | **37** | **100** | **71** | **38** | **19** | **18** | **30** | **239** |
| Combined breaks direct price ties only | 39 | 110 | 77 | 26 | 42 | 38 | 50 | 219 |
| Signed ridge on direct features | 53 | 125 | 94 | 83 | 86 | 96 | 108 | 161 |
| Rank-one residual on all views | 57 | 85 | 65 | 62 | 71 | 94 | 94 | 175 |

Greedy always acts, including 17 all-flat founders. The fitted immediate-only model acted on 43 founders and matched its savings. The strongest observed policy in the table used the direct information with a different estimator. An apparent spectral gain against one direct model can disappear when the regression or abstention rule changes. See [all paired comparisons](../../../ogi-phylo-results/atg-geometry.ymScrxGV/grades/paired.tsv) and [the individual decisions](../../../ogi-phylo-results/atg-geometry.ymScrxGV/grades/decisions.tsv).

**Forecast accuracy and choices diverged.** The combined model lowered mean absolute terminal error from 1.811 to 1.768 across the 660 non-hold offers. Its reversal Brier score rose from 0.231 to 0.233 on 210 immediately improving offers. Among 450 flat offers only one won and one lost. Reporting only the pooled error would obscure most of the actionable variation. The [response tables](../../../ogi-phylo-results/atg-geometry.ymScrxGV/grades/features.tsv) use training quantile boundaries for every coordinate and report held outcomes at every stage, including strict offers and reversals. These curves are descriptive.

**An opening for residual modes.** Of 85 equal-price pairs with different final scores, the rank-one residual ordered 56 correctly, counting half for a tie. Its direct ridge control earned 42 and an indifferent predictor earns 42.5. Only 22 founders contributed, and the paired interval for the rank-one fraction above indifference was −0.057 to +0.317. The rank-one model saved 14 fewer terminal points than its direct control. Its [actual forecasts](../../../ogi-phylo-results/atg-geometry.ymScrxGV/grades/forecast.tsv) had appreciable error on flat actions. These [ordering diagnostics](../../../ogi-phylo-results/atg-geometry.ymScrxGV/diagnostics/ordering.tsv) motivate testing a residual inside a direct price class on a new cohort.

## E1. Conditional opportunity

The [physical hull](geo_hull.md) uses exact stored parent keys and free Sankoff costs. Compare volume, Gaussian support loss, common parent-state probes, Euclidean switch radii and possible future arrivals. The arrival experiment crosses both roots with current templates, missing one- and two-slot bundles, and retained or newly optimized root labels. This prior uses the structure of the generator. The realized future donor is excluded.

* **Forecasting the next arrival.** Adding just the five hypothetical arrival summaries lowered error from 0.370 to 0.318. The paired reduction was 0.051 [0.023, 0.081]. Against the fitted immediate-only baseline the reduction was 0.005 [−0.022, 0.034]. Simply carrying the current chart gain forward achieved 0.238, slightly better than the raw scenario mean of 0.246. The [horizon comparisons](../../../ogi-phylo-results/atg-geometry.ymScrxGV/diagnostics/errors.tsv) show how quickly the association changed after search.
* **Selecting an intervention.** Adding those summaries to the complete preceding hull features changed nine decisions, winning three and losing three. The 36 extra points over the margin model have an interval of −16 to +110. The full opportunity model saved 88 versus greedy's 85.
* **Recognizing a stable price.** On historical measurements, projecting a perturbation onto the affine span of feasible tuple differences identified 1,348 stable comparisons, up from 217 with the ambient Euclidean radius. The projected ordinary-gap control identified 1,039. This post-lock check applies to a fixed root and menu. New rights can change the feasible span. It suggests a way to screen repricing and grants no proof of a global tree optimum.

## E2. What agreement added

[Shared stars](geo_stars.md) force different incident neighborhoods to agree on the same signed edge. The exact local filter and its scalar approximation chose the same action on every founder. Adding the full shared solve above the independent calculations and their first consistency correction changed five choices, including three losses totaling 11 points and two ties. This comparison separates the full solve from signals already obtainable by low-order paths.

[Multivariate sheaves](geo_sheaf.md) carry singleton values and a coordinate for every measured partner across three stages. Heat propagation saved 83 points against holding, versus 58 for scalar propagation. A shuffled restriction control saved 81. Matching real temporal partners had little demonstrated incremental effect over this control. The historical cohort used a common incidence structure. A useful next test would vary both eligibility and how long partner identities survive.

[Historical Startmat transfer](geo_natural.md) supplied the most actionable signal. Keep one bit per root where a pair strictly beats both singletons. Among 663 eligible FH pairs, the first 17 by population count recovered all ten that a newly available third contact could complete after adding B. The source pair was globally flat in each case. The test uses an overlap mask and the criterion was developed after inspecting this donor series. It re-identifies old opportunities. It establishes no new Startmat score.

## Arithmetic and proof controls

* [Overlapping shapes](geo_shape.md) ran on 200 small synthetic proof instances. Two four-tip panels with a common triple beat the prior native and G4 maximum in 15 cases. Separately optimized four-tip panels already beat that maximum in 13. Requiring agreement gave one extra unit on four cases, two of which beat the prior maximum. All 400 finite message certificates were replayed. The pricing step enumerated full foreground trees.
* [Prime powers](geo_residue.md) raised the rational residual charge in 11 of 26 fixed historical packings. They raised zero rounded lower bounds. Signed integer witnesses establish a ceiling on what **any modulus** can earn for each of those same relaxations. The strongest d4 packing reaches exactly 11,004 at that ceiling. Changing the underlying inequalities or prices is necessary to improve it through this approach.

## Computational cost

The [paid checkpoint study](geo_work.md) finds a mean combined saving of −21.4 points against direct over common search-work ceilings. The apparent +39.7 over total native work depends on a single founder with equal scores at all five checkpoints and a more expensive verification path. The offline models and feature extraction were outside these meters. Across all 260 panels the recorded feature calls consumed 0.16 CPU seconds for direct, 4.43 for hulls, 9.16 for stars and 1.93 for sheaves, excluding decoding, fitting, execution and validation. These are offline measurements on small generated grammars. No execution default changes.

## Reproduction and extension

The [archive](../../../ogi-phylo-results/atg-geometry.ymScrxGV/) holds the prefix, proposal, result and replay files. From the checkout use Python with NumPy and SciPy, the sibling archives and one BLAS thread. Check the existing evidence as follows.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-geometry.ymScrxGV
for step in build direct hull stars sheaf
do
    python3 -B docs/atg/geo_panel.py "$Q" "$step" --verify
done
python3 -B docs/atg/geo_predict.py "$Q" --verify
python3 -B docs/atg/geo_actions_grade.py "$Q/fresh" --cpus 5,6,7,8,9,10 --check
python3 -B docs/atg/geo_grade.py "$Q" --verify
python3 -B docs/atg/geo_diagnostics.py "$Q" --verify
python3 -B docs/atg/geo_work.py "$Q" check
~~~

For a new run create a sibling directory under the same archive parent and follow [native capture](geo_actions.md) into its fresh subdirectory. Prepare the [work plan](geo_work.py) first. Use the same command order above, dropping the verification flags on initial creation and using the action grader's grade mode after prediction. Use the work grader's grade mode last. The two training archives and the fresh seed are explicit in the driver. To test a different fresh seed, change both the generator and panel identifier and check disjointness. A repeat on the current seed is a reproducibility check. The [small integration tests](geo_panel_test.py) check source pins, malformed menus, order invariance, a missing suffix file, tie policy, missing labels and founder resampling.

The remaining registered sweep and E3 causal and persistence experiments are open. First test the per-root supporting sets through changes of donor, record how they move between losing and winning roots, and ask which pairs newly admit an actual coherent completion. That experiment could explain why ranking globally flat contacts by current scalar price misses a useful choice.
