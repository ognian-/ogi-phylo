# Predicting reversals from production histories

**Four greedy physical steps remain the strongest frozen choice on the main cohort.** After both probes, the cheaper local witness left 41 points available across 64 founders. Greedy recovered 27 gross and lost three. The spectral correction using only pairs of sites recovered 26 and lost five. Combining all incidence channels recovered eight and lost seven. The harder test was to recognize actual reversals when one cursor already led by two or more points. In those 50 contests the combined correction lost two against price while greedy saved eight.

A better numerical forecast is possible without changing any decisions. Each simulated local price should be capped by the price already published in the common grammar. This single adjustment reduced mean absolute error from 3.234 to 1.969 on base. An exploratory rule that predicts remaining return above this benchmark separately for each cursor merits a fresh test.

## Blind comparison

The [study plan](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/plan.json) was pinned before dispatch. Training used only the preceding [two forced cohorts](futures_tail.md), seeds 7719464 and 7719465. They contribute 128 base founders and 32 paired multiallelic observations. Each founder has unit total mass. Fresh seed 7719466 contributes 64 independent founders and 16 matched transformations with four independently assigned balanced four-state columns. We report the two groups separately.

The executor bought both continuations while the historical model was fitted. The [model seal](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/opening.json) precedes access to the new physical inputs. The extractor reads the two starting trees, the admitted chart witness and the first two search directories of the 0100 path. It reads no root execution log, terminal proof, outcome table or later search directory. The [vote seal](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/lock.json) pins those inputs and 1,120 decisions before grading. Both physical prefixes match in price, gains, counters, ordered witness hashes and committed grammar digest. This is a blinded replay of observed interventions. The new predictions did not direct the native solver.

A position, or cursor, identifies one local physical tree. One comes from a TBR scan and one from a label-based repair. Each digit represents two jobs. Both start with 01 on one evolving chart. We compare committing the remaining two slices to 0 or to 1. The target is the final published 0100 price minus the final 0111 price. Positive selects 1. Ties use local price after the probes and then 0. Completed and capped trajectories both count. Uncertainty intervals use 5,000 resamples of whole founders within group, with predictions fixed. They are descriptive and have no adjustment for multiple methods.

## Constructing the operator

For each cursor take its initial tree, both actual local job results, then four greedy projections. At each projection enumerate both rooted nearest-neighbor interchanges on every internal edge. Accept the first minimum in traversal order when strictly improving, otherwise retain the current tree. No simulated production enters the native chart. Separately take the shared chart witness at admission and after each probe. This gives fourteen time edges, six per cursor and two for the chart.

A production is the unordered child-tip bipartition at a concrete rooted join, aligned by observed tip identity across the sampled witnesses. The reference attachment has its own row. This is a structural projection of the witnessed productions. Distinct stored internal genomes realizing the same partition can coincide. A private action means absent from the chart **witness**, which may expose only part of the full language.

For each edge assign join events to introduction, displacement or persistence. Reuse permits a change in the conditional four-state Fitch message. Each occurrence has a binary vector \(v_e\) recording sites charged at that join. With \(H\) the 42-row signed time-by-event incidence matrix, before contributes +1 and after −1. Summing \(HV\) over the three roles recovers the sitewise price movement exactly. We check the aggregate against the independently packed Fitch trajectory at every time edge, including the reference.

Three positive-semidefinite Gram matrices represent the histories. The first is incidence on actual partition identities, with positive persistent membership. The second is \(HVV^TH^T\). For the third, use the number of unordered pairs of jointly charged positions on each production,

\[
D_{ef}=v_e^T v_f,\qquad
K_{2}=H\left[\frac{D_{ef}(D_{ef}-1)}2\right]_{ef}H^T.
\]

This counts pairs among actual columns, including repeated site patterns. It avoids materializing a quadratic list of sites. The combinatorial order of the product matters. Counting before summing preserves which positions changed at the same join.

Normalize each Gram by its diagonal plus one and average the selected channels. A lower triangular operator transports same-role history at decay \(0.6^d\) for lag \(d\) separately within each cursor and the chart. Apply it on both sides, renormalize, diagonalize, and use the filter \(\lambda/(\lambda+0.35)\). Read out within-cursor, competing-cursor and shared-chart correlations, pooling successive pairs of steps at weights 0.4 and 0.6. Subtract the two cursor representations. The [extractor](reversals_race_geometry.py) generates 180 such features.

The [historical fit](reversals_race_fit.py) first predicts the residual after greedy using local price, recent gains, all four greedy margins and signed counts of production changes, correspondence and site charges. The spectral fits add ridge predictions of the remaining residual. The full model uses all channels. Single uses structure and individual sites. Pair uses paired sites alone. Reverse reverses time and swaps event roles while retaining the original structural incidence polarities. Shuffle permutes residual amounts inside each old cohort and observation group in blocks of eight ordered by signed post-probe gap. Quarter retains 25% of the full correction. A historical stack learns from predictions made by training on the opposite old cohort. A separate control retains the old three-feature price-and-gains token.

## Results and costs

Positive savings favor the method over local price. The far column restricts to gaps of at least two. The close column covers all 14 other base cases. Absolute error uses the full signed terminal difference. The final column is a separate stress cohort with 30 points available.

| Frozen rule | Gross | Lost | Net [95% interval] | Far | Close | Mean absolute error | Stress net |
|---|---:|---:|---:|---:|---:|---:|---:|
| Price | 0 | 0 | 0 | 0 | 0 | 3.188 | 0 |
| Price and gains | 25 | 11 | 14 [−9, 45] | −7 | 21 | 2.240 | 1 |
| Four greedy steps | 27 | 3 | 24 [0, 57] | 8 | 16 | 3.234 | 10 |
| Direct counts | 20 | 2 | 18 [0, 47] | 2 | 16 | 1.989 | 18 |
| Structure | 20 | 17 | 3 [−25, 37] | −7 | 10 | 2.273 | 17 |
| Single | 16 | 15 | 1 [−19, 24] | 5 | −4 | 2.330 | 23 |
| Pair | 26 | 5 | 21 [0, 52] | 2 | 19 | 2.210 | 16 |
| All three | 8 | 7 | 1 [−9, 12] | −2 | 3 | 2.321 | 23 |
| Quarter | 20 | 4 | 16 [−3, 46] | 0 | 16 | 2.006 | 18 |
| Reverse | 18 | 12 | 6 [−16, 37] | −3 | 9 | 2.471 | 25 |
| Shuffle | 29 | 13 | 16 [−11, 51] | 3 | 13 | 2.210 | 17 |
| Historical stack | 20 | 4 | 16 [−3, 46] | 2 | 14 | 2.083 | 18 |

The [primary stratum](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/summary.tsv) held 16 points of opportunity. On five disagreements against greedy the combined model lost ten [−27, 0]. It gained one [−5, 7] against reversed time and lost five [−24, 9] against shuffle. Across all base observations pair alone improved three decisions and harmed three versus greedy, gaining seven and losing ten. On the stress cohort the combined model saved 23 [3, 49] versus price and 13 [−1, 31] against greedy, while the reversed operator saved 25 versus price. No reliable directional advantage emerged.

Each policy pays both openings, both probes, the selected suffix, all proof and verification work, and the full 4M planning reserve under a 56M per-founder allowance. No borrowing between the paired outcomes is allowed. The historical extraction and fit took 18.55 and 0.31 CPU seconds offline. Scoring all frozen policies took 9.90 CPU seconds of extraction and 0.077 of prediction on the 80 fresh observations. At 12.5M units per CPU second the maximum was 2,081,708 units on one case, inside the reserve. Online voting here always follows acquisition of both positions.

| Base policy | Tree sum | Lower sum | Work, billions | Saving vs TBR24 |
|---|---:|---:|---:|---:|
| TBR24 | 18,843 | 13,198 | 2.858 | 0 |
| Price | 18,829 | 13,197 | 2.893 | 14 [−31, 56] |
| Greedy | 18,805 | 13,197 | 2.914 | 38 [−7, 85] |
| Pair | 18,808 | 13,198 | 2.926 | 35 [−15, 86] |
| All three | 18,828 | 13,197 | 2.897 | 15 [−29, 56] |

The [invoices](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/invoices.tsv) reconcile every selected bill with a separate native audit. The lower sum keeps the strongest evidence among paid owners independently of which tree wins. Five of greedy's 64 lower endpoints depend on earlier owners. Greedy's selected runs consumed 109.31 solver CPU seconds plus 228.39 independent replay CPU seconds. Diagnostic replay is outside the native allowance. These are aggregate synthetic results, with no d1–d10 endpoint claim.

## Where the error arose

The following analyses are exploratory. We followed each projected production through [the paid local and shared witnesses](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/trace.tsv). Of 247 introduced production identities at the projected endpoint across both base arms, 159 appear in the final local tree and 143 in the final chart witness. Of 194 absent at the decision from both the respective local tree and the chart witness, 107 reach the final chart witness. This is measured agreement, with no causal attribution to predictions. No projected production was submitted to the solver.

Let \(F\) be the price already published after both probes. For each commitment \(i\), let \(L_i\) be its final cursor price, \(W_i\) the published endpoint, and \(G_i\) the simulated greedy price. Decompose the forecast error by setting \(P_i=L_i-\min(F,L_i)\) and \(E_i=\min(F,L_i)-W_i\). Then

\[
(W_0-W_1)-(G_0-G_1)
=(L_0-G_0)-(L_1-G_1)+(P_1-P_0)+(E_1-E_0).
\]

Across the 128 paid base arms, the chart improved the sum of local prices by 63. Keeping the already published price accounts for 61 of these points. Only two go beyond the better of this price and the final cursor. Seven nonzero local margins became ties and no local preference flipped to the opposite strict preference. This makes it useful to forecast \(\min(F,G_0)-\min(F,G_1)\). It removes 459 units of squared error on base. The combined spectral fit removes 422, and direct counts remove 539. Clipping alone changed no votes on either group.

A natural [alternative predictor](reversals_race_controls.py) now fits a single ridge model on the two arms separately using only historical targets. Give each arm half of its founder observation weight. Begin at \(\max(0,F-G_i)\) and predict the residual of \(F-W_i\) using price, progress and production counts on that arm. Constrain the predicted return to be nonnegative and commit to the larger return. This rule gained 31 and lost five on base, net 26 [1, 60], including ten on the larger gaps. It saved 15 on the stress group. It achieved 18,803 over 13,198 at 2.942B, saving 40 [−5, 88] against TBR24. The increment versus greedy was only two [−4, 10]. The analogous fit without the initial physical projection saved 16 base and 21 stress points. These rule designs used knowledge of the current experiment and need prospective testing.

Additional checks explain the reversal control. The frozen order reversal preserves original structural polarities. A literal backward replay negates birth and death incidence relative to reuse as well. The signed site-response Gram matrices need only permutation because reversing all site changes cancels their signs in an inner product. The fully backward model saved five on base and 25 on stress, similar to the frozen control. The tests verify equivalence of the transformed operators and explicit reversed histories.

For an exploratory ensemble we kept greedy on gaps below two and consulted the spectral vote only on [disagreements](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/contested.tsv) between greedy and price-and-gains on the other founders. Eight base founders qualified. The spectral vote changed two choices. Test-029 tied and test-016 lost eight. On the latter, cursor 0 trailed 296 to 294. Its projected 293 beat the other cursor's projected 294, and the paid outcomes were 286 against 294. The ensemble saved 16 on base, compared with 18 for direct tie-breaking and 21 for shuffled residuals. The next comparison should separate return over the paid chart from raw future price, and keep the physical vote as a control.

### Transfer to sixteen jobs

The [longer intervention](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/long.tsv) applied the same post-probe votes to 01000000 and 01111111 under an 88M allowance on the first 16 base and all 16 stress observations. The physical inputs and all 14 original predictions agree exactly on all 32 cases. The long purchases used the corrected release after an earlier failed run, archived separately by the executor. The short and long budgets differ. In the [horizon audit](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/race/horizon.tsv), 24/32 cases still matched both commitment histories through job eight by literal and grammar hashes. Six changed strict preference. Three of these reversals have matched histories through eight jobs.

| Longer commitment | Base score | Lower | Work, billions | Stress score | Lower | Work, billions |
|---|---:|---:|---:|---:|---:|---:|
| Price | 4,802 | 3,430 | 1.041 | 5,862 | 3,987 | 1.060 |
| Greedy | 4,803 | 3,429 | 1.034 | 5,869 | 3,987 | 1.055 |
| Combined spectral | 4,803 | 3,429 | 1.034 | 5,870 | 3,987 | 1.056 |
| Price and gains | 4,803 | 3,429 | 1.037 | 5,860 | 3,987 | 1.064 |

On stress test-004 the two post-probe local prices were 357 and 363. Greedy projected a switch to cursor 1 and the spectral forecast agreed. After eight jobs the actual published prices were 357 and 347. At sixteen jobs they were 340 and 347. The same choice that earned ten at the short horizon lost seven at the longer one. Both physical histories matched through job eight. This case supports predicting a return curve indexed by affordable remaining work, with separate probabilities of a late breakthrough and of a stalled incumbent.

The transfer reuses cached votes from the short evaluation. Under heavy host throttling a fresh diagnostic recomputation would have cost more than 4M on every long input, reaching 12.26M in the worst case. This is a material obstacle to cold deployment. The transfer measures predictive stability with paid cached decisions. It does not show that a cold predictor fits the longer budget on that host.

## Reproduction

The following commands use the archived inputs at their original paths. The detailed bills and endpoint witnesses come from the [physical panel](reversals_panel.md). All selectors are research tools outside the verifier. Sealed outputs are checked without overwriting observations or timers.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../ogi-phylo-results/atg-reversals.kWiz1OWq)
python -B docs/atg/reversals_race_test.py
python -B docs/atg/reversals_race_history.py "$R" --check
for step in train lock
do
    python -B docs/atg/reversals_race_lock.py "$R" "$step" --check || exit 1
done
for step in grade trace controls mix invoices horizon
do
    python -B "docs/atg/reversals_race_${step}.py" "$R" --check || exit 1
done
python -B docs/atg/reversals_race_mix.py "$R" --long --check
sha256sum --quiet -c "$R/race/verified.sha256"
~~~

The tests compare every local greedy tie convention, explicit versus implicit site products, the backward control against reversed physical histories, spectral and temporal invariants, prefix-only reads, paired observation weights, accounting identities and the disagreement rule.
