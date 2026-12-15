# Does one slice of waiting help?

[Native implementation](NATIVE-WAIT.md) · [Control trajectories](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/held.tsv) · [All totals](../../../ogi-phylo-results/atg-wait.5ey9ExxY/report/totals.tsv) · [Paired contrasts](../../../ogi-phylo-results/atg-wait.5ey9ExxY/report/contrasts.tsv) · [Hindsight](../../../ogi-phylo-results/atg-wait.5ey9ExxY/report/hindsight.tsv) · [Budget matching](../../../ogi-phylo-results/atg-wait.5ey9ExxY/report/matched.tsv)

**Immediate exchange had the smallest verified gap in this cohort.** Delaying the first intervention sometimes helped, and neutral reservations substantially improved the first repair. Neither advantage reliably survived four searches. The selective policy bought 17 pilots instead of 60 and tied the blind assignment on every final gap.

## Protocol

The [previous comparison](rank_results.md) found seven cases where skipping the strict producer for the full run gave a strictly smaller verified gap. We added two schedules that delay just the first intervention. Ordinary named requests, searches and proof attempts can change the owner and the committed grammar during that slice.

The [driver](wait_trials.py) took all 156 previous training and evaluation inputs for training. It generated 60 new founders from the same five-choice and seven-choice stress families, 30 per family starting at index 1461780. It added a resampled quarter of the columns, shuffled each alignment along with its reference and reversed donor order on alternate founders. The [plan](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/PLAN.json) pins inputs and command settings. This tests within-family transfer. The historical donors, previous snapshots and small enumeration pools are separate diagnostics.

Each trajectory allowed four one-job searches, 16 seconds per search, 120 seconds overall, five million work units per proof and **12 million lifetime producer units**. A paid measurement could use up to three million units from that allowance with a panel of eight and the votes rule. Each run used the same search seed. We interleaved schedules per founder in a reproducible order. Wall times reflect concurrent execution and machine load. The work meter is the comparison unit.

We fitted on the complete five-action trajectories both with and without measurement. The [fitter](wait_fit.py) used final gap plus 0.2 per million spent units. It froze the [tokens and blind assignments](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/models.json) before any new evaluation. The cheap fit uses 12 features and no pilot. Direct uses 42 features and pays the full pilot. Spectral changes only the two immediate-versus-delayed contrasts using the remaining six features. Shuffled permutes these six together in training within family. All use the same fitting procedure and decision budgets described in the [native contract](NATIVE-WAIT.md#estimate-the-value-of-waiting).

The gate buys at a cheap-model score difference of at most 3,989,185 in the frozen integer scale. This is the lower third of the training differences. We evaluated both the direct and the spectral paid branch behind that screen. The blind control buys on ten predetermined founders per family and uses the same spectral branch. A separate [resampling check](wait_report.py) uses the already replayed cheap and spectral trajectories to match the actual number of purchases within each family, then checks subsets within 1% of measured pilot and total routing cost. This second comparison uses observed costs retrospectively.

**The cost of buying information can change the outcome even with an unchanged policy.** In [training](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/prefix-train.json), all 156 paid wide calls reused the prefix. Across these calls the pilot consumed 105.22 million units, including 76.92 million for reusable work. The lifetime difference was 7.05 million because other calls then had less to spend. On `held7-002` a paid exchange lost 15 tree changes when its last allowance fell from 1,260,731 to 56,394 units. On `fresh7-020` paid delayed exchange lost two changes. Both founders belong to the previous study.

## Results on 60 fresh founders

Unprobed exchange had the best work-adjusted result. It beat wide by 83 gap points and used 60.23 million fewer producer units. This reverses their ordering on the previous cohort. Their paired gap comparison was 13 wins, 41 ties and six losses for exchange. The within-family bootstrap interval for the summed saving was [12, 182].

The verified upper bound equaled checked TOTAL on all held trajectories. Each row sums over the same founders. Lower gap and priced gap are better. Purchases count initial rank pilots.

| Schedule | TOTAL | Floor | Gap | Work, millions | Priced gap | Purchases |
|---|---:|---:|---:|---:|---:|---:|
| Wide | 19,734 | 14,963 | 4,771 | 502.15 | 4,871.43 | 0 |
| Exchange | 19,650 | 14,962 | 4,688 | 441.92 | 4,776.38 | 0 |
| Abstain throughout | 20,028 | 14,962 | 5,066 | 349.18 | 5,135.84 | 0 |
| Delay wide | 19,781 | 14,962 | 4,819 | 458.60 | 4,910.72 | 0 |
| Delay exchange | 19,775 | 14,962 | 4,813 | 493.15 | 4,911.63 | 0 |
| Earlier restricted fit | 19,688 | 14,962 | 4,726 | 469.16 | 4,819.83 | 0 |
| Cheap five-way fit | 19,718 | 14,962 | 4,756 | 454.46 | 4,846.89 | 0 |
| Direct | 19,738 | 14,962 | 4,776 | 470.97 | 4,870.19 | 60 |
| Spectral | 19,740 | 14,962 | 4,778 | 478.21 | 4,873.64 | 60 |
| Shuffled | 19,736 | 14,962 | 4,774 | 479.04 | 4,869.81 | 60 |
| Selective direct | 19,720 | 14,962 | 4,758 | 460.39 | 4,850.08 | 17 |
| Selective spectral | 19,717 | 14,962 | 4,755 | 463.05 | 4,847.61 | 17 |
| Blind spectral | 19,717 | 14,962 | 4,755 | 464.52 | 4,847.90 | 20 |
| Positive contacts | 19,756 | 14,961 | 4,795 | 478.75 | 4,890.75 | 0 |
| Random reservations | 19,755 | 14,961 | 4,794 | 479.68 | 4,889.94 | 0 |
| Same-parent slots | 19,774 | 14,961 | 4,813 | 481.48 | 4,909.30 | 0 |
| Random and four triples | 19,758 | 14,961 | 4,797 | 492.98 | 4,895.60 | 0 |
| Slots and four triples | 19,774 | 14,961 | 4,813 | 493.35 | 4,911.67 | 0 |

All 300 additional measured fixed schedules matched their unmeasured partner on final grammar, witness and endpoints. The [prefix check](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/prefix-held.json) found the same first ordinary request, search outcome and next committed state for all six delayed or abstaining controls per founder. This isolates what each producer did with the state it inherited. Across paid wide calls the shared chart accounted for 30.25 of the 41.15 million pilot units.

### Waiting is valuable on a minority of trajectories

Delaying wide won 14, tied 35 and lost 11 by final gap, losing 48 points overall. Delaying exchange won 15, tied 24 and lost 21, losing 125 points. The intervals for aggregate gap savings were [−176, 72] and [−287, 20]. The number of winning founders alone can hide a few large losses.

Choosing the better immediate producer in hindsight yields gap 4,669. Adding abstention lowers it to 4,629. Adding one-round delay lowers it to 4,590. **Eight founders strictly benefited from a delay**, worth 39 points relative to their best immediate or fully abstaining alternatives. The selective spectral policy delayed 27 times and found a strict benefit in three. The minima in this paragraph use the outcomes of multiple branches. They describe attainable scores and exclude the cost of recognizing those branches.

### The value of measurement

Spectral versus direct with a pilot on every founder changed 13 choices. It won twice, tied 55 times and lost three times, costing two gap points and 7.24 million extra units. The paired interval for the gap saving was [−15, 11]. The shuffled control finished four points ahead of the spectral fit.

Selective measurement reduced spectral pilot work from 41.15 to 14.37 million. It saved 23 gap points relative to always measuring, with 25 points coming from `new5-012` alone. Compared with the cheap model, the gate saved one gap point but spent 8.59 million additional units. That lost 0.72 points on the priced objective. Selective spectral versus selective direct changed three choices. Its entire three-point gain came from switching immediate exchange to immediate wide on `new5-027`. Although the fitted spectral increment preserves the mean of each producer's immediate and delayed scores, it can still change which producer has the highest individual score.

The blind control chose differently on 11 founders and matched the selective spectral gap on **all 60**. Of 10,000 random assignments matching the selective purchase count within each family, 382 came within 1% of both measured pilot and total route work. The selective gate had a lower priced gap in 283 of these 382, with mean savings 4.72 and a central 95% range [−3.67, 27.45]. This is a retrospective distribution over assignments conditional on realized costs. The paired intervals elsewhere resample founders jointly within family 10,000 times using seed 748121, with models fixed and no multiple-comparison adjustment.

### A better first tree can lead to a worse final tree

[First repairs and subsequent searches](../../../ogi-phylo-results/atg-wait.5ey9ExxY/report/discovery.tsv) show an especially strong reversal. All 300 initial discovery repairs produced eligible verified trees. Same-parent slots beat positive-only on 39 first repairs and tied on 21, saving **1,056 tree changes** in total. After four searches the comparison was two wins, 52 ties and six losses, costing **18 gap points**. The floors matched on all 60. The gap saving interval was [−121, 71].

One founder, `new7-004`, illustrates the mechanism. Both started at 1,091, and both finished with floor 427. The [positive branch](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/runs/new7-004/positive/LEDGER.jsonl) opened a better request immediately after a more expensive repair than the [slots branch](../../../ogi-phylo-results/atg-wait.5ey9ExxY/study/runs/new7-004/slots/LEDGER.jsonl).

| Branch | First checked repair | First named request | Search 1 | Search 2 | Search 3 | Search 4 |
|---|---:|---:|---:|---:|---:|---:|
| Positive | 1,043 | 654 | 618 | 563 | 552 | 552 |
| Slots | 1,023 | 675 | 622 | 602 | 592 | 592 |

The neutral panel changed the next request and the trajectory. The trace alone cannot identify which individual contact caused the reversal. Four independent triples gave no additional initial improvement on the fresh founders. The [supplementary rotation study](../../../ogi-phylo-results/atg-wait.5ey9ExxY/repeat/repeat.tsv) at this budget reproduced all 60 slots4 final trees, grammar digests and proof endpoints.

## Additional checks

* [Repeated measurements](wait_watch.md) ran all five fixed schedules on the 60 previous founders with the second observation charged to the same budget. After waiting, the old 420 contacts were still missing from the installed graph, but every one of the 360 original positive conditional gains had disappeared. A named request had already introduced a cheaper root. A fresh positive gain correctly identified 35 eligible second interventions. A positive refreshed rank selected the same 35. Five additional d4 trajectories all replayed to [9,370, 14,240].
* [Independent lineage checks](../../../ogi-phylo-results/atg-wait.5ey9ExxY/lineage/README.md) verified 114 observations on 26 snapshots with 12,177 named derivations. Among 42 tracked contacts that remained missing, 29 had changed local mark number.
* [Exhaustive enumeration](wait_oracle.md) covered 30,581 named trees in 52 previously examined grammars. With no independent triples, same-parent slots saved 435 changes beyond the two-contact solution, positive-only saved 222 and seeded random saved 245. The slot gains came from planted problems. On 32 random or noisy cases the method lost one point. At 64 triple trials in the four pure-triple controls, child rotation recovered 28 of 29 possible changes, up from 18, at 14.5% extra work.
* [Eighteen archived menus](wait_frozen.md) included all ten d-series datasets and Startmat. Positive-only matched the previous wide scores on every menu. Reserving two seats displaced a needed voter on FH, losing one point. On FHB all arms reached the previously known 59,412 score on that menu. This does not improve the best historical Startmat tree. The 60 independent triple trials in these menus produced no additional score gains.

## Decision

Keep these policies optional. For a future comparison, evaluate the next named request on a temporary branch before spending the full allowance on one repair. Compare the projected post-request score with the immediate score and charge for both projections. Preserve a competing positive-only construction when a neutral reservation would displace a voter. Start with a low-cost screen using [root reachability and independent-site outside costs](wait_watch.md#a-safe-test-before-pricing-a-contact). It preserved the exact current all-open optimum on 180 previous snapshots and retained 184 of 2,320 missing marks after one search. Its native work savings are unmeasured. Use it only to accelerate optional grammar pricing. Forced-use admissions and global proofs have separate requirements.

## Verification and reproduction

Training covered 1,560 runs. The 60 held founders each had 23 native trajectories, giving another 1,380. Separate processes replayed **17,164 proof records**, including repeats. No trajectory certified global optimality. All 11,760 searches reached the requested slice limit. The [audit](../../../ogi-phylo-results/atg-wait.5ey9ExxY/report/audit.json) reads the ledgers and independent replay receipts. The grader checks every fitted schedule against the fixed control with the same measurement status and chosen first action. It checks final tree and grammar digests, work, searches, proof count, both endpoints and the actual reference-edge charge. It also reproduces the model coefficients from the training runs. Work limits and inference are audited independently in [temporal_lineage.py](temporal_lineage.py). [Tamper checks](../../../ogi-phylo-results/atg-wait.5ey9ExxY/validation/legacy/tamper.json) exercised 93 edited copies.

The study used binary `1a58344d`. Native commit `10a131d` also includes the optional rotation mode, prepays the same-parent scan one comparison at a time and rejects irrelevant standalone options. The [repeat driver](wait_repeat.py) uses final binary `19b0a191`. It reproduced 104 earlier trajectories including all 23 schedules on the first two founders and the remaining 58 slots4 controls. The 60 additional rotated branches brought the [repeat audit](../../../ogi-phylo-results/atg-wait.5ey9ExxY/repeat/audit.json) to 164 trajectories and 1,056 replayed proof records. The original checker compared absolute witness paths across two different output folders. We corrected it to verify each path against its own folder, then compare the remaining fields including the literal digest. The archived run used `--capture` with its [original driver](../../../ogi-phylo-results/atg-wait.5ey9ExxY/repeat/capture.py) to verify that capture code and inputs were unchanged.

[The public suite](../../../ogi-phylo-results/atg-wait.5ey9ExxY/validation/final-ctest-public.log) and [selected development tests](../../../ogi-phylo-results/atg-wait.5ey9ExxY/validation/final-ctest-build.log) covered 65 and 69 tests respectively. One plateau test in each needed more physical cores than the first affinity mask provided. It passed on rerun in [public](../../../ogi-phylo-results/atg-wait.5ey9ExxY/validation/four-cores-public.log) and [development](../../../ogi-phylo-results/atg-wait.5ey9ExxY/validation/four-cores-build.log) builds.

Use Python with NumPy from the repository root and a fresh destination. The earlier rank archive provides the prior inputs. The following commands reproduce the pinned comparison and the independent final-build check. For a new study with only the current build, supply its install path in both places.

~~~sh
set -eu
export OPENBLAS_NUM_THREADS=1
PRE=../ogi-phylo-results/atg-rank.Q7xS7tXe
Q=../ogi-phylo-results/atg-wait.5ey9ExxY
D=$(mktemp -d)
python3 -B docs/atg/wait_trials.py "$D/study" prepare --prior "$PRE/study"
python3 -B docs/atg/wait_trials.py "$D/study" train --install "$Q/primary/install"
python3 -B docs/atg/wait_fit.py "$D/study" freeze
python3 -B docs/atg/wait_trials.py "$D/study" held
python3 -B docs/atg/wait_fit.py "$D/study" grade
python3 -B docs/atg/wait_report.py "$D/study" "$D/report"
python3 -B docs/atg/wait_repeat.py "$D/study" "$D/repeat" --install "$Q/rotate-build/install"
python3 -B docs/atg/wait_repeat.py "$D/study" "$D/repeat"
~~~
