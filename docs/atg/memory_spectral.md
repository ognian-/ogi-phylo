# Do histories of rejected assignments guide new projections?

*16 December 2026 · [Pilot and hypothesis](violation_results.md) · [Frozen design](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/plan.json) · [Results by budget](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/grade/summary.tsv)*

**Keep the projection history, including currently unpaid rows.** On d10, every short run assigned zero final weight to its new rows. After further growth, all five tested certificates used some of those rows directly. On d6, a simple historical sum and a rare-hit variant both raised the previous global lower bound from 839 to 840 in three of three short runs. Spectral prediction had a small advantage on d8 at equal query count. That advantage disappeared at equal discovery CPU. There is no consistent reason here to replace the simpler policies.

## What was predicted and when

[Generator](memory_spectral.cpp) · [Controller](memory_spectral.py) · [Shared estimator](memory_shared.py) · [Per-turn log](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/grade/stages.tsv)

Across 123 trajectories and 2,250 rounds, each policy runs its **own** covering LP and retains all its own discoveries. The initial bank and initial simplex basis are shared. After that, no arm sees another's rows, prices or outcomes. Each turn writes a `pick-XX.json` containing forecasts, the selected actions, feature digest and price digest before calling the generator. The design pins the controller, estimator, generator, compiled kernel, sources, priors and banks. These are prospective choices within known benchmark cases. Repetitions vary the random streams, with no claim of held-out species or statistically independent instances.

A query selects a **starting pattern** before its proposed support exists. Its continuation uses the cheapest named occurrence of each admissible pattern at the current LP point, scored by extra genotype classes minus floor and current excess price plus fixed-scale random jitter. It keeps the strongest violated prefix, if any. This tests where to start a greedy extension. It does not learn each individual branch within the extension. An independent random stream indexed by seed, round and original pattern makes omitted queries harmless to other draws. Even with common streams, different LP prices can change which extensions are possible. Every selected start costs one query, including empty and duplicate offers.

For a proposed named support $I$, the unit inequality has debit $b_I$ equal to the number of distinct projected terminal words, including reference, minus one and minus the sum of the individual site floors. Recompute that debit from the source. Register a support once, credit its co-originators, insert it into the active bank, and resume the simplex. No generated row is retired. Known active constraints remain enforced at every refit.

For a queried action at turn $r$, back-price its proposed row on points $j\le r$ using
$$
s_{rj}=\frac{b_I-\sum_{u\in I}x_{ju}}{\sqrt{|I|}}.
$$
Only earlier queries enter a forecast. Average responses by **actual eligible attempts** for each action and point. Missing attempts are excluded. A failed query counts toward exposure with zero response and contributes no tight hit. Points after activation would mechanically satisfy the row and are excluded. Training uses the normalized violation at birth plus that row's payment after the first refit, divided among co-originators for the payment term. This is a local target. It can miss deferred value.

* **History** sums average positive responses over eligible points. **Rare** divides each point's contribution by the number of distinct starts with a hit there. **Paid** sums current dual mass credited to that action. **Random** uses a fresh permutation.
* **Direct** fits scaled ridge regression on 16 features. These cover current cost, floor, payment, history, rare hits, signed response, exposure, success rate, birth margin, tight and positive fractions, slack, variation, tight-to-positive and slack-to-positive transitions, and recency. Training gives each past round equal total mass.
* **Normalized** separates positive, negative and physical-zero feature channels and normalizes incidence degrees. **Spectral** adds 24 signed quadratic probes and ridge-filters every singular direction. **Residual** applies that filter to direct-model errors. **Shuffle** permutes those errors within each training round. These modes test a compressed action-response representation. They do not extrapolate a singular vector to a completely unobserved inequality.

In the four main cases all arms use two common full rounds followed by quarter-budget batches, with at least one and otherwise one eighth rounded down reserved for random exploration. Three paired seeds are 981181, 981211 and 981241. On d2 and d8, 24 adaptive rounds give 1,370 and 2,720 queries per trajectory. On d6 and d10, 12 adaptive rounds give 1,318 and 900. Width is at most 32. Three larger open cases use a separate pilot budget below.

## Equal queries, equal work, and replay

[Trajectory pairs](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/grade/reports.tsv) · [Grading](memory_spectral_grade.py) · [Certificate assembly](memory_spectral_replay.py)

The table gives mean final **fractional LP objectives** over the three seeds. d2 and d8 are earlier banks of closed controls. Higher is better. The register is the [pre-experiment bound](reach_intervals.tsv), kept separately from the bank.

| Policy | d2 | d8 | d6 | d10 |
|---|---:|---:|---:|---:|
| Initial bank | 488 | 2209.5 | 838 | 602 |
| Random | 490.411 | 2214.801 | 838.930 | 602 |
| Paid | **490.959** | 2215.000 | 839.185 | 602 |
| History | 490.516 | 2215.000 | 839.597 | 602 |
| Rare | 490.877 | 2215.000 | **839.631** | 602 |
| Direct | 490.125 | 2214.431 | 838.837 | 602 |
| Normalized | 490.343 | 2214.648 | 838.806 | 602 |
| Spectral | 490.314 | **2215.240** | 838.681 | 602 |
| Residual | 490.389 | 2215.154 | 839.051 | 602 |
| Shuffle | 490.210 | 2214.563 | 838.804 | 602 |
| Best short-run clipped charge rounded up | 492 | 2216 | 840 | 602 |
| Registered global lower | 493 | 2217 | 839 | 604 |
| Best retained after independent replay | 493 | 2217 | **840** | 604 |

Equal queries do not imply equal work. For each case and seed take the minimum total across arms and compare the latest completed turn fitting that budget. The deterministic unit counts every candidate-by-tip inspection and every chosen-step tip update in the growth kernel. Separately, process CPU includes setup, selection, generation, basis updates, LP, and arithmetic checks. Pivots, wall time and process high-water memory are logged separately. CPU on a shared machine and process high-water marks spanning earlier arms deserve caution. No conversion factors combine work units.

| Case and selector | Mean over adaptive turns | Matched tip work | Matched discovery CPU |
|---|---:|---:|---:|
| d2 paid | 489.536 | 490.902 | 490.911 |
| d2 history | 489.357 | 490.460 | 490.216 |
| d6 history | 838.288 | 839.005 | 839.359 |
| d6 rare | 838.294 | 838.914 | 838.703 |
| d6 spectral | 838.113 | 838.618 | 838.235 |
| d6 residual | 838.193 | 838.897 | 838.497 |
| d8 history | 2212.582 | 2215.000 | 2214.786 |
| d8 spectral | 2212.410 | 2215.086 | 2213.810 |
| d8 residual | 2212.400 | 2215.071 | 2214.049 |

d8 spectral beat history twice and tied once at equal queries. Its average across turns lagged history. d6 history beat both spectral and residual on all three seeds. The rare variant beat history in two final LPs and lost once, while both gave the same three integer endpoints. Choices based on the best observed arm per case would overstate what a deployable selector can attain.

On d1, d3 and d4, five arms each used the first seed, a common 60-pattern sample, one full warm round, and five 12-query rounds at width 12. All admissible patterns remained available for extension. None of the fifteen runs moved the LP beyond numerical noise. The initial objectives were 11014.05443, 7937.05806 and 11043.33524, retaining 11015, 7938 and 11044. This small budget cannot rule out delayed value on these cases.

For each terminal bank the replay code reconstructs every proposed support, retains positive-weight primitives, rounds down and clips dual charges against all resource columns, and emits a hybrid proof when appropriate. A digest-addressed [receipt store](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/receipts) checks distinct certificates with a separate native verifier and v5 arithmetic audit. Old receipts are verified as well. The report distinguishes the exact rational clipped charge, its ceiling, the certificate actually checked and the stronger retained register. Fractional trajectories and matched-prefix objectives are diagnostics. Only terminal replay certifies a global bound. End-to-end CPU charges proof preparation and replay even for reused evidence. At the strict minimum total CPU across arms, an unfinished replay retains the register. At that stringent cap, history on seed 981211 is the sole d6 arm to retain 840. It takes 7.038 CPU seconds and its exact clipped charge is $4197654508067/5000000000$. There is no intermediate certificate timing estimate.

## Delayed value in a common continuation

[Native driver](memory_spectral_native.py) · [Ten native runs](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/grade/native.tsv) · [Ablation](memory_spectral_delayed.py) · [Ablation table](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/lag/matched.tsv)

As a follow-up, insert **all** earlier offers from the first seed into that arm's original bank and run 24 native growth passes with carry, seed 0, width 32, start limits 300 on d6 and 180 on d10. This copies the native-only commands and changes their input bank. The five augmented arms have equal prefix query counts and the same continuation schedule. Native-only omits the prefix, so it has less work. This comparison is exploratory and uses one realization.

| Prefix | d6 charge | d6 replay | d10 charge | d10 replay | d10 earlier rows directly paid later |
|---|---:|---:|---:|---:|---:|
| Native-only | 845.893 | 846 | 603.998 | 604 | — |
| Random | 847.873 | 848 | 604.738 | 605 | 6 |
| History | 847.326 | 848 | 604.689 | 605 | 8 |
| Direct | 847.643 | 848 | 604.840 | 605 | 4 |
| Residual | 848.668 | **849** | 604.697 | 605 | 7 |
| Shuffle | 847.832 | 848 | 604.421 | 605 | 8 |

d10's 27 short runs ended with zero weight on their new rows. Each extended d10 certificate directly pays 4–8 of the earlier rows, all from adaptive rounds. Match exact named unit coefficients and debits against positive hybrid terms. As a second check, remove the prefix rows **after** native growth, retain every generated suffix row and refit the LP cold. On d10 history the objective falls from 604.68944 to 603.63490. Losses for shuffle, residual, direct and random are 0.66336, 0.15115, 0.07224 and 0.06239. This isolates the prefix's value conditional on its particular suffix. Regenerating the suffix without the prefix would change its path. On d6 the full-prefix losses range from 1.552 to 2.762. Removing only rows with prefix weight at most $10^{-8}$ loses 0.00019 to 0.52311. Even when the final certificate pays an old row, alternatives may recover almost its entire contribution. The residual result warrants replication, given that its short-run endpoint lagged history. Separate native searches in this phase have already reached 853 on d6 and at least 610 on d10. These two smaller continuation studies supply mechanism checks.

An [exact comparison of named supports and debits](memory_spectral_overlap.py) found that all [55 paid d6 and 33 paid d10 prefix rows](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/overlap/payments.tsv) were absent as unit rows in all four competing final banks for the same case. The direct policy missed every such row from other arms and vice versa. Distinct named rows can have substitutes or share a genotype partition. Their count alone says little about their value when pooled.

## What a batch excludes

[Adversarial pricing](memory_spectral_face.py) · [Fourteen games](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/face/table.tsv) · [Mixtures and adverse assignments](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/face/prices.json)

For the first seed, take history and residual batches at the first adaptive and last turns, omitting the two empty d8 terminal batches. On each **same-bank** LP face, reconstruct compatible auxiliary coordinates. For the proposed inequalities use unscaled signed responses $S_{ij}=b_i-a_i^Tx_j$. Solve $\min_{p\in\Delta}\max_i(Sp)_i$ over the convex hull of sampled points. Its dual row mixture $w$ needs an adversarial test. Minimize $w^T(b-Ax)$ over the full old bank with objective at most the old optimum plus $10^{-6}$. Append that assignment and repeat for at most four rounds. Compare against an independent full epigraph LP with a free margin variable. The thin sublevel allows for a cold versus warm numerical discrepancy on d6 recorded in the [pilot](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/face-exact-pilot.log). These numerical margins do not certify bounds.

| Batch | Initial single point | Sampled clipped | Sampled signed | Full adverse margin | Refit gain |
|---|---:|---:|---:|---:|---:|
| d6 residual, early | 20.107 | 0.246 | −17.588 | −26.125 | 0 |
| d8 history, early | 3.169 | 1.170 | 0.799 | −0.000001 | 0 |
| d10 history, late | 10.996 | 0.621 | 0.302 | −0.000002 | 0 |
| d6 residual, late | 6.475 | 6.470 | 6.470 | 6.470 | 0.463 |

All fourteen batches violated their generating point. Only four improved the LP and only those four had strictly positive full margins. Clipping can erase the cancellation that lets a convex combination survive. Even a positive sampled **signed** margin can vanish under further pricing. At fixed subset size eight, prioritizing the final sample mixture gave the same refit gains as ranking by initial violation in all fourteen comparisons. Use the adverse test to challenge purported immediate gains, and retain valid rows for delayed reuse. A natural next target is the payment or marginal LP loss after a fixed additional growth budget, with separate accounting for path changes and for direct reuse.

## Replay

The [frozen archive](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/README.md) uses the pinned sibling paths and the same SciPy and HiGHS build. The kernel was compiled with `g++ -std=c++20 -O3 -Wextra -Wall -shared -fPIC`. The checks below regenerate the decisions, verify proof identities and compare reported arithmetic. The native check replays the existing proofs and validates the input bank and command.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
"$P" -B docs/atg/memory_spectral_test.py
for case in d2 d6 d8 d10 d1 d3 d4; do
  "$P" -B docs/atg/memory_spectral.py "$M" "$case" --check
  "$P" -B docs/atg/memory_spectral_replay.py "$M" "$case" --check
done
"$P" -B docs/atg/memory_spectral_face.py "$M" --check
"$P" -B docs/atg/memory_spectral_native.py "$M" --check
"$P" -B docs/atg/memory_spectral_delayed.py "$M" --check
"$P" -B docs/atg/memory_spectral_overlap.py "$M" --check
"$P" -B docs/atg/memory_spectral_grade.py "$M" --check
~~~
