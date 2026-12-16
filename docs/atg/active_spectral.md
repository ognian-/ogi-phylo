# Which paid projections are worth changing?

*16 December 2026 · [Prior findings](memory_results.md) · [Design](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/freeze.json) · [Zero-offer amendment](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/amendment.json) · [Results](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/grade/summary.tsv)*

**The strongest d10 forecast combined the signed response with delayed payment and targeted exploration.** At a fixed number of replacement checks, the direct model beat both the spectral model and the largest-current-deficit rule on all three paired d10 streams. Charging for the adverse LP reversed the comparison with the cheap rules. Use current prices or parent mass when the solver budget is tight. The useful unresolved question is how much of the delayed signal a cheaper adverse probe could preserve.

## Candidate actions and labels

[Candidate generation](active_spectral.py) · [Paired interventions](active_spectral_train.py) · [Controller](active_spectral_run.py) · [Shared estimator](memory_shared.py)

A paid core here comes from deleting one named site from a positive-mass all-terminal projection. Enumerate the resulting cores, assign duplicates to the highest-mass parent and sample 288 without replacement. Try every informative nucleotide pattern at its currently cheapest named occurrence. A candidate must replace the missing site with a different name outside the core. Count the resulting distinct terminal words including the reference, deduct one and the sum of single-site floors, then subtract the current LP prices. Retain the best positive replacement per core and a random positive alternative when available. Collapse identical named supports and recount each integer debit directly. The price floor for proposals is \(10^{-6}\).

This uses exact cheap debit computation throughout. The forecast decides **which exchanges to retain for the costly refit**. It sees every candidate's price. The rule control ranks that price alone. Every comparison pays for the same number of core scans regardless of how many positive swaps they yield.

To observe the effect of a swap, choose 24 probes stratified by current price rank. For each probe independently, add **only its row** to a clone of the old bank, reoptimize and restore the old basis. Separately, add the 48 highest-priced non-probes as a common background. Repeat each isolated intervention on the resulting bank. This gives immediate LP gain, the extra gain with those other 48 rows already present, and payment after that second refit. Both arms of a comparison see exactly the same background. The background advances the training trajectory. The isolated probes do not. This measures a conditional delayed effect with a fixed suffix. It leaves out future changes caused by steering a different solver path.

We obtained 312 training pairs on four historical banks. Each held case used **216** pairs, excluding every training observation from its own dataset. Historical d6 and d10 use the smaller merged banks from [the parity trials](memory_parity.md). d2 and d8 use earlier [native growth banks](memory_growth.md). There are four training rounds per case except d8. Its first refit left only one candidate in the next sampled menu, so d8 supplies one round. This was fixed before test generation. We retained the failed training pilot. The live d6 and d10 tests start from native stage 4 (851.143165, verified 852) and stage 2 (605.133677, verified 606) respectively, before native exchanges. Their **registered global bounds already stood at 853 and 610**. These experiments test recovery and policy choices. They make no new record claim.

### Signed adverse responses and controls

For each candidate the 13 direct features include the current and width-normalized deficits, parent mass, their product, support width and debit, new splits, number of eligible replacements, retained classes, and the two sites' prices and floors. For the richer models average the normals of the 16 strongest current deficits and maximize their activity over the full, compatible current bank. Allow 0.02 above its optimal LP cost for this **predictor**. Collect signed responses to this adverse assignment and to earlier regular and adverse points on the same trajectory. The extra 11 features include the new adverse margin, its change, sign and mass interaction, historical mean, extremes, positive and tight frequencies, absolute variation and transitions into violation. This historical feature calculation only needs named site prices. The adverse LP itself retains all auxiliary coordinates.

The three observed training outputs are scaled separately per round. Values at most \(10^{-7}\) become zero. Larger values \(v\) become \(v/(v+m)\), with \(m\) the positive median. Forecast utility uses weights 0.20 for current gain, 0.65 for delayed gain and 0.15 for delayed payment. These are exploratory choices fixed ahead of test trajectories. They give a ranking, with no calibration to units of parsimony.

* **Direct** uses ridge on all 24 features. **Immediate** uses only its current-gain prediction. **No face** uses the three-output target on the original 13 features. **Normalized** normalizes incidence in positive, negative and zero channels. **Spectral** adds signed quadratic probes and ridge-filters the feature spectrum. **Residual** applies that filter to direct-model errors. **Shuffle** first permutes those errors within historical rounds.
* **Rule**, **paid** and **adverse** rank respectively by current deficit, deficit times parent mass, and the signed adverse response. Random uses a permutation.
* Up to 48 distinct rows enter each refit. The last six slots favor incoming named sites least often admitted so far, breaking ties by that arm's forecast. Direct also has **greedy** with no reserve and **uniform** with six random slots. Each arm writes the entire candidate menu and scores before its own refit. All eight refits preserve every admitted row and the current basis.

One registered path, d6 paid seed 642079, stopped after six rounds because the next sampled menu had no positive exchange. We [amended only the empty case](active_spectral_resume.py) to debit the full scan, add no row or witness and continue. All six earlier forecast files were reproduced byte for byte. Across all 624 turns, 101 menus had fewer than 48 eligible swaps, of which 13 were empty. The graded times count one logical path, excluding the interrupted attempt. The original controller and the amended version are both pinned. No comparison changes the original query budget.

## Paired decisions and native checks

[Per-trajectory table](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/grade/reports.tsv) · [Per-turn table](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/grade/stages.tsv) · [Native replay](active_spectral_replay.py) · [Grading](active_spectral_grade.py)

The three paired streams use 642079, 642101 and 642121. Each arm sees a common first menu for each case and seed. Subsequent choices and banks are private. The random stream for the core sample is separate from the reserve and tie stream. A full trajectory examines 2,304 cores, or 605,952 replacement prices on d6 and 414,720 on d10. Fewer positive swaps than slots can occur. The archive reports actual admissions, mean fractional value over turns, and objective under a second cap on the number of admitted rows. All caps use completed turns.

| Selector | d6 final | d6 CPU | d6 ≥853 | d10 final | d10 CPU | d10 ≥608 |
|---|---:|---:|---:|---:|---:|---:|
| Random | 851.980 | 851.773 | 2/3 | 606.270 | 606.180 | 0/3 |
| Rule | 852.346 | 852.079 | 3/3 | 606.731 | 606.679 | 0/3 |
| Paid | 852.156 | 852.061 | 2/3 | 606.770 | 606.690 | 0/3 |
| Adverse | 852.163 | 851.544 | 2/3 | 606.798 | 605.414 | 0/3 |
| Immediate | 852.340 | 851.426 | 3/3 | 606.835 | 605.346 | 0/3 |
| No face | 852.177 | 852.081 | 2/3 | 606.532 | 606.415 | 0/3 |
| Direct | 852.352 | 851.661 | 3/3 | 607.038 | 605.351 | 2/3 |
| Normalized | 852.392 | 851.743 | 3/3 | 606.747 | 605.354 | 0/3 |
| Spectral | 852.239 | 851.498 | 2/3 | 606.906 | 605.409 | 1/3 |
| Residual | 852.269 | 851.458 | 3/3 | 606.633 | 605.346 | 0/3 |
| Shuffle | 852.143 | 851.583 | 2/3 | 606.591 | 605.294 | 0/3 |
| Greedy | 852.397 | 851.640 | 3/3 | 606.660 | 605.350 | 0/3 |
| Uniform | 852.304 | 851.767 | 3/3 | 606.692 | 605.285 | 0/3 |

Final and CPU columns give mean fractional LP objectives. The CPU column takes the minimum completed discovery CPU across arms in each case and seed, including construction, pricing, fitting, the initial solve and basis updates. The last column for each case counts independent native receipts reaching 853 on d6 and at least 608 on d10. The thresholds summarize the observed outcomes and did not enter the ranking rule.

On d10 the direct model reached 607, 608 and 608 under independent replay. The mean LP objective of 607.038 exceeded spectral's 606.906 and the current-price rule's 606.731. Reserving six slots for under-sampled incoming sites helped. With the same direct model, greedy selection reached 606.660 on average and a uniform reserve 606.692. Targeted exploration beat both alternatives on all three d10 streams. Three seeds on one checkpoint do not establish that this reserve size will transfer.

At the cheapest discovery CPU, direct fell to 605.351 while the mass-times-price rule retained 606.690. For direct, adverse pricing used 14.46 of 20.42 CPU seconds on average. A lower-cost candidate for another test is to cache the previous adverse assignment as a historical feature and reprice only when model and rule disagree on replacements. A stale assignment can forecast a choice but cannot certify exclusion from the current face.

The ranking changed on d6. Direct and the current-price rule each verified 853 on every seed. Direct averaged 852.352 versus 852.346 for the rule, losing two of three pairwise comparisons. The greedy direct variant reached 852.397 on average, ahead of the targeted reserve. The no-face variant gave the highest numerical mean at matched discovery CPU by just 0.003 over the rule. The observed d10 exploration gain warrants a new test on other open banks.

The [native replay](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/replay) retains the original expanded premise, positive primitives and the complete dependency closure of positive cuts. It inserts supported swaps with their named recipes. The frozen memory release solves this compact bank cold, publishes a proof and runs a separate verifier process. The compact fit has no supplied prices. Only verified terminal receipts count toward a global lower bound. Fractional comparisons at intermediate budgets describe discovery. All 78 receipts verified. The largest difference between the offline LP and the exact native charge was 0.00000401.

CPU seconds are noisy on this shared host. The record includes separate discovery, native refit, publication and verification timings, native work counters, solver pivots, discovery process high-water memory and native peak bytes. The process high-water figure can include earlier trajectories. Historical training and input-bank production are outside per-path costs. The archived training CPU for a fresh fit is approximately 61.5 seconds for d6 and 64.8 seconds for d10, before reuse across seeds and models. The fitted policies share the same training examples. For a strict end-to-end cap the report also retains the starting receipt if a new publication did not complete under the cheapest total.

## Do the rankings predict what they claim?

[Held intervention](active_spectral_hold.py) · [Paired probe grades](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/grade/hold.tsv)

The held test uses the first common menu of each stream. After the forecasts were fixed, each of the 144 stratified probes received two isolated refits with the same disjoint-background protocol as training. We score each policy's top six of 24 probes on each menu, before its reserve. Sum their individual gains and divide by the sum across all probes on that case and horizon. This measures ranking quality. Simultaneous batch gains can differ because exchanges overlap.

| Selector | d6 immediate | d6 delayed | d10 immediate | d10 delayed |
|---|---:|---:|---:|---:|
| Random | 10.8% | 0.3% | 24.2% | 9.8% |
| Rule | 78.5% | 71.2% | 80.8% | 71.4% |
| Paid | 80.0% | 90.3% | 70.3% | 77.4% |
| Adverse | 77.6% | 89.5% | 61.3% | 74.8% |
| Immediate | 75.4% | 93.3% | 81.1% | 71.5% |
| No face | 71.9% | 93.4% | 80.5% | 71.4% |
| Direct | 76.1% | 93.6% | 79.9% | 92.6% |
| Normalized | 60.3% | 69.0% | 76.3% | 82.7% |
| Spectral | 20.4% | 32.0% | 77.1% | 63.8% |
| Residual | 56.0% | 69.0% | 79.7% | 69.7% |
| Shuffle | 57.5% | 68.9% | 51.7% | 83.5% |

On d10, direct selected ten of the twenty positive delayed examples, capturing 92.6% of their aggregate marginal gain. Current violation captured 71.4%, with spectral at 63.8%. Direct ranked immediate gains slightly worse than the rule. The delayed target changes which exchanges look useful even after current deficits are known. On d6, direct captured 93.6% of the delayed gain, very close to the no-face model at 93.4% and immediate at 93.3%. Spectral captured only 32.0%. The rank result favors direct features while providing little evidence that the extra adverse solve was worth its cost on d6.

## Pricing the actual refitted mixture

[Pricing and adverse witnesses](active_spectral_face.py) · [d6](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/face/d6/prices.tsv) · [d10](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/face/d10/prices.tsv)

There is an inexpensive diagnostic for a batch's effect on the entire old face. Write the old covering problem as minimizing \(c^Tx\) over \(Ax\ge b,\ x\ge0\), with optimum \(D\). Adding \(Cx\ge d\) increases it by \(\Delta\). Let \(\mu,\lambda\) be optimal nonnegative dual multipliers on old and new rows. For any compatible old point at cost at most \(D+\epsilon\),

\[
\lambda^T(d-Cx)
= D+\Delta-\mu^Tb-\lambda^TCx
\ge D+\Delta-c^Tx+\mu^T(Ax-b)
\ge \Delta-\epsilon .
\]

With positive total new mass, dividing by \(\sum\lambda\) gives a lower bound on the worst signed response of the **fitted mixture**. It uses only an already completed refit. The result in exact arithmetic follows from weak duality. Our floating diagnostics do not replace exact proof verification. A separate adverse LP minimizes the fitted response on the old bank with \(\epsilon=10^{-6}\). This pricing tests a consequence of the completed refit, independently of the wider 0.02 band and the pre-decision mixture used in features.

On the 24 first-turn batches for rule, direct, spectral and residual, the fitted-mixture lower bound was positive in 24 cases. Independent pricing changed the normalized signed response at the starting point by at most 0.000386. On the first d10 seed the spectral batch priced at 0.602 versus 0.464 for direct, yet the direct batch gained 0.285 and spectral gained 0.269. The scale of the new multipliers also matters. The near-optimal challenge made little difference to the tested first-turn mixtures. Other directions may respond differently.

## Conditional value of initially unpaid rows

[Fixed-suffix removal](active_spectral_delay.py) · [Ablation](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/delay/refit.tsv)

In a separate first-stream test, drop every exchange assigned at most $10^{-8}$ mass when it entered and retain all other choices from the original run. Reoptimize the final bank. Across rule, direct, spectral and residual on the two cases, 131 of 449 positive terminal weights were initially unpaid. Deleting those initially unpaid rows costs between 0.0000 and 0.1473 LP points. This is a fixed-suffix ablation. A policy that discarded these rows online could also change the later menus. On d6 direct, 14 later-paid rows had been idle at admission, yet the remaining rows recovered the original objective to numerical precision. On d6 spectral, 20 later-paid rows had been idle and removing all idle-at-entry rows cost 0.14725. Eventual payment by itself cannot quantify marginal contribution.

## Reproduction

The retained [source snapshot and evidence](../../../ogi-phylo-results/atg-active.yHXtlBEJ/spectral/README.md) include all plans, prices, signed witnesses, candidate menus, decisions, payments, intermediate objectives, proof files and hashes. The preexisting sibling paths and the same SciPy and HiGHS build are required for exact floating comparisons. The full controller replay is CPU-intensive. The aggregate check alone recomputes choices and checks terminal hashes.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
U=$(realpath ../ogi-phylo-results/atg-active.yHXtlBEJ)
"$P" -B docs/atg/active_spectral_test.py
for case in d2 d8 d6 d10; do
  "$P" -B docs/atg/active_spectral_train.py "$U" "$case" --check
done
"$P" -B docs/atg/active_spectral_run.py "$U" seal --check
for case in d6 d10; do
  "$P" -B docs/atg/active_spectral_resume.py "$U" "$case" --check
  "$P" -B docs/atg/active_spectral_hold.py "$U" "$case" --check
  "$P" -B docs/atg/active_spectral_face.py "$U" "$case" --check
done
"$P" -B docs/atg/active_spectral_delay.py "$U" --check
"$P" -B docs/atg/active_spectral_replay.py "$U" --check
"$P" -B docs/atg/active_spectral_grade.py "$U" --check
~~~
