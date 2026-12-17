# When to spend another path visit

The cheapest opening delivered useful trees earliest on the new founders. The adaptive scheduler did better after a common continuation. Its eight-job advantage over large early visits was small enough to be uncertain. On the original ten DAGs the best eight-job total still came from large early visits.

## One live cursor

[Native implementation](../../src/larch3_plateau.cpp) · [Interface](../../README.public.md) · [Tests](../../tests/topology_certify/online_cli.py) · [Paired study](foundry_schedule.py) · [Audit](foundry_schedule_grade.py)

With `joint --shared-grammar --unguided --paths-after adaptive --path-work 5000000`, the first path gets up to 5M work units. When a producer menu starts, a path saving at least two permits an immediate repeat. After two consecutive path visits, or a weaker path response, an ordinary producer has priority. The most recent settled path gain of at least two cuts the next path grant to a fifth. A smaller gain restores the ceiling. The live cursor preserves unspent opportunities across slices. A snapshot restore starts a fresh controller. Logging exposes the prior path gain, position, ceiling and actual grant. The controller does not consult the other arms or future scores. The existing default is unchanged.

This is a fixed feedback rule. The separate [donor controller](foundry_control.py) chooses before jobs one and three on the [multi-policy panel](foundry_panel.md). That experiment also restarts the process after the second job. Do not mix the two experiments' nominally identical policies.

## Paired continuations

We purchased four schedules for each of the 64 new founder trees and each of the ten named input DAGs. For each of these 296 trajectories, the first four jobs run as two slices in one process. A second process imports the exact committed grammar and buys the same four-job continuation with early 5M paths. There are 592 native invocations and 592 external replays. All starts use the unaugmented source. No candidate donor is admitted. Fixed early places paths first, late places paths after five ordinary visits. An improving job can reset a menu before a late path ever runs.

Each verified checkpoint is charged for all cumulative work to that point, including imports, profile acquisition, chart updates, publication, producer work, proof attempts and native verification. External validation CPU is reported separately. The matched-work view takes the best completed checkpoint affordable within the allowance on that founder. The anytime column integrates saved score over all stopping budgets from zero through 64M, divided by 64M. For example, a further gain of 10 first published at 16M contributes 7.5. Unaffordable improvements receive zero credit. Both work views retrospectively price complete trajectories. Neither imposes a hard interruption inside a job.

### Fresh founders

[Totals and intervals](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/fresh/totals.tsv) · [Per-founder prices](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/fresh/cases.tsv) · [Paid jobs](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/fresh/jobs.tsv)

The four gain columns are sums over 64 inputs from 28,151. Larger is better. The final column is the median native work to save 20 on one founder. Every arm hit that target on every founder.

| First four jobs | Path visits | Gain at 4 | Gain at 8 | Gain at 64M | Anytime | Median work to 20 |
|---|---:|---:|---:|---:|---:|---:|
| Early 5M | 255 | **8,154** | 8,315 | 6,910 | 2,927.43 | 37.71M |
| Adaptive | 192 | 7,700 | **8,340** | 7,019 | 3,178.88 | 34.49M |
| Late 5M | 0 | 5,907 | 8,049 | 6,206 | 3,087.49 | **29.38M** |
| Early 1M | 251 | 7,722 | 8,254 | **7,061** | **3,540.54** | 31.29M |

Adaptive trailed early 5M by 454 after four jobs, then led by 25 after the common tail. At eight jobs it won 24, tied 26 and lost 14. The paired 95% resampling interval for the sum was [−34, 82]. At 64M its 109-point advantage had interval [−192, 535]. Its anytime advantage was 251 [212, 290]. Early 1M improved the anytime result over early 5M on 57 founders with seven ties and no losses, a gain of 613 [541, 679]. The intervals resample complete founders 5,000 times with seed 7719320, without multiplicity adjustment. Full-run work was 6.13B for adaptive, 6.01B for early 5M, 5.88B for late 5M and 5.81B for early 1M.

### Historical starts

[Setup and pilot](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/history/plan.json) · [Scores and clocks](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/history/cases.tsv) · [Totals](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/history/totals.tsv)

These are short runs on the named sources, with lower eight-job score preferred. Preliminary two-job diagnostics used d1, d4 and d10. The common tail recovered two known optima, d6 and d8. No tree record moved.

| Dataset | Start | Early 5M | Adaptive | Late 5M | Early 1M | Record |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 12,533 | 12,333 | 12,353 | 12,361 | 12,366 | 11,870 |
| d2 | 503 | 494 | 494 | 495 | 494 | 493 |
| d3 | 9,415 | 9,398 | 9,397 | 9,399 | 9,399 | 9,364 |
| d4 | 14,513 | 14,488 | 14,483 | 14,479 | 14,483 | 14,229 |
| d5 | 400 | 394 | 394 | 394 | 394 | 392 |
| d6 | 865 | 853 | 853 | 853 | 853 | 853 |
| d7 | 4,291 | 4,257 | 4,257 | 4,254 | 4,257 | 4,247 |
| d8 | 2,311 | 2,217 | 2,217 | 2,223 | 2,217 | 2,217 |
| d9 | 1,809 | 1,809 | 1,809 | 1,809 | 1,809 | 1,770 |
| d10 | 644 | 630 | 630 | 630 | 630 | 629 |

Over ten sources adaptive improved the four-job gain relative to early 5M only on d4. It saved 397 at eight jobs compared with 411 for early 5M. It saved 248 at 64M compared with 170. The entire net work-budget advantage depends on d1, where adaptive published 87 points before the cutoff and early 5M published none. The other nine combined favored early 5M by nine. Forecast useful publication time as well as expected improvement.

## Can one learn when to switch?

[Analysis](foundry_learn.py) · [At opening](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/fresh/opening-totals.tsv) · [After a common probe](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/fresh/response-totals.tsv) · [Admission policies](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/schedule/fresh/preserve-totals.tsv)

A retrospective eight-fold split holds out whole founders. Fit within-founder action contrasts with a training mean, linear ridge or a ridge kernel adding every off-diagonal feature product. Scaling uses training founders only. A second decision uses the identical 5M first path and its settled response before choosing between early 5M and adaptive. The code checks equality of both probes and consumes only the input price of the second job. The admission experiment uses the separate panel, including four physical profiles and the transferred forecasts. It assumes their availability for dispatch. Its funded outcomes bill each selected branch under its own policy tariff. An actual dispatcher would also have to pay to build its entire feature set.

| Available choice | Target gain | Best single policy | Linear | With pairs | Hindsight |
|---|---|---:|---:|---:|---:|
| Four native openings | Eight jobs | 8,340 | 8,307 | 8,312 | 8,450 |
| Two after a common probe | Eight jobs | 8,340 | 8,325 | 8,323 | 8,403 |
| Four native openings | Anytime to 64M | 3,540.54 | 3,540.54 | 3,540.54 | 3,547.70 |
| Eleven admission policies | Four jobs | 8,267 | 8,265 | 8,282 | 8,421 |
| Eleven admission policies | Eight jobs | 8,396 | 8,399 | 8,380 | 8,585 |
| Eleven admission policies | Funded 64M | 7,080 | 6,952 | 6,937 | 7,312 |

The small gains over a fixed policy depend on the target. For anytime use the fixed short path already leaves only 7.17 points for a perfect oracle across these four schedules. A more promising forecasting decision is which branch to continue after observing disagreement between trajectories. The [temporal study](foundry_time.md) estimates that opportunity before the cost of competing prefixes.

## Recheck

The archived binaries and commands retain their absolute path pins. From the project root, use the same environment as in [the main report](foundry_results.md).

~~~sh
U=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
python -B docs/atg/foundry_schedule.py "$U" history --cpus 14,15 --check
python -B docs/atg/foundry_schedule.py "$U" fresh --cpus 12,13 --check
python -B docs/atg/foundry_schedule_grade.py "$U" --check
for mode in opening response preserve; do
  python -B docs/atg/foundry_learn.py "$U" "$mode" --check
done
~~~

For a fresh purchase create a new archive, supply the ten original inputs under history/inputs and the fresh panel roster, and put the native executable at schedule/larch3. Run the same commands without `--check`. The admission comparison also needs the panel, physical features and transferred predictions. Record CPU times again. This study used a development binary with the adaptive cursor before the later proof extensions.
