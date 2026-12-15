# What improved the verified gap?

**Saving enough work to certify the last tree was the strongest result.** On 30 fresh generated founders, a reserved final proof reduced the summed certified gap from 2,636 to 2,507. It saved 128 points by certifying better upper bounds and one by raising a lower bound. Checked tree scores were identical. One founder supplied 102 of the 129 points. Keep this option experimental until it has been tested on longer searches and larger grammars.

The [implementation](NATIVE-OBLIGATION.md) separates three decisions. A producer can benefit from looking again after a request, a controller can choose when to spend a proof, and a certifier can choose what to price within a proof. The first two share one evolving grammar. The proof scheduler receives a frozen snapshot. Predictions have no authority over the global interval.

## Hold a proof for the final literal

The [initial 60-founder study](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/report/runs.tsv) used fresh inputs with five or seven choices, two donors, four one-job search slices, 12M route units, 5M production per automatic proof, 30M production including guidance over the run and 7.5M for native verification over the run. All eight arms used these limits. External replay was additional. The initial 480 trajectories produced 2,809 verified receipts, 94 unresolved attempts and 30 skips. In 79 trajectories the best checked literal was cheaper than the certified upper. The reported gap always uses the certified upper.

After seeing this failure I added `--proof-reserve`. The [same-build repeat](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/reserve/contrasts.tsv) compared four schedules with and without the reserve on the same founders. All 240 controls reproduced their initial endpoints and trees. The table gives sums across the 60 founders, with lower checked score and gap preferred. Each comparison kept the checked literal and final grammar source identical.

| Producer | Checked TOTAL | Gap without reserve | With reserve | Better / tied / worse | 95% interval for summed saving |
|---|---:|---:|---:|---:|---:|
| Slots | 20,116 | 5,313 | 5,195 | 10 / 50 / 0 | 36 to 225 |
| Exchange | 20,064 | 5,241 | 5,145 | 9 / 51 / 0 | 30 to 183 |
| Slots + singleton | 20,070 | 5,293 | 5,149 | 12 / 48 / 0 | 43 to 277 |
| Exchange + singleton | 20,055 | 5,260 | 5,136 | 10 / 50 / 0 | 35 to 243 |

All 185 final proofs verified. Across the four schedules the sum of fresh production and guidance decreased from 6,477.83M to 6,097.53M, verification from 1,381.98M to 1,263.13M. All 40 positive upper lags disappeared. The 41 improved pairs came from just 13 distinct founders. These post hoc comparisons share inputs.

### Fresh confirmation

The [frozen protocol](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/confirmation/PLAN.json) selected exchange plus singleton, with versus without the reserve, as the primary comparison. It locked 15 additional founders of each family before launching the 240 runs. Input hashes were disjoint from the initial study and the earlier wait and directed cohorts. The [paired results](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/confirmation/contrasts.tsv) use 10,000 founder bootstrap draws stratified by family. Intervals describe these generators. There is no multiple-comparison adjustment.

| Producer | Gap without reserve | With reserve | Better / tied / worse | 95% interval for summed saving |
|---|---:|---:|---:|---:|
| Exchange + singleton | 2,636 | 2,507 | 6 / 24 / 0 | 10 to 343 |
| Exchange | 2,636 | 2,507 | 6 / 24 / 0 | 10 to 343 |
| Slots | 2,664 | 2,529 | 6 / 24 / 0 | 7 to 354 |
| Slots + singleton | 2,693 | 2,524 | 7 / 23 / 0 | 24 to 394 |

In the primary comparison production plus guidance fell from 798.67M to 716.85M and verification fell from 178.76M to 161.13M. Both checked totals were 10,118. Certified uppers moved from 10,246 to 10,118 and floors from 7,610 to 7,611. On `confirm7-007`, the ordinary proof sequence reached 564 before three failed replays. The reserve deferred five jobs and certified 462 at the same floor of 351. Leaving that founder out gives a summed saving of 27. On `confirm5-005` the floor rose from 100 to 101.

Across the four schedules all 79 final proofs verified. All 120 pairs had identical checked witnesses and final sources. Route work increased by 54,365 units in aggregate. The primary schedule admitted zero singleton repairs, so the improvement isolates proof allocation. The initial and confirmation cohorts use the same generator families. Their runs do not establish equal CPU times, server throughput or transfer to natural data.

## Which repairs survived?

The [independent oracle](obligation_oracle.py) checked all 1,049 completed exchange quotes, 360 access quotes and 27 admitted repairs in the initial study, counting repeats under different proof policies. It also checked the first obligation ordering against the measured prices. The [audit](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/oracle/SUMMARY.json) reconstructs finite-grammar scores and work. Universal endpoints come only from the independent proof replays.

* Monitoring alone changed no endpoint. It cost an additional 9.01M route units on slots and 12.82M on exchange. The [paired controls](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/report/effects.tsv) had matching request snapshots and optional curves before an intervention.
* On slots, 18 strict repairs saved 171 immediately and 46 in final checked score. Without the reserve, added certification lag cost 24 and a weaker floor cost two, leaving 20 points of certified saving. The 30 new founders had five admissions saving 23 immediately and five at the end.
* On exchange, each of three winning repairs used a [new root and contact](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/oracle/exchange_marks.tsv) absent before the request. Each singleton attained the full post-request exchange minimum. Initial savings of 1, 9 and 12 became final checked savings of 11, 15 and −17. On `obligation7-011` the winning literal reached 462 versus 473, but its certified upper lagged at 502 until the reserve was used.
* Without a reserve the added exchange repair lost 19 certified points despite improving checked scores by nine. With the reserve it saved nine points against reserved exchange, with 2 wins, 57 ties and 1 loss and an interval from −40 to 59. All 30 fresh comparisons tied. There is little evidence for buying a second full quote at every exchange fork.

The [supplemental controls](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/allocation/totals.json) include 420 additional replays. An unguided search-only arm had summed gap 16,608. This also removes site guidance. Allowing guidance and named requests without an initial repair producer yielded 5,457, falling to 5,347 with a singleton. Reducing the per-call cap from 5M to 4M on ordinary exchange cut lag from 96 to 56 but weakened the floor by 53, giving gap 5,254. A smaller cap on every proof sacrifices early floor work.

## Does the obligation order help global lower bounds?

The [d1–d10 comparison](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/proofs/README.md) fixes the prior study's founder and first donor. Each run commits both, freezes the grammar and makes one proof attempt with no search, priors or alternative probes. The four schedules share their source and witness bytes. The two production caps are 100M and 500M with 8B verification units. All 80 intervals replayed. The upper endpoint is common to every column. These are proof-only results for this donor design.

| Case | Upper | 100M ordinary | Changed covers | Obligation shuffle | Obligation | 500M all orders |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 5,321 | 5,312 | 5,321 | 5,321 | 10,854 |
| d2 | 493 | 482 | 482 | 482 | 482 | 484 |
| d3 | 9,365 | 7,137 | 7,137 | 7,137 | 7,137 | 7,362 |
| d4 | 14,240 | 3,541 | 3,539 | 3,541 | 3,541 | 9,370 |
| d5 | 392 | 392 | 392 | 392 | 392 | 392 |
| d6 | 853 | 826 | 826 | 826 | 826 | 833 |
| d7 | 4,247 | 4,155 | 4,155 | 4,155 | 4,155 | 4,164 |
| d8 | 2,217 | 2,199 | 2,199 | 2,199 | 2,199 | 2,206 |
| d9 | 1,770 | 1,765 | 1,765 | 1,766 | **1,767** | **1,770** |
| d10 | 629 | 595 | 595 | 595 | 595 | 601 |

Only six of 20 case–budget pairs reached a competitive round. Obligation reordered all 37 such rounds and recorded 304 visits using feedback. The only endpoint gain was tight d9. In the 60-founder joint study, obligation lost one floor point on `obligation5-009` against both ordinary and shuffled scheduling. Deducting only the changed-cover selector's work from the ordinary d1 and d4 budgets reproduced both losses in the table.

On d9 at 100M the new order excluded targets 1,763 and 1,764 in three pairs each. The ordinary order took five and thirteen. Actual verification cost rose from 46.59M to 49.00M. The original shuffle plus eight adjacent seeds gave floors between 1,764 and 1,766. In a [post hoc ablation](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/ablation/README.md) with independent replay, charging the scheduler but preserving the order gave 1,765. Ignoring costs or freezing both prices and costs gave 1,766. Freezing only prices gave 1,765 and freezing only costs gave 1,766. The full adaptive result of 1,767 depends on the later tests in this case.

The proof path is sensitive to its budget. A supplemental 95M run started cutoff pricing from 1,766 instead of 1,763 and reached 1,769 versus 1,768 ordinary and 1,767 shuffled. At 500M every policy closed d9. Only d5 and d9 reached verified optima in this protocol. Treat the ablations as a mechanism check on one selected case.

## Is there additional directed spectral signal?

The [nested grammar study](overlap_trials.md) retains 12 pilots, 120 training and 80 held founders. All 848 unscreened native measurements agreed with exhaustive scoring of 8,480 singles and 38,160 pairs. On held founders 146 of 160 observed prefixes had a change involving at least three contacts. On 634 persistent arrows the filtered temporal difference was nonzero even though the direct arrow indicator did not change.

The [prediction study](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/geometry/README.md) gives each founder two forecast windows. For each of ten conditioning contacts x, predict the best partner y among nine alternatives one donor later. Regret is the loss of future conditional gain relative to the best future partner, averaging all tied choices. The models see only the preceding two stages. The held test has 1,600 queries and 14,400 ordered outcomes. All training fits and projections use training founders only.

| Information available | Mean regret ↓ | Root mean squared error ↓ |
|---|---:|---:|
| Latest gain | 0.62485 | 0.83450 |
| Price history | 0.52708 | 0.74789 |
| History + direct graph features | 0.51552 | 0.74870 |
| Direct + first correction | 0.51177 | 0.74867 |
| Direct + filtered response | 0.51052 | 0.74889 |
| Direct + first correction + filtered response | 0.51677 | 0.74901 |

Price history reduced regret by 0.09776 points with paired 95% interval 0.05030 to 0.14486. The primary comparison added the residual filtered response to the first correction. Regret rose by 0.00500 with interval −0.009375 to 0.019375 over 4,000 held-founder resamples. Fifteen of 32 displaced-feature refits matched or beat the full model. The filter has measurable variation beyond the simple motifs, but little demonstrated predictive value. These designed interactions are nonnegative, with asymmetry from unequal singleton gains. All focal contacts persist. The prediction test makes no search admissions.

## Next experiments

1. Test the reserve on long natural trajectories with frequent guide changes. Track verifier work distributions by receipt type and grammar size. Measure the loss from delaying a useful guide as well as the final gap.
2. After exchange, gate a second measurement on a new root or newly reachable contact. Price the gate and compare against straight exchange with the same reserve. Preserve an exploration fraction to detect missed repairs.
3. For the proof queue, predict both the chance of eliminating the active target and the verifier cost of the resulting receipt. Match schedules on actual production and replay cost across several caps.
4. For temporal discovery, use signed conflicts, root switches and lost contacts. Compare a history predictor with a residual spectral model on matched future interventions. Track missing support explicitly and include later checked trees and verified intervals in the outcomes.

## Reproduction

The [local archive](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/README.md) contains pinned executables, study protocols, claim-by-claim receipts, the supplemental comparison drivers and validation logs. The 480 main runs, 420 supplemental controls, 480 reserve runs and 240 fresh confirmations are separate. One founder occurs in several schedules. The d-series runs and the overlap generator use different inputs.

To run the eight initial arms and both independent local price checks from the checkout, set INSTALL to a public Larch3 installation containing the binary and replay helper. Use Python with NumPy and a new output directory.

```sh
export OPENBLAS_NUM_THREADS=1
out=$(mktemp -d)
python3 -B docs/atg/obligation_trials.py "$out/study" --install "$INSTALL" --workers 4
python3 -B docs/atg/obligation_report.py "$out/study" "$out/report"
python3 -B docs/atg/obligation_oracle.py "$out/study" --out "$out/oracle"
python3 -B docs/atg/overlap_trials.py "$out/overlap" all
python3 -B docs/atg/overlap_trials.py "$out/overlap" native "$INSTALL/bin/larch3"
python3 -B docs/atg/overlap_trials.py "$out/overlap" verify
python3 -B docs/atg/overlap_geometry.py "$out/overlap/series.jsonl" "$out/geometry" --test
```

The [public regression](../../tests/topology_certify/obligation.py) covers exhaustion, deferral thresholds, final proof selection, unchanged prior and G4 behavior, cost ordering, matched shuffles and replay. The archived [proof experiments](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/proofs/README.md) and [ablation](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/ablation/README.md) include their own commands.
