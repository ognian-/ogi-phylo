# When to buy a second position and when to return to it

**The primary test found no effect.** The previous price-and-gains model kept its original decision on all 64 new base founders. The full model recovered ten points by returning to the other position on the short base trial. Its returns changed sign at the longer horizon. Both models run inside Larch3, with shared productions and separate physical cursors.

[Protocol](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/plan.json) · [Decision inputs](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/lock.json) · [Short outcomes](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/summary.tsv) · [Long outcomes](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/long/summary.tsv) · [Paid interventions](reversals_panel.md)

## Before admission

Does the alternative pay for itself relative to continuing the incumbent? Fit a [ridge regression](reversals_steer_open.py) on 128 base pairs from seeds 7719464 and 7719465. The response is the verified terminal tree saving of the old price-and-gains commitment over TBR24. The 16 features come from the opening, TBR scan and label proposals. Center and scale on the old cohort, clip at six standard deviations and use penalty 64. Freeze the [votes](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/votes.tsv) before joining any fresh outcomes. A second rule uses the old survival model. A third permutes old training responses. The random quota uses a deterministic hash.

Each policy buys 16 challengers out of 64 base founders on seed 7719466. A decline continues TBR24. Of the 64 purchases available, 22 would have earned a strictly better terminal tree. The [ranking](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/ranking.tsv) uses this binary event for AUC. The saving includes every gain and loss, including unchanged scores. Intervals are descriptive 95% resamples of 5,000 whole-founder draws, paired across rules.

| Buy by | AUC | Profitable purchases | Saving vs TBR24 | Work, billions |
|---|---:|---:|---:|---:|
| Predicted profit | .589 | 8 | 11 [−20, 38] | 2.858 |
| Predicted survival | .647 | 7 | 14 [−3, 34] | 2.869 |
| Permuted profit | .488 | 5 | −1 [−27, 23] | 2.879 |
| Uniform | .429 | 4 | 0 [−12, 11] | 2.872 |

Taking all 27 positive profit estimates saved 13 [−20, 42]. Buying all 64 saved 28 [−24, 80]. In the four-state stress set the two learned quotas lost four and eleven respectively. There is no reliable evidence to change the admission rule. The experiment evaluates a cohort quota. The positive threshold also works on single arrivals.

## After two probes

Each digit represents a two-job slice in a common grammar. Positions 0 and 1 retain separate literals. All two-position schedules begin with 01. The [controller](../../src/larch3_joint.cpp) compares the most recent slice at each position. The inactive alternative keeps its last paid measurement. A positive signed forecast chooses 1, a negative one chooses 0. Ties or incomplete measurements fall back to the cheaper current local tree, with 0 winning a price tie. The [review calculation](reversals_steer_review.py) checks for identical physical and chart histories on both possible suffixes up to each decision. No branch receives the other branch's later result.

Use `--cursor-model TOKEN --slice-jobs 2 --rounds 4 --cursor-review 1` to reconsider after job six. Use `--rounds 8 --cursor-review 3` to reconsider after job ten. Omit `--cursor-review` to commit once. We retained the [two previous tokens](../../../ogi-phylo-results/atg-futures.nXwQj86H/tail/models.tsv). The local token reads price and two recent gains. The full token adds strict repairs, openings, quotes and debits. Four greedy NNI steps and local price provide separate controls. For the long control we used the [pre-dispatch amendment](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/panel/amendment.json) from 40 to 32 jobs to fit the 16-round limit.

| Full token | Founders | Fixed tree sum | Reviewed | Changed decisions | Saving vs fixed |
|---|---:|---:|---:|---:|---:|
| Eight jobs, base | 64 | 18,822 | 18,812 | 9 | 10 [1, 22] |
| Eight jobs, four-state | 16 | 5,910 | 5,896 | 3 | 14 [0, 35] |
| Sixteen jobs, base | 16 | 4,803 | 4,804 | 4 | −1 [−3, 0] |
| Sixteen jobs, four-state | 16 | 5,855 | 5,876 | 6 | −21 [−41, −5] |

Four of the nine short base changes helped and five tied. The full token still trailed greedy commitment by seven. The price, local and greedy rules each repeated their own initial choices in all four cohorts. That makes review ineffective for those features at the tested intervals. [Switch outcomes](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/returns.tsv) show how much a later change could have recovered conditional on each first decision. This comparison uses each selected path's entire bill. The 56M and 88M caps apply separately to each founder and policy. Stopped calls remain in the comparison.

Every route pays the full 4M planning reserve, even on a decline. The menu is separately charged on purchases. On declines the most expensive menu took 2,222,330 units. Forecast generation for 80 votes cost 881,326 units in total. The maximum measured cost of both decisions together was 1,843,318 on short and 1,771,349 on long. Either a declined menu or the two decisions fits alongside a 1.25M allowance for the opening predictor. This timing covers these rules only. The [spectral study](reversals_race.md) priced its features separately.

## Native execution

The [release driver](reversals_steer_release.py) ran the local token with ordinary receipts and the full token with [compact proofs](reversals_compact.md). Each of the 224 live calls matched its forced counterpart on cursor sequence, job count, terminal price, reference, alignment, grammar and witness bytes. The [audit](reversals_steer_grade.py) also checks signs and magnitudes at both decisions. The full token's verified bound can increase from the smaller receipt. The forced comparison isolates the same decisions with ordinary receipts. Totals include acquisition.

| Full token with review | Tree | Ordinary lower | Compact lower | Ordinary work, billions | Live compact work, billions |
|---|---:|---:|---:|---:|---:|
| [Short base](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/released/forecast-replay.tsv) | 18,812 | 13,197 | 13,469 | 2.959 | 2.923 |
| Short four-state | 5,896 | 3,987 | 4,053 | .756 | .751 |
| [Long base](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/steer/long/released/forecast-replay.tsv) | 4,804 | 3,429 | 3,491 | 1.028 | 1.019 |
| Long four-state | 5,876 | 3,987 | 4,053 | 1.003 | .999 |

The final local runs also matched the original lower owners' values. The earlier 80 short local trials form a separate implementation check. The preliminary 32 long local trials in `steer/long/live` predate the [regional fix](reversals_panel.md) and are excluded. All reported long comparisons use the replacement schedules. The live reruns test implementation fidelity on the same founders. They add no independent observations.

## Recheck

From the repository root with the archived numerical environment and sibling studies, run

~~~sh
set -e
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
F=$(realpath ../ogi-phylo-results/atg-reversals.kWiz1OWq)
python -B docs/atg/reversals_steer_open.py "$F" --check
for size in '' '--long'
do
  python -B docs/atg/reversals_steer_review.py "$F" --check $size
  python -B docs/atg/reversals_steer_grade.py "$F" --check $size
  python -B docs/atg/reversals_steer_release.py "$F" --check --cpus 0,1,6 $size
done
python -B docs/atg/reversals_steer_live.py "$F" --check --cpus 5,6
~~~
