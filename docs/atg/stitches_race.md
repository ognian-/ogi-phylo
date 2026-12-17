# When does another paid probe earn its place?

**The extra probe cost more than it earned unless the scheduler acted on what it saw.** Buying a third fourth-job observation and keeping the original continuation cost two tree points in aggregate. Ranking by the current price recovered seven points over that fixed schedule. Adding summed strict gains recovered six. The prespecified spectral correction changed just two choices relative to the dynamic fit. One mattered and lost a point.

The most promising follow-up is to buy the extra information when there is time to finish the first two branches. Then decide whether to extend the last branch *after observing both finishes*. A post hoc replay saved 20 tree points over the two-branch control while retaining every lower endpoint. It bought more search and needs a fresh test.

[Registration](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/plan.json) · [Native purchases and proof controls](stitches_panel.md) · [Historical late forecast](repairs_race.md) · [Replay log](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/replay.log)

## What was known at each decision

All sums refer to the 64 new synthetic founders of seed 7719461. Scores and certified global lower bounds have separate physical owners. Each schedule pays for purchased starts, unsuccessful branches and proof work under its own 256M native limit, including donor menu CPU and 16 CPU seconds prepaid over the cohort at 12.5M units per second. Independent receipt replay and offline analyses are separate. A common cap does not imply equal spending.

1. Before opening, fit [225 historical interventions](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/examples.json), 107 from seed 7719458 and 118 from 7719459. The [opening seal](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/opening.json) pins the old training seal, code and entry estimates. No fresh labels enter the fit.
2. Pay the first two jobs under shared physical construction, compensation and no donor. Take the cheapest as leader with alphabetical ties. Order the two challengers by the previous linear forecast without a sign veto. The [first lock](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/lock.json) fixes the leader alone, the earlier guarded count selector, the first two branches (`double`) and all three (`triple`). Double already buys two continuations from jobs two to four. It avoids probing the last challenger.
3. For the paid decision, advance all three through job four. Bind each vote to the [actual receipts](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/probe.json) before any later search. Keep the original leader and one challenger for the remaining calls through jobs six and eight. The fixed and forced-second arms buy opposite choices with identical probes. A policy never reads the future of its discarded branch. The [separate probe-purchase gate](#can-we-decline-a-probe-before-paying-for-it) was sealed after main registration and before later search.
4. Defer ordinary proofs after job two. With an owned floor and at least 8M remaining, request a 3M/1M proof on the best paid tree. For the 14 unresolved bootstrap cases, reserve 5M, continue all three in price order and issue 128k/1M then 256k/1M. These cases are common across policies. Keep every stronger verified lower owner.

The [cost](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/cost.json) through the job-four votes was 6.72 CPU seconds including historical fitting, 7.81 seconds with the supplementary gate. Checks of data integrity are separate. The [independent grader](stitches_race_grade.py) reconciles all 960 policies and every paid call with the original start, charged work, budget, publication ledger, receipt, branch order and two endpoints. It also checks the common prefix shared with double and reidentifies every selected continuation from the two forced arms. All 960 retained verified endpoints within the cap.

## The physical forecast

For a paid challenger $b$ and leader $a$, predict the signed price difference $s_a(h)-s_b(h)$ at jobs $h=6,8$. Higher is better for the challenger. Stable ties favor the first linear challenger.

* **Hold** uses the job-four difference. **Strict** adds $G_b-G_a$, where $G$ sums the best improving whole-alignment gain for each distinct clade introduced by a rooted adjacent subtree exchange from the paid fourth-job witness. Those moves can conflict. The sum serves only as a predictor.
* **Static** fits a ridge correction from that state, including gain, clade overlap and block cost differences. **Dynamic** adds movement since job two, paid clades, newly opened or persistent strict opportunities, topology changes and alignment block motion. The two challengers for a founder share its training weight.
* **Residual** adds a second ridge fit of the dynamic error on degree-normalized incidence of positive, negative and zero features and lifted cross-products. The ridge filter weights the singular directions of that design. Quarter takes one fourth of the correction. **Spectral** uses quarter only when the job-eight strict and dynamic choices disagree. Shuffle uses this same trigger and amplitude with within-founder residual permutations. There is also a deterministic random challenger based on the founder hash.

[Training](stitches_race_train.py) · [Decision functions](stitches_race_model.py) · [Quotes before tails](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/quotes.tsv) · [All tail votes](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/tails.tsv)

## Paid outcomes

A **switch** changes which challenger gets its last four jobs relative to fixed. **Regret** sums the additional tree price above the better forced choice on the same paid observations. This hindsight comparison measures opportunity only. The table includes all common fallback cases.

| Policy | Tree sum ↓ | Lower sum ↑ | Work in billions | Switches | Regret |
|---|---:|---:|---:|---:|---:|
| Leader | 19,370 | 12,935 | 9.057 | — | — |
| Earlier guarded selector | 19,300 | 12,935 | 9.830 | — | — |
| Double, no extra probe | 19,290 | 12,935 | 9.918 | — | — |
| Triple, attempt every finish | 19,276 | 12,933 | 10.759 | — | — |
| Fixed first challenger | 19,292 | 12,935 | 10.332 | 0 | 16 |
| Forced second challenger | 19,298 | 12,931 | 10.352 | 49 | 22 |
| Hold | 19,285 | 12,935 | 10.308 | 17 | 9 |
| Strict | 19,286 | 12,934 | 10.346 | 17 | 10 |
| Static | 19,286 | 12,934 | 10.346 | 20 | 10 |
| Dynamic | 19,290 | 12,933 | 10.350 | 20 | 14 |
| Full residual | 19,294 | 12,934 | 10.354 | 20 | 18 |
| Quarter | 19,291 | 12,933 | 10.355 | 22 | 15 |
| Spectral | 19,291 | 12,933 | 10.355 | 22 | 15 |
| Shuffle | 19,292 | 12,933 | 10.355 | 20 | 16 |
| Random | 19,296 | 12,933 | 10.343 | 27 | 20 |

The [prespecified comparisons](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/comparisons.tsv) use 5,000 paired whole-founder resamples, seed 7719461. The intervals are marginal and unadjusted.

| Treatment over control | Tree saving | Wins / losses | 95% interval | Lower change | Work change |
|---|---:|---:|---:|---:|---:|
| Strict over double | 4 | 5 / 4 | [−14, 22] | −1 | +428.8M |
| Spectral over dynamic | −1 | 0 / 1 | [−3, 0] | 0 | +4.75M |
| Spectral over shuffle | 1 | 1 / 0 | [0, 3] | 0 | −0.025M |

The [timing controls](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/panel/timing-totals.tsv) kept identical tree sums under the conditional final proof and the earlier sized-then-deferred rule on guarded, double and strict. The conditional rule lost one aggregate lower point in each comparison. See the [proof study](stitches_panel.md) for additional owner portfolios.

### Separating acquisition, discovery and switching

Of 50 ordinary founders, 49 funded the last probe. Of these, 47 could advance both required arms through job eight. [Matched invoices](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/access.tsv) show 434,004,579 units spent on extra probes. Removing the newly probed branch from each fixed result while keeping the money already spent isolates displaced search.

* On test-027 the last probe discovered 358 versus 362, saving four. Extending it later gained one more.
* On tests 043 and 050, paying the last probe prevented four later jobs apiece. The lost improvements were five and one. The net fixed effect was $4-6=-2$, with 414.68M additional work after displacement.
* On test-010 the leader reached four with 11,950,168 remaining, 49,832 short of the hard dispatch minimum. The [tariff rerun](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/panel/tariff/results.tsv) billed measured forecasting CPU. The nominal release was 1,598,725 units. Changed opening verifier sizing used 799,358 of them. The 12,749,519 remaining after the leader funded a 9,075,377 compensation probe reaching 268, leaving no further launch. Both runs ended at 265 / 127.

Switching under strict recovered six points versus fixed after paying for the probes. The best switch in hindsight could have recovered 16. The sum of the exposure and switching effects explains the four-point primary saving.

## What the spectral forecast missed

[Repriced trajectories](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/follow.tsv) track the same improving clades through physical offers, settlements and witnesses. Across 98 challenger paths, 94 received further work. Of 76 available clades, 44 appeared in later offers and 43 persisted to the end. Of those retained, 38 had been absent from both rivals' strict move lists. Only 13 of the 22 continuations that added value to the paid incumbent retained such a private clade.

On the 47 completed comparisons, **40 challenger pairs had different final scores, but only 19 differences could improve the already paid incumbent**. For a common best job-four price $p$, an aligned leader price $s_a$ and a challenger price $s_b$, the useful response is

$$
  u_b=\max(0,\min(p,s_a)-s_b).
$$

Ten raw pair orders reversed between four and eight. Four of those reversals changed useful value. On test-024 the second challenger trailed the first 247 to 244 at four, then beat it 240 to 244. The proof on the new winner was one point weaker.

[Paired ranking](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/ranking.tsv) compares predictions directly with both the raw signed difference and the useful response. Strict and dynamic disagreed in nine complete pairs. Only four had distinct useful outcomes. Hold got all four right, dynamic two and spectral one. Restricting the residual to disagreements left just two actual ranking changes, one in an exposed pair. The six-job and eight-job quotes are separate. Only the eight-job choice directed paid continuations.

The [influence diagnostic](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/concentration.tsv) explains why squared-error gains did not establish scheduling power. The unconditional quarter correction reduced the sum of squared final contrast errors by 147.18, of which **153.44 came from test-049**. Its job-four gap of −32 became −4. Quarter moved dynamic's −22.90 forecast toward −18.27 and full residual reached −4.40. Every one selected the same arm. Excluding that founder diagnostically, quarter increased error by 6.25 and full residual by 146.87. Keeping the outlier in all decisions and primary totals avoids retrospective filtering.

## Can we decline a probe before paying for it?

This [supplementary design](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/gate_plan.json) was added after the main registration. It uses only the first two fourth-job receipts and earlier information. It was [sealed](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/gate.json) before any tails. The code selects among paid continuations with identical charges and receipt hashes up to the decision. It does not get the third witness for free.

For the third probe and each possible last four-job call, find 12 earlier neighbors by branch, opening work and verification cost, opening price and second-job gain. Replace historical automatic proof costs with the suppressed-mode allowance. Require funds for the probe, the leader, the more expensive challenger tail and 8M for verification. The conservative version uses individual 90th percentiles. These sums of component quantiles are planning estimates, with no joint probability guarantee.

The [median estimate](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/risk.tsv) had 6.22M mean absolute error against the required amount where both options completed. It admitted 46 of 49 and avoided both displacements. The 90th-percentile rule admitted 45 and skipped one case that could have fit. The cheaper opportunity filter checks for a private strict clade at opening or a positive linear benefit beyond the first challenger's observed lead. A separate direct fit used 60 older marginal third-branch outcomes with the same information boundary. Its historical targets include the last tail as well as the probe, so transfer to selective continuation is approximate. The placebo here shuffles across older cases in groups of six ordered by funds remaining because each training case has just one marginal label.

| Gate followed by strict | Extra probes | Tree sum | Lower sum | Added work over double | Tree saving interval |
|---|---:|---:|---:|---:|---:|
| Median cost | 46 | 19,280 | 12,934 | 420.5M | [−4, 26] |
| High cost | 45 | 19,280 | 12,934 | 411.4M | [−4, 26] |
| Median and either opportunity | 40 | 19,280 | 12,934 | 374.4M | [−4, 26] |
| Median and both | 17 | 19,284 | 12,935 | 147.2M | [−6, 20] |
| Median and positive direct fit | 25 | 19,284 | 12,934 | 221.5M | [0, 16] |
| Median and positive quarter correction | 28 | 19,282 | 12,934 | 236.7M | [−5, 23] |
| Median and positive shuffled correction | 20 | 19,284 | 12,934 | 173.6M | [−5, 18] |

[All conditional policies](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/gates.tsv) are secondary. The observed six-point median-gate improvement over unconditional strict came entirely from protecting the two time-limited cases.

## Exploratory replay after both scheduled finishes

A third job-four observation need not force an irreversible choice between the two remaining tails. In the [post hoc replay](stitches_race_expand.py), purchase a third probe under the median cost rule. First complete the leader and original challenger. Keep that best tree. Then buy the final branch only if there is room for its estimated 90th-percentile cost and 16M for two proof attempts. The replay verifies that the preceding purchases match exactly and the new native command has precisely the available lease. All search happens before terminal verification.

The rule paid 46 probes and 44 additional tails, changing the winning tree on eight founders. Its tree sum was 19,270, saving 20 [6, 37] over double with eight improvements and zero losses. This interval describes the selected replay. It does not correct for choosing the policy after seeing the results. Including the supplementary computation used 13.17 CPU seconds within the 16 seconds prepaid.

| Terminal proof selection | Lower sum | Work in billions | Lower losses vs double |
|---|---:|---:|---:|
| New winner | 12,933 | 10.732668 | 2 |
| Winner just before the last tail | 12,935 | 10.732720 | 0 |
| Both if changed | 12,935 | 10.758931 | 0 |

The predecessor receipts recovered one point each on tests 011 and 024 at an aggregate extra 51,720 units over the new-winner rule. Both proof programs together cost 26.26M more. [Owner replay](stitches_race_sensitivity.py) requires a paid predecessor with the same source hash, arm and commitment and enough remaining budget for the entire 8M lease before each attempt. It independently tallies every invoice and preserves the best upper and lower owners separately. These [21 schedule variants](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/race/expanded.tsv) recombine measured native calls. Prospective end-to-end trials remain to be done.

A useful next test would lock this later purchase point and compare predecessor-only verification with dual verification. For forecasting, fit the *increment beyond the best already paid tree* and the risk of losing a stronger proof separately. Evaluate rank flips and paid regret on exposed pairs. Include both expensive and ordinary cases when reporting forecast calibration.

## Reproduce

From the repository root with the archived numerical environment and sibling results. The [panel protocol](stitches_panel.md) covers native dispatch and receipt checks. These commands check the historical fit, all sequential decisions, prices and diagnostics.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
S=$(realpath ../ogi-phylo-results/atg-stitches.OhN7cZKH)
python -B -m unittest discover -s docs/atg -p 'stitches_race_test.py'
python -B docs/atg/stitches_race_train.py "$S" --check
for part in opening lock probe; do
  python -B docs/atg/stitches_race_lock.py "$S" "$part" --check || exit 1
done
for part in gate grade acquire trace expand sensitivity; do
  python -B "docs/atg/stitches_race_${part}.py" "$S" --check || exit 1
done
~~~
