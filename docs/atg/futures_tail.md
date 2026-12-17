# Which physical alternative earns the last four jobs?

**Simulating four improving moves saved 13 points on the first 64 founders and 20 on an independent 64.** A cheaper predictor using price and the two most recent gains saved 3 and 27. Much of the gain came from close decisions. Neither method yet has a reliable advantage over spending the entire budget on the existing winner.

[Native option](../../README.public.md) · [Initial study](../../../ogi-phylo-results/atg-futures.nXwQj86H/tail/protocol.json) · [Replication plan](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/rights/plan.json) · [Mixed policies](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/summary.tsv) · [Paired cases](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/benefit.tsv)

## An experiment inside one evolving grammar

A physical position, or cursor, identifies the local tree from which a search starts. One came from tree bisection and reconnection (TBR), the other from a donor chosen by its labels. Both can contribute productions to one mutable grammar. The chart can publish a better tree than either cursor. The [opening study](futures_rights.md) describes the construction. We split the steering problem in two.

1. Before buying the displaced challenger, can we justify the cost relative to more jobs for the incumbent?
2. Once we bought both, which position should receive the remaining jobs?

For the second question the first two slices visit positions 0 and 1, two jobs each. Force the remaining two slices to 0 (`0100`) or 1 (`0111`). The label is the difference of the *terminal published prices* in these two interventions. Every alternative pays the same prefix and its own continuation. Retain the best independent proof from any checkpoint it paid for. A stopped intervention keeps its last verified result. An oracle that sees both labels measures opportunity only.

The [native controller](../../src/larch3_joint.cpp) reads the post-probe local price and the two successive measurements of each of gain, strict quotes, open, quotes and debit. It subtracts position 1 from 0 and clips each of the eleven differences to ±1,000,000. Positive signed margin gives position 1 every remaining slice. Ties and incomplete probes use the cheaper position, favoring 0 on price ties. Signed integer weights, the absolute margin and a separate sign allow [independent replay](../../tools/larch3_joint_replay.py). No model participates in proof validation. The feature calculation uses observations available to the controller at the decision.

[Training](futures_tail_train.py) bought 160 forced paths on the previous cohort. The [fit](futures_tail_fit.py) used just 64 base pairs. We regress terminal gap minus current gap on standardized features with ridge penalty 32, then restore the current gap and quantize at one million. The smaller fit uses price and the two gains. A random sign on each training label supplies a placebo. These are [fixed tokens](../../../ogi-phylo-results/atg-futures.nXwQj86H/tail/models.tsv). With two cursors, `--slice-jobs 2` and `--rounds 4`, the smaller token can be tried with

~~~sh
--cursor-model v1,902859,581106,81588,-212230,0,0,0,0,0,0,0,0
~~~

Use this option on a joint command in place of a cursor plan or policy. There is no new default.

## Live trial and physical lookahead

On seed 7719464 we [ran the full predictor natively](futures_tail_live.py) alongside the two forced controls, 240 calls. These are the same 64 base and 16 paired four-state cases as the [purchase experiment](futures_race.md). They provide one test cohort. Each policy here pays the full 4M reserve inside a 56M ceiling. The [audit](futures_tail_grade.py) checked probe observations, margins, prefix work, later jobs and the chosen terminal source and witness bytes. All 80 matched. Three commissioning calls exposed an incorrectly serialized signed margin. We retained the diagnostic directory and reran the trial after fixing serialization, using the same fitted model. The commissioning calls are outside the measured policies.

| Decision on 64 base founders | Tree sum ↓ | Saving against price | Correct among 49 different outcomes | Mean absolute gap error |
|---|---:|---:|---:|---:|
| Current price | 18,777 | 0 | 37 | 3.59 |
| Full native model | 18,781 | −4 [−22, 18] | 30 | 2.81 |
| Price and gains | 18,774 | +3 [−13, 23] | 34 | 2.73 |
| Sign placebo | 18,797 | −20 | 32 | 2.79 |

[Results](../../../ogi-phylo-results/atg-futures.nXwQj86H/tail/summary.tsv) show why prediction error alone can mislead. The full model changed 13 choices, won two, lost nine and recovered one of eleven strict reversals. The cheaper local price left 35 points available. A predictor can improve numerical calibration and still sacrifice large wins.

For an exploratory [physical forecast](futures_tail_paths.py), read the two local witness files at the end of their respective probes. Score all adjacent nearest-neighbor interchanges (NNI) with packed four-state Fitch messages and the fixed reference. Accept the first minimum in deterministic order if it strictly improves the tree. Repeat up to four times. Compare final prices, breaking ties by current price. This simulation never imports the proposed tree or its productions. We cross-checked initial prices and one-step improvements against independent Sankoff messages. A slower control evaluated every two-step path, including uphill starts.

On the base group, one step and exhaustive two-step search each saved 7. Two greedy steps saved 10. Four saved 13 on seven switches, gaining 14 and losing 1. Eight gave the same decisions. On the 16 paired controls four steps **lost 5**. This [exploratory comparison](../../../ogi-phylo-results/atg-futures.nXwQj86H/tail/lookahead.tsv) motivates an independent test and does not price the offline survey as an online policy.

## Independent replication

Seed 7719465 supplies 64 new base founders and 16 matched four-state controls with the same scaffold. The extra columns recode one pattern. The two samples overlap in template. We fixed the [menu votes](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/race/lock.json), weights and [three trajectories per case](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/launch.json). We independently ran both forced continuations and up to 24 jobs for the incumbent. [Scoring](futures_hold_grade.py) selects the measured path from prefix information only. This is a paired policy evaluation. Only the full fitted rule in the earlier trial ran as a live model.

Each arm keeps its full 4M reserve. The 1.25M prior forecast allowance plus either the largest measured post-probe computation (611,056) or the largest declined menu fee (1,322,399) fits inside. Buyers pay the menu separately. Total work includes acquisition and proof costs. The intervals are descriptive 95% paired bootstrap intervals from 5,000 resamples of whole founders. Secondary comparisons have no multiplicity correction.

| Policy on the 64 base founders | Tree sum ↓ | Paid floors ↑ | Work, billions | Saving against both at price | Saving against TBR24 |
|---|---:|---:|---:|---:|---:|
| TBR24 | 18,853 | 12,841 | 2.885 | +22 | 0 |
| Both, choose by price | 18,875 | 12,840 | 2.891 | 0 | −22 |
| Both, four greedy steps | 18,855 | 12,839 | 2.906 | +20 [−10, 52] | −2 [−56, 56] |
| Both, full predictor | 18,856 | 12,839 | 2.929 | +19 [0, 42] | −3 [−52, 50] |
| Both, price and gains | 18,848 | 12,839 | 2.928 | +27 [4, 55] | +5 [−47, 60] |
| Direct survival quota, price | 18,840 | 12,841 | 2.860 | +35 | +13 [−19, 52] |
| Direct survival quota, four steps | 18,837 | 12,840 | 2.860 | +38 | +16 [−15, 54] |

The primary comparison switched ten choices, winning five and losing two. Four steps saved 6 [0, 18] on the paired controls through a single changed choice. The price-and-gains fit is promising but its positive interval applies to current price only. The direct quota buys the other position on the top quarter of the frozen survival estimates and otherwise continues the incumbent. Its four-step variant beat TBR24 on five founders and lost on six. One gain of 12 accounts for three quarters of its net advantage. On the paired controls it saved 11 [−9, 39]. Temporal, quarter-spectral and shuffled quotas with four steps each saved 9 base points against TBR24. Uniform lost 19.

The [opening estimate](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/survival.tsv) had AUC 0.748 for label survival, 0.720 for beating TBR24 with the two-position price rule, and 0.501 for the label position actually finishing better than its rival. These are three different labels. [Earlier results](futures_race.md) show that the profit signal is sensitive to cohort and comparator.

### Where we still lose value

[Retrospective attribution](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/attribution.tsv) splits by the absolute difference in cursor prices after probing. Opportunity is the total saving attainable by picking the better of the two forced outcomes on every case.

| Initial gap | First cohort cases | Opportunity | Four-step saving | Replication cases | Opportunity | Four-step saving |
|---|---:|---:|---:|---:|---:|---:|
| Tie | 5 | 7 | 7 | 7 | 10 | 3 |
| One | 6 | 4 | 4 | 8 | 9 | 7 |
| Two or more | 53 | 24 | 2 | 49 | 29 | 10 |

Four steps won 21 of the 30 available points in close decisions without a losing switch. **The larger gaps still held 53 of the 83 points available.** The lookahead recovered only 12 net there. The most useful future model would identify expensive-to-miss reversals in precisely this group. Fit the excess return after subtracting the short physical forecast. Use the actual forced terminal difference, separate gross savings and losses, and test whether the evolution of shared productions predicts the remaining errors. Treat the grouping as exploratory.

Finally, [smaller proof copies](futures_hold_retry.md) can be verified without changing the saved trees. [Combining](futures_hold_joint.py) only the receipts on each selected trajectory gives [12,840 → 13,170](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/joint.tsv) for the direct quota with four steps at 2.864B total work. TBR24 reaches 13,171 at 2.889B. These are post hoc sums over distinct inputs. No historical d1–d10 endpoint changes.

## Recheck

Run from the checkout using the environment in the [phase report](futures_results.md). The last command also requires the completed proof projection study.

~~~sh
F=$(realpath ../ogi-phylo-results/atg-futures.nXwQj86H)
for s in tail_train tail_fit tail_live tail_grade tail_paths hold_start hold_open hold_live hold_grade hold_diagnose hold_joint; do
  python -B "docs/atg/futures_${s}.py" "$F" --check || exit 1
done
~~~
