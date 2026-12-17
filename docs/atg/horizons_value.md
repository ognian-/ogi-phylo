# What can another slice earn over the published chart?

**Forecasts detected when improvement was likely. Choosing between two promising cursors was harder.** At the short review the nonlinear model picked 58 of 66 strictly better actions across both possible prefixes on 64 new base founders. At the long review it picked 54 of 83. The native policy with review earned one point over staying on the cheaper cursor at the short cap and lost nine at the longer cap. Neither result establishes a policy advantage. A one-point early stopping threshold was too aggressive.

## A paid, shared incumbent

The [registered design](horizons_value_plan.json) covers seed 7719467. There are 64 new founder templates and 16 paired controls containing four additional balanced four-state columns. Each subject has both horizons and a separate verified control buying only the TBR option. Neither repeated trajectories nor paired controls provide independent new founders. All 80 observation hashes are absent from training.

Each digit in a schedule buys a two-job slice on that physical cursor. The chart may retain earlier productions and recombine across both cursors. A policy observes only the shared incumbent and local evidence available **before** its terminal proof calls. The prefixes below are separately charged native executions at the same cap as their continuations.

| Per-founder cap | Common probe | Review | Requested tail after review | Incumbent-only control |
|---|---|---|---|---|
| 56M | 01 | 010 or 011 | 0 or 1 | TBR24 |
| 88M | 01 | 01000 or 01111 | 000 or 111 | TBR32 |

The panel purchased all four continuations, the three early stops and the TBR control at each cap. A policy pays only for its selected route, including the complete prefix. It cannot combine a stop's terminal proof with a continuation's tree. All 480 paid decision checkpoints were available. On long base test-038 a different regional grant made the explicit 01000 stop cost 253,707 extra pre-proof units. [Both continuations](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/panel/long/regional.tsv) retained the same prefix prices, cursor and chart identities. Both remained at 290. The study retains the actual bills and measures extra spending relative to the explicit stop. The native policy selected 01111 there.

## A two-part forecast

For current published chart price \(B\), action \(a\) and horizon \(h\) let \(G_{a,h}=\max(0,B-B_{a,h})\). Estimate

\[
  V_{a,h}=P(G_{a,h}>0\mid X)\ E[G_{a,h}\mid G_{a,h}>0,X].
\]

A cursor can improve locally and earn zero on this target. Each label uses the last available paid chart within its requested horizon. Exhausted runs retain their published results. The [training code](horizons_value_fit.py) deduplicates common prefixes within an acquisition when action and requested horizon coincide, checking identical labels. It uses both earlier Futures acquisitions and both Reversals clocks. Repeated paid prefixes contribute distinct training rows. The longest grid point has only 16 base founders and their 16 paired controls, with two actions each.

| Additional jobs | 2 | 4 | 6 | 12 |
|---|---:|---:|---:|---:|
| Historical action labels | 1,696 | 928 | 320 | 64 |
| Strict improvements | 612 | 489 | 175 | 60 |

The [native table](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/native.txt) uses 27 inputs. They are an intercept, arm index, published price, both local prices relative to that price, both ages since the last slice, and each arm's latest two jobs in order. Each job contributes gain, strict and open repair counts, quotes and debit. For each of the two targets the estimator fits standardized ridge regression with penalty 128, then a separate residual fit at each horizon with penalty 96. Positive size uses only improvements. Predictions clip probability to [0,1] and size to nonnegative values. The controller multiplies integer millionths, breaking ties by local price and then arm zero. Incomplete probes use price and cannot trigger stopping.

The [offline variant](horizons_value_policy.py) uses a Gaussian kernel with bandwidth determined by the 25th-nearest historical example at the requested horizon and a minimum squared-distance scale of 0.5. Its features include log magnitudes, explicit ties to the incumbent and recent job gains. It estimates the two conditional moments and expected additional search work. The rate control subtracts one price point per 10M expected units. Separate controls use only probability, only size, the four-job forecast at every horizon or reversed recent job order. The full model and price-and-gains control reuse the older frozen coefficients.

The [scoring program](horizons_value_open.py) reads only the prefix through its last search and stops parsing there. Physical greedy lookahead prices up to four successive NNI improvements from each cursor. The [short](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/short/choices.json) and [long](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/long/choices.json) votes were sealed before joining any continuation outcomes. All policies pay the entire 4M planning reserve, even on ties and early stops. In a running Python worker, loading the estimators plus scoring both visited checkpoints cost at most 2,945,094 units across these rules at 12.5M units per CPU second. That includes all simultaneous comparison scores. The separate directed control has its own planning log. These charges assume a resident worker, excluding interpreter startup and research-only evaluation.

## Strict comparisons

Rows below are sums over **64 base founders**. The first number is the verified tree score, the second is the separately verified lower bound. Work is in billions of paid units, including acquisition, failed calls, search, terminal proofs and reserve. Matched savings compare against TBR at the smaller realized bill per founder. Each side keeps only checkpoints and proof verdicts already published by then. This retrospective comparison cannot simulate rerunning the algorithm under a changed grant.

| Rule | 56M tree / lower | Work | Matched saving | 88M tree / lower | Work | Matched saving |
|---|---:|---:|---:|---:|---:|---:|
| TBR only | 18,984 / 13,817 | 2.796 | 0 | 18,947 / 13,816 | 3.770 | 0 |
| Stop at 01 | 19,264 / 13,816 | 2.180 | −119 | 19,264 / 13,816 | 2.180 | −115 |
| Price fixed | 19,033 / 13,818 | 2.806 | −46 | 18,881 / 13,817 | 3.979 | −1 |
| Price and gains fixed | 19,041 / 13,817 | 2.819 | −59 | 18,904 / 13,816 | 3.967 | −12 |
| Greedy four fixed | 19,030 / 13,818 | 2.813 | −45 | 18,866 / 13,816 | 3.996 | +2 |
| Probability only fixed | 19,043 / 13,818 | 2.826 | −59 | 18,870 / 13,819 | 4.002 | +7 |
| Native fixed | 19,043 / 13,818 | 2.826 | −59 | 18,890 / 13,816 | 3.987 | +1 |
| Native review | 19,032 / 13,818 | 2.928 | −59 | 18,890 / 13,816 | 3.993 | +1 |
| Native review and stop | 19,060 / 13,817 | 2.769 | −84 | 18,894 / 13,816 | 3.933 | +3 |
| Kernel review | 19,022 / 13,818 | 2.930 | −52 | 18,888 / 13,817 | 3.988 | −7 |

* The primary native review comparison against price fixed gives +1 [−16, 18] short and −9 [−30, 13] long. At matched bills the differences are −9 and −12. The kernel review earns +11 [−3, 29] short, falling to +1 matched. The intervals use 5,000 paired whole-founder resamples and are unadjusted.
* Native review changed 25 short base decisions and saved 11 over its own commitment. It changed one long decision with no saving. Forcing a switch in all cases lost 25 and 52 respectively against native commitment. Against TBR32, the apparent long benefit of greedy four is +81 [29, 136] at the same cap, accompanied by 226.7M more work. Matched savings are +2 [−37, 40].
* On the 16 paired four-state controls, TBR earned 5,752 short and 5,725 long. Greedy four gave 5,762 and 5,728. Native review gave 5,775 and 5,739. Kernel review gave 5,776 and 5,736. No tested improvement on the base group warrants extrapolation to these controls.

See the [short totals](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/short/totals.tsv), [long totals](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/long/totals.tsv), [short paired comparisons](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/short/pairs.tsv) and [long paired comparisons](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/long/pairs.tsv). Each folder also includes the retained proof and tree paths in `routes.tsv`. Independent [native reconciliation](horizons_value_native.py) reproduced all 320 decision events in the 160 live threshold runs and both endpoints, physical cursor histories and terminal source and tree bytes. Those live bills differed from the forced rows by +131 short and +321 long units summed over both groups.

## When a good breakthrough estimate fails to pick the better cursor

At each stage compare both paid continuations of every available prefix. The following base results report native out-of-sample probability and gain diagnostics. The two review rows each include 128 decision points from both possible first actions on 64 founders. Strict comparisons exclude actual tied outcomes and award half for a prediction tie.

| Decision | Jobs ahead | Actual positive fraction | Predicted | Brier | AUC | Conditional size MAE | Correct strict choices |
|---|---:|---:|---:|---:|---:|---:|---:|
| 01 short | 2 | .594 | .567 | .195 | .758 | 1.616 | 36 / 44 |
| 01 short | 4 | .633 | .635 | .186 | .762 | 2.339 | 32 / 47 |
| Review short | 2 | .297 | .338 | .154 | .837 | 1.237 | 53 / 66 |
| 01 long | 6 | .664 | .604 | .196 | .730 | 2.903 | 30 / 49 |
| 01 long | 12 | .914 | .897 | .069 | .789 | 3.175 | 27 / 49 |
| Review long | 6 | .469 | .437 | .222 | .714 | 2.393 | 56 / 83 |

The [short](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/short/scores_by_stage.tsv) and [long](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/long/scores_by_stage.tsv) diagnostics include fixed work windows and controls that ignore horizon. Each folder contains a separate `reliability.tsv` with calibration by probability bin. On 128 base actions at 01 with 12 jobs requested, realized mean gains at an additional 8, 16, 24 and 40M pre-proof work were 0, 2.21, 3.55 and 5.60. The kernel predicted 0, 2.30, 3.31 and 5.21. Published gains can arrive in large steps.

For paired gain errors \(e_0,e_1\), the exact identity

\[
(e_0^2+e_1^2)/2=((e_0+e_1)/2)^2+((e_1-e_0)/2)^2
\]

distinguishes prediction of common progress from prediction of the contrast that drives decisions. Against a historical horizon mean, the kernel reduced **short review contrast MSE** by 0.33 [0.17, 0.51], with breakthrough AUC .853 and 58 of 66 strict choices correct. At long review, the same method reduced shared MSE by 0.78 [0.48, 1.07], yet its contrast reduction was just 0.04 [−0.31, 0.40]. A useful forecast of common progress can still leave the action unresolved. See [the error decomposition](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/error.tsv).

All 80 subjects matched at the probes across clocks. Both committed trajectories agreed through eight jobs on 45 base and 11 paired controls. Six base and two four-state subjects had strict commitment reversals, including six within that matching subset. On these eight reversals, the native forecast chose both winners zero times and the kernel chose both once. [The cross-clock table](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/revisions.tsv) includes every subject.

An [exploratory comparison on the same review histories](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/fork.tsv) removes differences in the first decision. Against choosing the cheaper cursor on each of the 128 short base reviews, the kernel changed 24 choices. Seven were wins and none losses, for +22 [7, 41]. This used 133.7M extra work and left just +3 [0, 9] at matched bills. Against greedy lookahead the gain was +5 [−7, 18], becoming −1 matched. On long base reviews the contrast against price deteriorated to +13 [−24, 53] and −32 matched. These totals count both paid histories for each founder and resample them together. They describe the second decision in isolation. A deployable policy reaches only one of those two histories.

## Exploratory follow-up

The registered threshold stops when neither predicted return exceeds one point. No subject stopped at 01. Among short base reviews it stopped 44 times, saving 159.3M against native review and sacrificing 28 [11, 48] points and one lower-bound point. At long base it stopped six times, saving 60.0M and sacrificing four points. **Low expected improvement alone left useful continuations unpurchased.**

[After grading](horizons_value_guard.py), we tested a smaller threshold of half a point and a physical veto. Continue if a four-step greedy NNI trajectory from either paid cursor beats the published incumbent. At half a point alone, short base stopped 21 times and lost three points on two founders. Adding the veto retained 18 stops and saved 46,956,245 units using actual native stop and review receipts. It preserved both verified endpoints on every subject. The remaining groups offered two short four-state stops and one long base stop, saving 463,094 and 4,844,458 units respectively, also without a lost endpoint. These are exploratory selections among [15 gates](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/guards.tsv). Each selected row bears its complete reserve. These results require independent replication.

A [paired pilot](horizons_value_paired.py) directly regressed the difference in gains or its sign on 960 matched historical forks. Regressing the sign and reviewing gives 19,021 over 13,819 on short base, earning 12 [−2, 28] versus price. It loses seven on long base. Regressing the difference itself gives +8 short with review and +7 long on commitment. [The pilot](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/paired.tsv) reuses already purchased paths for diagnosis. Its design followed outcome inspection and has no separate live dispatch timing. A future holdout should retain the two-part return for stopping and fit the paired contrast specifically for choosing which cursor to pursue.

## Recheck

From the repository root run `PATH=/tmp/larch-atg/env/bin:$PATH bash docs/atg/horizons_value.sh`. The [script](horizons_value.sh) refits the historical tables, reconstructs all prefix-only forecasts, verifies hashes and bills, checks the independent live threshold executions and recomputes the exploratory analyses. It reuses the archived paid receipts. The [tests](horizons_value_test.py) cover feature order, clipping, integer multiplication, ties, stopping, poisoning unobserved suffixes, budget cutoffs and the paired error split. To use the native token with an existing two-cursor shared-grammar command, set `--cursor-horizon "$(cat "$H/value/native.txt")"` with `H` pointing to the acquisition root. The panel used two jobs per slice and four rounds with `--cursor-review 1` or eight rounds with `--cursor-review 3`. Omit `--cursor-stop` to keep reviewing without voluntary stopping.
