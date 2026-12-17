# When the same two donors arrive two jobs later

**Immediate compensation saved 88 more points than delayed compensation after eight jobs, and 763 more at 64M native units per founder.** Two delayed pairs demonstrate a separate effect. Neither constituent could beat the incumbent on its own. Together they improved the chart and led to substantially cheaper final trees.

This is a supplemental experiment on the [same 64 founders](foundry_panel.md), selected after seeing the initial results. The adaptive controller always admitted on entry, leaving its delay rule untested. We [fixed the comparison](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/delay/plan.json) before the additional solves. Every delayed branch reuses the fully charged no-donor path-first first pair. It admits the exact two [compensation donors](foundry_policy.md) in the original order just before job three. Both arms use the same path-first 5M schedule, restart at jobs two and four and take the same four-job terminal policy. The comparisons use identical initial acquisition, seed, proof and verifier allowances. The aggregates below sum scores over founders. Smaller scores are better.

| Timing | Job 2 | After any delayed offer | Job 4 | Job 6 | Job 8 | 64M | 64M with planning | Full native work |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Immediately | 20,250 | 20,250 | 19,884 | 19,781 | 19,755 | 21,032 | 21,177 | 8.580B |
| After job 2 | 20,441 | 20,437 | 19,970 | 19,869 | 19,843 | 21,795 | 22,593 | 8.946B |
| No donors | 20,441 | 20,441 | 19,996 | 19,900 | 19,869 | 21,826 | 21,826 | 9.235B |

[Verified results](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/delay/results.tsv) · [Paired comparisons](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/delay/summary.tsv) · [Job records](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/delay/jobs.tsv)

Against immediate admission, delay won on 25 founders, tied on eight and lost on 31 at job eight. Its signed saving was −88 with a 95% paired bootstrap interval of [−181, 3]. At 64M its saving was −763 [−1,393, −258]. The [same cost conventions](foundry_panel.md#payment-and-verification) apply, including 5,000 resamples at seed 7719320. The planning sensitivity charges both interventions for the complete original menu. Delaying delivery preserved the slight native 64M advantage over no donors of 31 but lost 767 after charging that preparation. The 366.1M additional full native work versus immediate admission included 364.4M more verifier work.

## Controlled evidence for complementary production choices

All 128 delayed offers entered the grammar. Three pairs changed the incumbent. They saved four points at admission and 26 by job eight versus no donors. The other 61 founders followed identical score trajectories to no donors at every producer job. The three strict cases received an additional [one-donor experiment](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/delay/single/results.tsv) in which we restored the job-two checkpoint and delivered each tree separately. These six ablations were selected after observing the strict gains.

| Founder | Job 2 | Literal A / B | Chart A / B alone | Chart together | Job 8 without | Job 8 A / B alone | Job 8 together |
|---|---:|---:|---:|---:|---:|---:|---:|
| test-027 | 408 | 536 / 407 | 408 / 407 | 407 | 394 | 394 / 385 | 385 |
| test-032 | 235 | 242 / 236 | 235 / 235 | 234 | 220 | 220 / 220 | 211 |
| test-050 | 375 | 379 / 375 | 375 / 375 | 373 | 363 | 363 / 363 | 355 |

The second tree sufficed on test-027. On test-032 and test-050 the two singletons each tied the unaugmented chart and finished at the same score as no donors. The pairs saved one and two points on entry, growing to nine and eight at the terminal witness. They also reached exactly the terminal score seen when offered immediately. The delayed-pair advantage therefore survives two separate tests against the component trees on these founders.

The [price audit](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/delay/headroom.tsv) compared two prices already available before delayed delivery. The cheaper literal flagged one of the three strict admissions. The exact combined chart built on the starting grammar flagged all three. Across these 64 founders the delayed admission price equaled the minimum of the job-two score and that earlier combined chart price. This equality is empirical. If the original productions remain available and the same donor rights are admitted, the earlier witness supplies an attainable upper bound, while new recombinations can push the price lower. A useful next test would reserve a small exploration budget for pairs whose earlier chart cannot beat the present incumbent. That would measure how often later grammar growth creates new joint value beyond the cached price.

The no-donor branch also helps interpret split retention. At job eight, 56 delayed witnesses contained a clade from the pair absent from the job-two witness. Only the three strict cases contained such a clade absent from the matched no-donor terminal tree. Counting observed clades without the paired control would have substantially overstated the distinct contribution of the donors.

## Verification and reproduction

The delayed study purchased 128 new native restarts, independently replayed 213 proofs and had eight restarts without a verified proof. The one-donor ablations added twelve restarts and 24 verified proofs. The original job-two prefix remains charged in full. Among 60 founders with an initial lower endpoint, delay raised 13 endpoints for 15 points, identical to no donors. Immediate compensation raised 12 for the same sum of gains. These measurements concern the synthetic starts only.

From the repository root with the archived [initial panel](foundry_panel.md), run the following checks. Use a fresh delay directory and omit `--check` to purchase the interventions again. The last two analyses are retrospective.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
F=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
python -B docs/atg/foundry_delay.py "$F" --check
python -B docs/atg/foundry_delay_grade.py "$F" --check
python -B docs/atg/foundry_delay_single.py "$F" --check
python -B docs/atg/foundry_delay_gate.py "$F" --check
~~~
