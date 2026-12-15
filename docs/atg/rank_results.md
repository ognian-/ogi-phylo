# Does conditional rank help choose the next producer?

**Keep the probe opt-in.** On 60 fresh founders, adding the spectrum changed 17 decisions under the vote rule and 21 under the interaction rule. Compared with the direct fit, the summed verified gap worsened by one point under votes and stayed level under interaction. Neither correction earned back its cost against the earlier two-way router. One missed opportunity was recognizing when to leave the remaining work for ordinary search and named requests.

[Native contract](NATIVE-RANK.md) · [Earlier two-way comparison](route_results.md#where-the-remaining-opportunity-lies) · [Totals](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/report/totals.tsv) · [Paired contrasts](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/report/contrasts.tsv) · [Per-founder hindsight](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/report/hindsight.tsv) · [Ledger audit](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/report/audit.json)

## The test

We used [all 96 previous founders](route_results.md) for training, including the previous evaluation set. The [new generator](rank_trials.py) drew 30 more from each of the same two stress families starting at index 927360, resampled an additional quarter of the columns, shuffled columns together with the reference and reversed donor order on alternate founders. All 156 observation digests were distinct. The two partner rules share the same 60 held founders. This tests transfer within those families.

Each native run had a **12 million unit lifetime producer budget**, four one-job searches, 16 seconds per search, 120 seconds overall and five million work units per proof attempt. A single initial decision selected a schedule for the trajectory. The pilot could use up to three million units from that budget and eight positive voters. All paid policies ran the complete measurement, including the fits using only a subset of its fields. Three separate schedules on the earlier build measured performance without a pilot. The two studies reused those same receipts.

Per partner rule we trained on the matched wide, exchange and abstention trajectories for every founder. For each active producer the fitting target was

~~~
gap(abstain) − gap(producer) − 0.2 × (work(producer) − work(abstain)) / 1,000,000
~~~

Here gap is the final replayed upper bound minus the verified global floor. Abstaining skips the strict producer. Named requests, ordinary searches, admission and proofs still run. The work price is an experimental preference. It does not enter a certificate.

The [fitter](rank_grade.py) used standardized ridge regression with free intercept and slope penalty 0.25 times training size. Demand uses the original 12 features. Pressure adds 20 measurements of the root cutoff, surviving replies and projected products. Direct adds ten summaries of measured responses including distinct rows and greedy picks. The trained cost filter uses median remaining work after the first decision for each active schedule. Abstention has zero required cost and utility. Each native model uses one common integer scale and a zero margin.

**The spectrum can change only the relative preference of the active producers.** Within six family-balanced folds, predict both the wide-minus-exchange target and six spectral measurements from the 42 direct features. Fit a ridge slope from the remaining spectral variation to the remaining target variation on out-of-fold predictions. At inference, subtract the full-training projection from the measured spectrum. Give half the predicted correction to wide and subtract half from exchange. Zero innovation gives zero correction. The better corrected arm still has to beat abstention. The shuffled control permutes the six channels together within training families before the same fit, then receives the actual measured fields at inference. One permutation is a diagnostic control.

## Fresh results

Totals below sum one run per founder over the same 60 founders. Lower TOTAL, gap and priced gap are better. Priced gap adds 0.2 per million producer units. The last column counts choices in order wide, exchange, abstain. [Vote receipts](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/study/held.tsv) and [interaction receipts](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/interaction/held.tsv) give the literal, grammar, charges and proof endpoints by founder.

| Schedule | Checked TOTAL | Floor | Gap | Work, millions | Priced gap | Choices |
|---|---:|---:|---:|---:|---:|---:|
| Unprobed wide | 19,459 | 14,764 | 4,695 | 494.63 | 4,793.93 | 60 / 0 / 0 |
| Unprobed exchange | 19,482 | 14,764 | 4,718 | 419.75 | 4,801.95 | 0 / 60 / 0 |
| Earlier restricted fit | 19,456 | 14,764 | 4,692 | 452.99 | 4,782.60 | 28 / 32 / 0 |
| Votes, wide or heuristic | 19,459 | 14,764 | 4,695 | 497.76 | 4,794.55 | 60 / 0 / 0 |
| Votes, exchange | 19,482 | 14,764 | 4,718 | 438.88 | 4,805.78 | 0 / 60 / 0 |
| Votes, abstain | 19,742 | 14,762 | 4,980 | 397.91 | 5,059.58 | 0 / 0 / 60 |
| Votes, demand | 19,456 | 14,764 | 4,692 | 467.08 | 4,785.42 | 31 / 29 / 0 |
| Votes, pressure | 19,459 | 14,764 | 4,695 | 473.35 | 4,789.67 | 38 / 22 / 0 |
| Votes, direct | 19,454 | 14,764 | 4,690 | 472.60 | 4,784.52 | 37 / 23 / 0 |
| Votes, spectral | 19,455 | 14,764 | 4,691 | 468.39 | 4,784.68 | 32 / 28 / 0 |
| Votes, shuffled | 19,449 | 14,764 | 4,685 | 468.01 | 4,778.60 | 37 / 23 / 0 |
| Interaction, direct | 19,465 | 14,764 | 4,701 | 468.90 | 4,794.78 | 37 / 22 / 1 |
| Interaction, spectral | 19,465 | 14,764 | 4,701 | 486.03 | 4,798.21 | 46 / 13 / 1 |
| Interaction, shuffled | 19,467 | 14,764 | 4,703 | 472.74 | 4,797.55 | 38 / 21 / 1 |

The remaining six interaction controls matched the corresponding vote controls on aggregate TOTAL, floor, gap and choice counts. [Full totals](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/report/totals.tsv) include their separate charges. The heuristic always widened. The vote pilot charged 40.89 million units across the 60 founders, including 29.90 million for the reusable prefix. Interaction charged 41.54 million with the same prefix. The lifetime charge depends on what the remainder can buy, so subtracting the pilot from the total does not reproduce an unprobed run. Recorded wall times include concurrent activity and different binaries. They do not establish throughput.

Positive differences below favor the spectral fit. Wins and intervals refer to checked TOTAL. The 95% percentile intervals resample paired founders within family 10,000 times with seed 510731 and fixed fitted models. They describe the summed savings on this mixture, without accounting for refitting or multiple comparisons.

| Partner and comparator | Wins / ties / losses | Saved | 95% interval | Work saved, millions | Priced gap saved |
|---|---:|---:|---:|---:|---:|
| Votes vs direct | 4 / 53 / 3 | −1 | [−19, 16] | 4.22 | −0.16 |
| Votes vs shuffled | 4 / 53 / 3 | −6 | [−22, 8] | −0.37 | −6.07 |
| Votes vs earlier restricted fit | 1 / 59 / 0 | 1 | [0, 3] | −15.40 | −2.08 |
| Interaction vs direct | 3 / 56 / 1 | 0 | [−13, 10] | −17.12 | −3.43 |
| Interaction vs shuffled | 5 / 51 / 4 | 2 | [−17, 21] | −13.29 | −0.66 |
| Interaction vs earlier restricted fit | 4 / 53 / 3 | −9 | [−40, 16] | −33.04 | −15.61 |

The vote spectrum saved four changes over unprobed wide and 27 over unprobed exchange. Its paired intervals were [−17, 25] and [−39, 112]. The shuffled vote fit did better on this sample. The experiment gives little reason to attribute these savings to the spectral fields.

## Where the trajectories diverge

The 17 vote changes against direct produced 17 different final grammar digests and 16 different checked literals. Only seven scores changed. The 21 interaction changes produced 21 different grammar digests and literals, but just four scores changed. On `fresh5-003`, the interaction correction lost five points, cancelling all three wins. Rank predicts a property of the current optional-contact chart. A different first decision can leave a different grammar at the same score.

**Hindsight exposes two equal opportunities.** The better of the two active schedules on each founder gives summed gap 4,650, a 42-point saving over the earlier restricted fit. Wide won ten, exchange won thirteen and 37 tied. Including abstention saves another 42, reaching 4,608. Independently minimizing TOTAL gives 19,414 and 19,372. These are descriptive minima across branches. No online controller has those outcomes when deciding.

Abstention uniquely won on seven founders. On `fresh7-017` it saved ten tree changes but lost one point of floor. On `fresh7-020` it saved five tree changes and raised the floor by one. Always abstaining lost two floor points overall. Neither spectral fit recognized any of the seven strict wins. The one interaction abstention on `fresh7-011` lost 13 gap points relative to exchange. The active schedules and both spectral fits matched the earlier restricted fit's floor on every held founder. No run certified global optimality.

## What to try next

1. **Measure the value of waiting.** At an identical committed grammar, compare an immediate producer with a one-slice deferral and a fully abstaining branch. Give all three the same lifetime limit. Reprice the same named contacts after the next commit. Track changes in eligibility, response rank, requests, literal and proof interval. A temporal fit should predict the final gap advantage of waiting after accounting for the direct estimate and the additional work. The current abstention experiment does not isolate a one-slice delay.
2. **Change which contacts reach the operator.** The [exhaustive study](rank_oracle.md#where-to-spend-more-search-work) found that restricting the interaction panel to positive voters cost 238 points across 46 nonempty pools. Greedy choice within those panels cost another 13. Reserve two positions for zero-gain contacts from distinct slots and compare against an equally priced random reservation. Include a small independent triple check on panels with no positive pair. Price proposed bundles exactly before admission.
3. **Keep a cheap baseline.** The [historical study](rank_frozen.md) shows that the probe alone can cost more than exchange and that better workload regression can still choose the cheaper arm less often. Trigger additional measurement only when the unprobed fit is uncertain. Test the trigger against blind sampling at the same total cost on new founders. Require a reproducible net benefit against the earlier restricted fit, both fixed producers and a direct fit with the same observations.

## Verification and reproduction

[The audit](rank_report.py) covered **1,836 unique trajectories** with 576 training runs, 1,080 paid evaluation runs and 180 shared unprobed controls. All reached four searches. Separate processes replayed **10,901 proof records**, including repeated records. The [lineage reader](temporal_lineage.py) reconciled 110,680 events and 16,609 snapshots with the work ledger. Within each family of policies, the heuristic and fitted schedules matched their selected paid control on work, checked literal, grammar, searches, proof count and both endpoints.

Both token sets were frozen before the paid held runs. The unprobed controls were captured separately and excluded from fitting. A post-freeze grading fix separated the model's output scores from the common measured inputs. For the archive we supplied the [original driver](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/validation/frozen_grade.py) through `--frozen-driver` to check the pinned digest and regenerated every token from training receipts with the corrected code. All tokens matched byte for byte.

The main studies used binary `9a3e2d8c`. Native commit `c9a28c1` also handles a winning unmarked chart in the heuristic and corrects incomplete prefix telemetry. On build `9b55be77`, [36 repeated trajectories](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/validation/repeat.log) on the first two held founders across both hub policies matched the original decisions, charges, literals, grammars and proof records. The full experiments remain pinned to the earlier build. [Public tests](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/validation/final-ctest-public.log) passed 64 of 64 and [selected development tests](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/validation/final-ctest-build.log) passed 68 of 68. The [matrix tests](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/math/README.md) independently checked 4,147 matrices under Release and undefined-behavior sanitization. Three intentionally ill-conditioned examples separate exact from numerical rank. [Independent enumeration](rank_oracle.md) covered 30,581 named trees in 52 grammars. The [five d4 joint replays](rank_frozen.md) all retained the verified interval [9,370, 14,240].

To repeat the experiments from the repository root, use Python with NumPy and the sibling results checkout. The interaction study hard-links inputs and shared controls, so keep both destinations on the same filesystem. For a fresh fit the corrected driver pins itself. Use a new destination for each experiment.

~~~sh
set -eu
export OPENBLAS_NUM_THREADS=1
PRE=../ogi-phylo-results/atg-route.tAtovJ2i
Q=../ogi-phylo-results/atg-rank.Q7xS7tXe
D=$(mktemp -d)
python3 -B docs/atg/rank_trials.py "$D/study" prepare \
  --prior "$PRE/final/portfolio" --install "$PRE/conditional-build/install"
python3 -B docs/atg/rank_trials.py "$D/study" controls
python3 -B docs/atg/rank_interaction.py "$D/interaction" prepare --study "$D/study"
for run in study interaction
do
  driver=docs/atg/rank_trials.py
  if [ "$run" = interaction ]; then driver=docs/atg/rank_interaction.py; fi
  python3 -B "$driver" "$D/$run" train --install "$Q/primary/install"
  python3 -B docs/atg/rank_grade.py "$D/$run" freeze
done
for run in study interaction
do
  driver=docs/atg/rank_trials.py
  if [ "$run" = interaction ]; then driver=docs/atg/rank_interaction.py; fi
  python3 -B "$driver" "$D/$run" held
  python3 -B docs/atg/rank_grade.py "$D/$run" grade
done
python3 -B docs/atg/rank_report.py "$D/study" "$D/interaction" "$D/report"
python3 -B docs/atg/rank_repeat.py "$D/study" "$D/interaction" "$D/repeat" \
  --install "$Q/final/install"
~~~
