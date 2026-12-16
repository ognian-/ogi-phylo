# Does sharing the donor help choose two trials?

[Decisions](../../../ogi-phylo-results/atg-response.ipIBLdJA/portfolio/choices.json) · [Decision lock](../../../ogi-phylo-results/atg-response.ipIBLdJA/portfolio/freeze.json) · [Runner](response_portfolio_run.py) · [Paired study](../../../ogi-phylo-results/atg-response.ipIBLdJA/portfolio/paired.tsv)

**Choosing two actions against the same possible donor saved 25 points over treating their outcomes as independent.** The rules made different selections on 36 of the 96 new founders. The shared rule won four times, lost zero times and tied 92 times. The paired 95% bootstrap interval for the total saving was [3, 58]. The shared model predicted 11.375 points in expectation across the 96 menus. Each founder had just one realized donor.

| Selection rule | Trials | Verified score total ↓ | Charged billions | CPU seconds |
|---|---:|---:|---:|---:|
| Cheapest immediate action | 96 | 31,806 | 1.691 | 148.08 |
| Two cheapest immediate actions | 192 | 31,676 | 3.319 | 287.92 |
| First two response classes | 180 | 31,643 | 3.336 | 286.52 |
| Best expected single action | 96 | 31,602 | 1.922 | 163.37 |
| Two best individual expectations | 180 | 31,561 | 3.385 | 287.16 |
| Best set under independent arrivals | 165 | 31,564 | 3.137 | 264.07 |
| Best set under a shared arrival | 156 | **31,539** | 2.958 | 251.30 |

On founder 018 both rules selected `0-split`. Pairing it with `cross` in place of `2-graft` saved 13 points. Founders 078, 083 and 085 supplied the other 3, 6 and 3 points. The result is sensitive to a few decisions. Against taking the best single forecast the shared rule spent 60 extra calls and saved 63 points [23, 110]. Against taking the top two individual forecasts it saved 22 points [3, 48] in 24 fewer calls. CPU sums prediction, solve and external replay. These are measurements on one synthetic family with a known producer. We did not price a full-menu oracle on these founders.

## Holding the individual forecasts fixed

A second action is useful when it improves on the first under a future that could actually occur. Two actions with good average performance can fail under exactly the same arrivals. The [pair selector](response_portfolio.py) tests the benefit of preserving their shared scenario index in the decision itself.

A separate cohort consists of 96 founders, seed 7719308. Their named observations and reference are distinct from the 120 scheduling founders and 1,224 earlier cases. Each action has a forecast final cost $C_{ra}$ under each of 50 hypothetical arrivals $r$ with probabilities $p_r$. The [four-step forecast](response_intervene.md) knows the donor law and refinement producer. It sees neither the realized donor nor any outcome on the new founders. Order by immediate price, prefer hold on ties, then use the published action order. Keep the first representative of each distinct response vector.

For any pair $a,b$ the shared forecast is

$$
\sum_r p_r\min(C_{ra}, C_{rb}).
$$

The independent control preserves each marginal distribution exactly and uses

$$
\sum_{r,s} p_r p_s\min(C_{ra}, C_{sb}).
$$

Evaluate all unordered pairs and all singletons. Minimize the corresponding expectation, rounding only the selection criterion to ten decimal places to settle floating-point ties. Prefer a single action on ties, then earlier representatives. For example, with two equally likely donors, let three actions cost (10,14), (10,14) and (14,10), each from a distinct topology class. The independent model assigns every pair the same expectation of 11. The shared calculation gives 12 for the first two and 10 for either complementary pair. [Unit tests](response_portfolio_test.py) cover this case and redundant actions.

Controls are the cheapest immediate action, the first two in current quote order, the first two distinct response classes, the best expected single action, and the two representatives with the lowest expected costs individually. Each forecast of the latter two pays the full time for computing both pair rules as well. This deliberately keeps their forecasting costs fixed across comparisons.

## What was measured

[One frozen request list](../../../ogi-phylo-results/atg-response.ipIBLdJA/portfolio/dispatch.json) contains 309 distinct actions. Each policy requested one or two per founder. Only requested actions ran. A repeated request for the identical action on the same input was executed once, and every policy paid for it. No comparison to an unevaluated menu optimum is possible here.

The resource policy charges [native branch work](response_work.py) plus forecast and independent replay CPU at the [main study tariff](response_schedule_lock.py) of 12.5 million units per second. It reserves 16 million native units and four seconds of external replay per branch. No policy can reserve over 150 million units per founder. The common menu is given. The launch rule does not read branch outcomes. We report the best independently checked witness of each requested set. Statistics use 5,000 whole-founder bootstrap resamples with seed 13912. The locked comparison is the independent model minus the joint model. Other comparisons are descriptive.

The first run failed its timing check. Thirteen external replays exceeded four CPU seconds. A further attempt was stopped during a second period of host throttling. Both attempts remain in the archive under `overrun` and `throttled`. We kept the decision lock, forecast charges and every resource limit fixed. The runner's only source change was a lint rewrite of the output dictionary literal. The [analysis](response_portfolio_grade.py) compares both complete dispatches and requires identical best witness hashes and upper and lower endpoints for all 309 actions before reporting the repeat. This checks that the machine slowdown did not select a different set of actions or favor a different outcome.

## Reproduction

Run from the checkout with Python, NumPy, SciPy and the companion archive. The first command recomputes choices from the prefixes and checks the stored lock, allowing for timing variability. The other commands reconstruct recorded calls and scores, then verify every table. Choose CPU IDs permitted by the local system.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-response.ipIBLdJA
python3 -B docs/atg/response_portfolio.py "$Q" check --workers 2
python3 -B docs/atg/response_portfolio_run.py "$Q" --cpus 4,5,6 --check
python3 -B docs/atg/response_portfolio_grade.py "$Q" --check
~~~

To run a new experiment use a sibling archive with the main study's `fresh` directory. From a new `portfolio` path run `prepare` and then `lock` in place of `check`, followed by the last two scripts without `--check`. The output timings and dispatch digests will vary.
