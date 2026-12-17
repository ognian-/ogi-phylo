# Predicting when to keep the label challenger alive

**The opening can predict which branch wins a second turn much better than it can predict final savings.** A compact predictor using the conditional label menu achieved a held survival AUC of 0.792, including 0.789 where the TBR branch opened first. Its AUC for strictly improving the eight-job price was 0.394. The richer temporal model found a profitable quota on this draw, but a shuffled spectral adjustment reproduced the same aggregate benefit.

This is the predictive part of the [paid, verified label trial](futures_rights.md). All figures here refer to synthetic founders. Scores and independently owned lower bounds are summed over distinct cases within one group. They make no change to the d1–d10 records.

## Design and forecasts

The [registration](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/plan.json) precedes acquisition. The training sample was [the earlier label trial](stitches_rights.md), seed 7719462. The new seed 7719464 supplies 64 base founders and a multiallelic stress transformation of the first 16. The same founder gets unit total weight across its historical views. We assess the two fresh groups separately. Both forecast stages were [sealed together](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/lock.json) before any label admission or downstream purchases. Early forecasts were computed in the same pass as menu forecasts, with separate input vectors. The prospective boundary is the purchase. Avoiding unneeded menu construction in the early policy is evaluated through charges.

The current candidate is a tree bisection and reconnection (TBR) result from a native scan. The challenger is a grammatical repair proposed from conditional physical labels. Racing merges the two sources in one chart but separately tracks a search cursor for each witness. It spends two jobs on each in opening-price order, TBR first on ties. The next two-job slice goes to the cursor with the cheaper local result, breaking ties in earlier order. This event defines label survival. A subsequent slice repeats that rule. A global witness can improve even when its supplying cursor loses the next turn.

* **Direct** uses opening price and floor, TBR gain, scan counters and observation type. The menu version adds quoted label gains, missing rights, debt, proposal counts and the gap to a sitewise relaxation.
* **Temporal** adds exact rooted nearest-neighbor exchange profiles of the initial and TBR witnesses. The menu adds the conditional challenger shape at its quoted price. The profiles use four-state Sankoff messages from both sides of each edge, including the reference above the root. Features track fresh improving clades, movements between proposed and realized clades, overlaps, the participation ratio of the gain Gram matrix and compensation between sites. The sum of best sitewise replies is only a feature. Different sites may need incompatible swaps.
* **Spectral** predicts residuals of the founder-weighted temporal ridge fit. Each row has degree-normalized incidence on positive, negative and raw-zero coordinates. The second kernel uses off-diagonal products. For standardized vectors the kernel is proportional to \(((x^Ty)^2-\sum_j x_j^2 y_j^2)/2\). The centered sum of both kernels is diagonalized in founder-weighted coordinates and ridge filtered. This uses a small matrix on training examples without materializing the pair-product features. We tested the full correction, one-quarter strength, and one-quarter with each old six-target residual vector permuted among blocks of eight old founders ordered by opening price within group. Component outputs use the same joint fit.
* The main policies buy the 16 highest predicted eight-job savings in the base cohort, four in the stress cohort. The uniform control orders by a frozen seed and founder hash. The registered survival policy uses temporal survival. The unrestricted alternatives buy all, none, or only positive temporal forecasts. Other frozen outputs cover four- and six-job gains, changes in verified floor and incremental work.

Every purchase is charged under 56M units, including unused alternatives, acquisition, verification and rejected attempts. Each policy prepays 1.25M per case for prediction. Time is converted at 12.5M units per CPU second. The allowance of eight CPU seconds exceeds the 2.681 measured for both fitting and forecasting. The conditional proposal costs at most 2.383M per case. Every purchase pays this cost once, and menu-based refusals also pay it. The panel retains room for the planned charges and records incomplete trajectories at their last published result. All 400 primary paid endpoints and 1,600 frozen invoices reconcile with the separate physical audit.

## Registered comparison

Savings are TBR8 price minus policy price. A positive value favors racing. The work column charges the whole menu-based policy over 64 cases. The last column changes only the observations on the 16 paired founders and uses four purchases.

| Selection | Early saving | Menu saving | Menu lower change | Menu work, billions | Stress menu saving |
|---|---:|---:|---:|---:|---:|
| Direct | −5 | 7 | 1 | 2.408 | 8 |
| Temporal | 7 | 18 | 18 | 2.416 | 10 |
| Full spectral | 5 | 6 | 18 | 2.410 | 8 |
| Quarter spectral | 5 | 18 | 18 | 2.416 | 8 |
| Shuffled quarter | 4 | 18 | 18 | 2.413 | 5 |
| Uniform | 1 | 1 | 0 | 2.410 | 0 |
| Temporal survival | 9 | 11 | 0 | 2.402 | 5 |
| Positive temporal | 13 | 14 | 18 | 2.559 | 8 |
| Always | 20 | 20 | 19 | 2.739 | 13 |
| Never | 0 | 0 | 0 | 2.306 | 0 |

Without paying for the menu, never costs 2.234B and yields 18,797 over 12,948. Menu quarter yields 18,779 over 12,966, at most 46.053M on a case, 511 of 512 requested jobs and 64 retained lower owners. Its 18 points come from three improvements and two losses. Replacing the race with a simple chart merge on those 16 cases loses eight versus TBR8. The active cursors recover 26 versus that merge, four wins and zero losses, paired interval [2, 61]. The +18 in verified floor comes from one case, test-026, and disappears against the longer TBR12 control.

The [paired comparisons](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/comparisons.tsv) use 5,000 bootstrap resamples of whole founders, holding choices fixed. Menu quarter saved 11 [−4, 31] against direct, 17 [−16, 57] against the hash draw and 18 [−8, 55] against never. It changed two purchases relative to temporal and four relative to shuffle with zero price or floor effect. Exact dynamic programming over all size-16 subsets puts the mean uniform gain at five. A uniform draw saves at least 18 with probability 0.106. The feasible best hindsight gain is 52. This quantifies selection uncertainty, without any validation of a spectral edge.

## What survives and why

The [physical trace](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/uptake.tsv) reprices both admitted sources, every branch offer admitted and settled in the cursor logs, every published race slice and each final tree. Of 64 label admissions, 14 changed the quoted clade set but together saved only two additional price points. The TBR opened first 53 times. In 18 of those contests the label subsequently won the third slice. The 18 trajectories had a combined deficit of 21 at job four, a lead of 24 at job six and a lead of 25 at job eight. The other 35 ended 12 behind. Survival is a post-purchase outcome and these subgroups are descriptive.

Two [paid trajectories](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/follow.tsv) show how the sign can reverse. On test-029 the TBR opened at 377 and the label at 378. Their probes reached 355 and 354 respectively. Both racing and an ordinary merged search stood at 354 through job four. Racing carried two private label clades into the final witness, reached 343 at job six and 340 at job eight. The ordinary merge ended at 354. Even TBR24 stopped at 352 after 22 jobs. On test-060 the label opened one better and won its probe comparison 436 to 441, then stalled at 436 while TBR8 continued down to 431. Forecasting only the next cursor would classify both as successes.

An improving exchange from the label is private here if its new rooted clade is absent from both the TBR tree and the TBR set of improving adjacent replies. There were 234 such case–clade pairs. Forty appeared in a label probe offer and 23 appeared in the terminal winner. Six also appeared in a TBR probe, so clade overlap alone cannot establish provenance. Among displaced survivors 16 of 72 private clades reached the final witness, compared with three of 129 among displaced stops. Count and preserve the available responses separately from their realized uptake.

| Base menu predictor | Survival AUC | Displaced AUC | Brier | Strict gain AUC | Gain MAE |
|---|---:|---:|---:|---:|---:|
| Direct | .792 | .789 | .181 | .394 | 2.005 |
| Temporal | .674 | .694 | .243 | .389 | 2.103 |
| Full spectral | .671 | .686 | .255 | .394 | 2.361 |
| Quarter spectral | .682 | .698 | .243 | .389 | 2.133 |
| Shuffled quarter | .666 | .673 | .246 | .382 | 2.148 |

The [spectral residual audit](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/residual.tsv) computes the untruncated squared error reduction \(2r^Ts-s^Ts\) for held temporal error \(r\) and correction \(s\). Using the base menu, the incidence part alone adds 0.252 on survival, but the pair interaction alone loses 1.282. For final savings the interaction points against the residual and loses 96.14. A component score uses the same fitted dual coefficients, so this is a directional diagnostic. On the multiallelic cases direct survival AUC reaches .733, versus .433 for temporal. Six of sixteen founder pairs switch survival status. Direct gets five signs right, but absolute change error .421 exceeds the .375 of predicting no change.

An exploratory quota ordered by the already frozen **direct survival** output captures 12 survivors. It saves 27 against TBR8, 20 [4, 42] more than the direct savings ranking and captures all 19 verified floor points. This selector was examined after the outcomes. It needs a new prospective test. A natural next target is the joint distribution of surviving a probe and later beating an extended incumbent, with the payoff conditional on survival estimated separately. The contrast should charge the best feasible fallback on every refusal.

## Exploratory longer fallback

We reused the exact [frozen votes](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/decisions.tsv) and the separate [paid 24-job control](../../../ogi-phylo-results/atg-futures.nXwQj86H/rights/extended/grade.json). Whenever the policy declines a purchase, it now spends up to 12 or 24 jobs on the incumbent. Buyers still pay for both witnesses and eight racing jobs. The table shows base totals and savings versus granting every TBR the corresponding longer horizon. Raw incumbent costs exclude both menu and forecast fees. Every selective policy pays both.

| TBR grant | Selection | Price | Lower | Work, billions | Saving and paired interval |
|---|---|---:|---:|---:|---:|
| 12 | All TBR | 18,772 | 12,966 | 2.382 | 0 |
| 12 | Menu quarter | 18,761 | 12,966 | 2.577 | 11 [−14, 43] |
| 12 | Direct survival, exploratory | 18,748 | 12,967 | 2.605 | 24 [−4, 59] |
| 24 | All TBR | 18,759 | 12,966 | 2.613 | 0 |
| 24 | Menu direct | 18,753 | 12,967 | 2.757 | 6 [−17, 37] |
| 24 | Menu temporal | 18,747 | 12,966 | 2.765 | 12 [−13, 45] |
| 24 | Menu full spectral | 18,757 | 12,966 | 2.759 | 2 [−12, 19] |
| 24 | Menu quarter | 18,747 | 12,966 | 2.760 | 12 [−13, 45] |
| 24 | Menu shuffled quarter | 18,753 | 12,966 | 2.763 | 6 [−25, 41] |
| 24 | Uniform with menu charged | 18,771 | 12,966 | 2.760 | −12 [−36, 11] |
| 24 | Direct survival, exploratory | 18,743 | 12,967 | 2.766 | 16 [−11, 51] |

Only 30/64 TBR24 runs exhausted the full job grant. The figures use their actual capped endpoints. On the stress cohort, menu quarter saves five versus all TBR24, with the same aggregate lower and 42.05M additional work. The [full breakdown](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/long.tsv) also shows the cost difference against a control that unnecessarily buys the same menu and predictor. For base menu quarter this is −4.48M versus a raw premium of 147.46M. The premium is the relevant cost of adopting this policy. The 12-point net saving is fragile. Removing test-029 alone leaves zero and reduces the exploratory direct-survival gain to four.

A [simple diagnostic](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/simple.tsv) helps explain why predicting survival can fail. The pre-admission quoted price gap alone has survival AUC .759. Projecting each side through its **single best coherent adjacent exchange** yields .830, including .834 on displaced challengers. The paired AUC difference interval [−.009, .157] still includes zero. Choosing by this projected margin loses 12 against TBR24 and three against TBR8, despite 11 of the 16 label cursors surviving. The payoff from suppressing a competitor and the margin for winning a turn are different prediction targets.

## Reproduction

Run in the repository root with the archived sibling directories mounted at their original paths. The locked predictor verifies all feature and training sources. The remaining scripts consume the independent [physical replay](futures_rights.md), including the longer control, without launching or charging any extra solver calls.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
F=../ogi-phylo-results/atg-futures.nXwQj86H
python -B docs/atg/futures_race_test.py
for stage in lock grade metrics trace survival long simple
do
    python -B "docs/atg/futures_race_${stage}.py" "$F" --check || exit 1
done
sha256sum --quiet -c "$F/race/verified.sha256"
```

The [test log](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/replay.log) covers independent enumeration of internal states and adjacent exchanges with repeated multiallelic patterns, implicit versus explicit feature products, founder mass, rank ties, quotas, uncertainty, payer bounds and owner matching. Machine-readable outputs include [calibration](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/calibration.tsv), [fixed quota references](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/quota.tsv), [survival selection](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/target.tsv) and [the paired perturbations](../../../ogi-phylo-results/atg-futures.nXwQj86H/race/paired.tsv).
