# U29 · What changes when an empty search gives up its slot?

**At 108 calls, the history scheduler certified the minimum score in all 24 windows when it stopped repeating known-empty physical searches.** The original scheduler certified 22. The two new certificates both came from d4. They required more charged work. Under a common work cap the two schedulers each certified 22 scores and 21 winner counts.

All eight variants found an optimal tree in every window at every reported checkpoint. What differed was how much they could prove and how many distinct winners they constructed.

## Follow-up design

This is a retrospective check of the [U29 pilot](../tests/topology_family/u29_protocol.txt). The original actions and the development set stay fixed. All reported comparisons use the same 24 eight-block windows from d1, d2, d3, d4, d6 and d10, two windows on each of two starts. Each window has its own exterior and 135,135 binary resolutions. Counts describe the chosen windows. Multiple windows can describe overlapping sets of full trees.

Each call reserves 1,024 vector joins. In every 12 calls the first six must be physical search (P), proof partition (B) and grammar update (G), twice in order. The last six are flexible. Greedy uses the latest observed gain and cost of each action. History uses totals from 16 development windows on d5, d7, d8 and d9, grouped by the incoming score gap of 0, 1 or at least 2. Both keep the pilot's gain formula. A tie favors the less visited action, then the least recent and finally P, B, G in order.

The [driver](../tests/topology_family/u29_guard.py) crosses two changes on each scheduler.

* **Exact rates.** The pilot multiplies gain by 1,024, divides by charged work and rounds down. The comparison keeps the exact fraction and retains the pilot's minimum denominator of one for an empty call. At zero gap, the [training history](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/unified/pilot/u29-history.tsv) gives P 8 units of gain for 53,912 of work and G 7 for 363,272. Both integer rates are zero. The exact rate favors P.
* **Guard.** A P call that spends zero has exhausted its proposals. Until the proof or grammar commits a new version, the physical search has no new donor, incumbent or projected hole to inspect. On flexible turns only, exclude that P action and choose between B and G. The first empty call and every mandatory call still consume their slots. Even a positive P call can exhaust its proposals. The guard waits for an observed empty call.

The [action trace](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/unified/guard/u29-guard-actions.tsv) includes pre-call versions, estimates, rates and the preferred and executed actions. In a separate replay after all decisions for a window, the checker attempts each displaced P call on a copy. Every such call must return the same reading and charge zero. A displaced action frees a slot for a different call, which may spend substantial work.

## What earned the certificates?

The table gives the number of windows with a certified score or count and the sum of the remaining score deficits. Each deficit is the enumerated optimum minus the certified lower bound. Every column uses the full call allowance.

| History schedule | Calls per window | Charged joins | Scores certified | Deficit | Counts certified |
|---|---:|---:|---:|---:|---:|
| Original | 12 | 124,442 | 7 | 355 | 6 |
| Exact with guard | 12 | 157,062 | 10 | 190 | 9 |
| Original | 36 | 339,067 | 14 | 123 | 11 |
| Exact with guard | 36 | 423,537 | 18 | 52 | 15 |
| Original | 108 | 1,065,448 | 22 | 16 | 21 |
| Exact with guard | 108 | 1,165,152 | 24 | 0 | 22 |

With the guard fixed either on or off, changing the rate precision left all five outcome fields unchanged in each window at every quota and debit checkpoint. It did change the work. Without the guard, exact rates switched 478 history slots from G to P. The number of empty flexible calls rose from 607 to 1,071 out of 1,296. Charges fell to 712,416 joins, with the same conditional outcomes as the original history scheduler at 108 calls. Repeating an empty action can save work when the alternative adds no useful certificate.

With the guard, exact history redirected 643 flexible choices. Every suppressed P call was independently checked to be empty. The resulting schedule still made 414 empty flexible calls because a new version can allow a fresh attempt that finds nothing. It made 651 B calls, up from 569 without the guard.

At 108 calls the guard closed deficits of seven and nine on `d4-founder-1` and `d4-cold-1`. Both windows have a unique optimum. The latter gained a count certificate. The former still had 723 excess candidates. On `d2-cold-2` the history schedule constructed 944 of 945 winners, with 108 excess candidates. These were its only two open counts. Greedy with or without the guard constructed all 945 winners there.

For greedy, the guard left the full-quota results unchanged. At 108 calls both versions certified 23 scores and 22 counts and constructed every optimum. Guarding increased the charge from 1,152,346 to 1,240,900 joins.

## Matching work

| Schedule at the 108-call cap | Charged joins | Scores certified | Deficit | Counts certified | Missing winners |
|---|---:|---:|---:|---:|---:|
| History, original | 689,456 | 22 | 16 | 21 | 98 |
| History, exact with guard | 687,374 | 22 | 10 | 21 | 98 |
| Greedy, original | 684,838 | 22 | 9 | 18 | 0 |
| Greedy, exact with guard | 684,894 | 22 | 10 | 18 | 0 |

The d4 deficits for exact guarded history fell to six and four under the matched cap. Greedy lost one unit of lower bound on `d4-cold-1`. This small result supports keeping the guard as a scheduling option where the number of calls is scarce. It gives little evidence of a general efficiency gain at fixed work.

## Accounting and replay

At each limit, the quota comparison uses all 12, 36 or 108 calls. The debit comparison caps every schedule in that window at the minimum work reached by the original five policies and the eight follow-up schedules. It keeps the latest complete call at or below that cap and within the nominal call limit. Including the new schedules lowers 28 of the 72 original caps. These retrospective caps never direct a decision. A common cap allows different realized charges, especially when the next proof partition must be priced whole.

The [checkpoints](A29-B29/u29-guard-checkpoints.tsv) retain the actual number of calls, charged work, score, certified floor, remaining strict and non-strict volume, known named winners and the selected tree. The [summary](A29-B29/u29-guard.tsv) records the excess of the non-strict volume over the exact optimum count. A score certificate needs equal floor and score. A count certificate needs equality between constructed support at the incumbent and remaining non-strict volume. The summaries add per-window diagnostics. A missing winner in two overlapping windows can contribute twice.

The driver first verifies the pilot inputs by SHA-256. It reconstructs the development rates and exactly replays the original greedy and history action choices, gains, charges and readings. The checker enumerates all resolutions after scheduling each window. It audited 1,152 checkpoints across both budget definitions, including every earlier checkpoint chosen by the debit cap, and grafted and rescored each champion with the original tips and reference.

~~~bash
u="$data/larch3-A29-B29.mhdFDpuN/unified"
python3 -B tests/topology_family/u29_guard.py "$new/guard" "$data" "$u/pilot"
for file in u29-guard.tsv u29-guard-actions.tsv u29-guard-checkpoints.tsv
do
    cmp "$new/guard/$file" "$u/guard/$file"
done
~~~

Use a fresh output directory name. The separate [timing file](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/unified/guard/timing.tsv) records online wall and process times and the cumulative process memory peak. Timing excludes window construction and the offline replay and varies by machine.
