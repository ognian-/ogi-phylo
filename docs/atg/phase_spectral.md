# Spectral forecasting of downside after paid actions

**Risk had almost no leverage over the first acquisition.** In the new 64-founder panel, 34 first-action choices tied under the two-call Bellman criterion, which includes expected calls. Before considering proof value, only two of those 34 had any variation in spectral risk among tied actions. Spectral risk changed stable action order once. Direct risk made the same selection. After expected proof value, only one tie remained, with identical risk. Greedy started with 33 ties and ended with one, also with identical risk. These are [first-action opportunities](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/exposure.tsv) on the frozen menus. A proof-aware policy can improve its first purchase through proof utility alone.

Across [all 79 purchases](../../../ogi-phylo-results/atg-directed.LnrCh2No/policy/summary.tsv) under two-call proof-aware spectral Bellman, risk differed among tied finalists just three times. These situations all occurred after the first purchase. The proof-only and proof-plus-spectral schedules both attained 20,296 points with 58 founders covered by a branch lower bound. Counts describe the opportunity to change a tie, which can remain in the same order.

## A target with measurable uncertainty

The earlier [quartet simulator](next_paid.md) missed only two and eight terminal prices in successive 768-branch panels after the donor became known. The uncertainty left **before** observing a donor concerns which actions will lose unexpectedly. Consider the 12 feasible actions including hold under the same 50 possible donors. For terminal cost forecasts \(C_{sa}\), define

\[
g_{sa}=C_{sa}-\min_b C_{sb},\quad
\mu_a=\sum_s w_s g_{sa},\quad
r_{sa}=g_{sa}-\mu_a .
\]

The target on actual costs \(Y\) is \([Y_a-\min_bY_b-\mu_a]_+\). A high value means a missed opportunity relative to this finite menu above the action's already expected regret. This target can be positive with an exact conditional price forecast. It is neither an estimate of global suboptimality nor a confidence interval for a tree score. Each method uses the same fixed center, including after a prefix purchase.

The [prospective lock](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/freeze.json) was pinned at [dispatch](../../../ogi-phylo-results/atg-directed.LnrCh2No/schedule/producer/start.json). It uses the depth forecast on seed 7719312. All 368 nonbinary hypothetical paths across two founders retain the temporal producer's pure continuation fallback. Earlier seeds use archived depth-zero quartet forecasts. The filter has no learned parameters. Historical panels are retrospective controls.

## What the spectral operator sees

The [forecaster](phase_spectral.py) builds three donor-by-feature matrices, using five successive cost observations per action, their first differences, and the range of terminal costs among best first moves together with the log-transformed count of such moves. These are simulated paths. The actual held arrivals and measured continuations are absent.

For each block remove the action mean at each stage within donor, subtract the weighted donor mean and multiply rows by \(\sqrt{w_s}\). Each nonzero block contributes a unit-trace donor Gram matrix. Normalize their sum by its largest eigenvalue to give \(K\), or use zero for an empty signal. For \(W=\operatorname{diag}(w)\), compute

\[
\widehat d=\left[\tfrac12\left(r+W^{-1/2}f(K)W^{1/2}r\right)\right]_+ .
\]

* **Direct** uses \([r]_+\) without smoothing.
* **Raw** uses \(f(\lambda)=\lambda\).
* **Spectral** uses \(2\lambda/(1+\lambda)\). It preserves the leading mode and attenuates smaller eigenvalues less than raw.
* **Shuffle** uses the spectral map after independently permuting complete action paths within equal donor masses for the Gram matrix. This breaks shared donor context, including common drift, while retaining each action's marginal distribution. The unfiltered residual stays aligned.

Risk is stored in integer millionths for the native [posterior calculation](../../src/larch3_joint_portfolio.cpp#L63). The main comparison averages actions within each founder then averages founders. The secondary conditioning experiment keeps the donors compatible with hold's arrival and first two pure checkpoint prices. It charges an observation in the sense that hold must be available. It measures forecast quality after that observation and does not estimate free policy savings.

## What the assumed donor law predicts

For any group of surviving donors, the conditional mean of direct downside minimizes squared error if both the path simulator and the donor law are correct. A filtered estimate costs the square of its deviation from that mean in expected loss. Thus smoothing can improve accuracy in expectation only through a model mismatch. The [law audit](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/law.tsv) computes this penalty without observed outcomes. The spectral penalty was 0.034 before the donor and 0.202 after the hold prefix. The corresponding raw penalties were 0.048 and 0.259. Spectral prior mean risk was 0.666 points versus direct 0.773. Conditioning reduced the modeled direct loss from 3.026 to 0.955 squared points.

## Forecast results

| Panel | Direct | Raw | Spectral | Shuffle | Direct after hold | Spectral after hold |
|---|---:|---:|---:|---:|---:|---:|
| [7719310](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/7719310/summary.tsv) | 4.146 | 4.346 | 4.321 | 4.681 | 0.868 | 0.962 |
| [7719311](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/7719311/summary.tsv) | 2.843 | 2.888 | 2.881 | 3.142 | 0.461 | 0.712 |
| [7719312 prospective](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/7719312/summary.tsv) | 3.153 | 3.240 | 3.229 | 3.386 | 1.033 | 1.314 |

Entries are mean squared errors. On the fresh panel spectral saved 0.011 squared points against raw, 0.157 against shuffle and −0.076 against direct. The [paired 98⅓% intervals](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/7719312/intervals.tsv) for these savings were [−0.024, 0.059], [−0.097, 0.469] and [−0.387, 0.119] respectively. All include zero. The bootstrap used 5,000 draws over whole founders with seed 7719321. Mean realized downside was 0.920. The top three flagged actions per founder had 1.186 realized points on average under both direct and spectral ordering, rounded to three decimals.

## Can risk justify spending an extra expected point?

We added one [exploratory rule](phase_spectral_veto.py) after dispatch and [locked its choices](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/veto/freeze.json) before the complete ledger was available. Start with a single expected-cost minimizer, breaking ties by predicted proof value then action order. Allow alternatives within one expected point of that minimum. Switch only if the expected downside reduction strictly exceeds the expected price penalty. This values each unit of downside as one unit of cost and can overrule proof preferences. No parameter was tuned against the new outcomes.

| One-call replay | Changed founders | Terminal sum ↓ | Branches with lower bound | Branch work |
|---|---:|---:|---:|---:|
| Proof-aware minimum | 0 | 20,325 | 56 | 507,157,190 |
| Direct downside | 1 | 20,330 | 56 | 506,400,959 |
| Raw or spectral downside | 2 | 20,330 | 56 | 506,401,897 |
| Shuffled downside | 0 | 20,325 | 56 | 507,157,190 |

Only two [individual decisions](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/veto/changes.tsv) changed. On test-012 spectral traded a predicted tie for 0.000379 less downside. Both outcomes were 257 with floor 95. On test-027 it exchanged 1-graft for cross. Predicted downside fell by 1.261 with a 0.908 predicted score penalty. Actual cost increased from 324 to 329 with the same floor 127. Direct and raw also made that switch. The [summary](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/veto/summary.tsv) reuses the already purchased branches. Work excludes forecast and selection costs. There is no evidence for adopting this override.

**Recommendation.** Keep the unfiltered donor law as the first uncertainty control. Test any new spectral intervention where the next observation could identify the donor before an expensive choice. Compare its incremental information against the observed hold prefix and slot feedback. Count decisions where the forecast can actually affect a purchase and retain the price of acquiring the observation.

## Reproduction

Run from the checkout with the same Python environment as the temporal experiment. Each check regenerates its outputs and compares against the archived bytes. The last two commands use [pinned code](../../../ogi-phylo-results/atg-directed.LnrCh2No/spectral/veto/pinned/) because a later formatting change wrapped one subprocess call in the shared policy module. The archive preserves the original formatting of the veto scripts and that shared module. Both checks reproduce with those source hashes. The main spectral forecast and grade scripts in the checkout retain their original formatting for the same reason.

```sh
export OPENBLAS_NUM_THREADS=1
Q="$HOME/github/ogi-phylo-results/atg-directed.LnrCh2No"
P=/tmp/larch-atg/env/bin/python
"$P" -B docs/atg/phase_spectral_test.py
"$P" -B docs/atg/phase_spectral.py "$Q" --check
"$P" -B docs/atg/phase_spectral_law.py "$Q" --check
"$P" -B docs/atg/phase_spectral_grade.py "$Q" --history --check
"$P" -B docs/atg/phase_spectral_grade.py "$Q" --check
export PYTHONPATH="$PWD/docs/atg"
"$P" -B "$Q/spectral/veto/pinned/phase_spectral_veto.py" "$Q" --check
"$P" -B "$Q/spectral/veto/pinned/phase_spectral_veto_grade.py" "$Q" --check
```
