# When to repair a newly enriched grammar

15 December 2026 · [Native implementation](NATIVE-DIRECTED.md) · [Earlier hypothesis](../../../ogi-phylo-results/atg-directed.myNed8cQ/REPORT.md) · [Main study](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/report/audit.json) · [Request-only comparison](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/timing/contrasts.tsv)

**The most promising intervention is a singleton repair immediately after the first named request.** On 60 fresh generated founders a screened request-only policy reduced summed verified gap from 5,171 to 5,078 versus the existing slots schedule. It used 11.14M additional routing units. Four founders improved, 56 tied and none worsened. Relative to exchange, the same endpoint vector won seven times, tied 44 and lost nine. A few large savings dominate the aggregate. Keep these options experimental.

## Protocol

The [runner](directed_trials.py) generated 30 five-choice and 30 seven-choice founders from a new seed range, added a resampled quarter of the columns, permuted the sites with their reference, and alternated donor order. The [input plan](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/study/PLAN.json) and [run manifest](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/study/run.json) pin the inputs, controls and build before evaluation. This measures transfer within the existing stress families. It does not establish performance on natural alignments.

Each founder ran 14 schedules, four one-job searches, 12M lifetime route work, 5M per automatic proof attempt, a 120-second wall limit and the same search seed. The discovery panels had eight seats except the nine-seat parent control. Independent flat triples were off. Monitored arms had a 3M cap per observation, 40 tracked contacts and one monitored round. The extra three request-only arms reuse these same founders as a follow-up ablation. They are not another holdout.

The [main runs](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/report/runs.tsv) cover 840 trajectories and 5,300 independently replayed proof receipts. The [timing runs](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/timing/runs.tsv) add 180 trajectories and 1,150 receipts. No main run closed its global interval. Each sum uses the same founders. Lower gap is better. Work in the tables is lifetime route work in millions. The priced objective adds 0.2 per million route units, a research preference. Proof production, verification, admission, search and replay are measured separately. Additional proof attempts can raise total cost despite equal routing caps.

## P0. Price at the request boundary

[All totals](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/report/totals.tsv) · [Paired contrasts](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/report/contrasts.tsv) · [Access stages](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/report/stages.tsv) · [Timing totals](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/timing/totals.tsv)

| Schedule | Upper | Floor | Gap | Work M | Cap reached | Priced gap |
|---|---:|---:|---:|---:|---:|---:|
| Exchange | 20,166 | 15,028 | 5,138 | 444.30 | 5 | 5,226.86 |
| Positive only | 20,166 | 15,026 | 5,140 | 461.41 | 10 | 5,232.28 |
| Slots | 20,196 | 15,025 | 5,171 | 464.66 | 9 | 5,263.93 |
| Slots with all four observations | 20,206 | 15,025 | 5,181 | 494.45 | 21 | 5,279.89 |
| Four observations and new singleton | 20,113 | 15,025 | 5,088 | 498.89 | 25 | 5,187.78 |
| Four observations and screened new singleton | 20,103 | 15,025 | 5,078 | 499.12 | 21 | 5,177.82 |
| Request observation alone | 20,201 | 15,025 | 5,176 | 473.14 | 13 | 5,270.63 |
| Request-only singleton | 20,103 | 15,025 | 5,078 | 477.62 | 12 | 5,173.52 |
| Request-only screened singleton | 20,103 | 15,025 | 5,078 | 475.81 | 11 | 5,173.16 |

The [oracle](directed_oracle.py) checked all 1,200 main access calls, 4,200 root rows and 785,716 pair entries against independently enumerated named trees with Sankoff costs including the UA edge. Across stages and arms the unrestricted optimum beat the two-contact price on 345 calls. [Full diagnostics](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/oracle/SUMMARY.json)

The special result is at the request. The 60 incumbent scores summed to 23,858. One optional contact brought this to 23,635, equal to the full grammar optimum on every case. The [request-only oracle](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/validation/timing_oracle.log) repeated the check over 44,568 derivations per arm. Every one of the 20 strict repairs was admitted. Restricting to newly available contacts, allowing any singleton and allowing pairs produced identical gaps and work on the three unscreened full-monitoring arms. There is no evidence for paying extra to distinguish these menus at this stage on this cohort.

All repaired schedules saved 223 at the request and 211 after search 1 relative to slots. The 93-point final saving on the screened policy came from `directed5-002` (9), `directed7-013` (29), `directed7-025` (33) and `directed7-028` (22). Removing any single founder left 60–93. A 10,000-draw within-family paired bootstrap for the full screened policy versus slots gave [9, 197]. Versus exchange, its summed saving was 60 with interval [−35.0, 165]. Intervals are exploratory and unadjusted for multiple comparisons. The request-only screened run reproduced all 60 gaps of that full screened policy. Observation alone can displace useful later work. The request-only singleton saved 98 versus the matched request-only observation.

The screen eliminated 1,733 of 1,816 missing marks at the request. It reduced request-only access work from 40.08M to 22.60M, a 43.6% reduction. The lifetime saving was only 1.81M because later producers could use the released allowance. Censoring reached 235/240 individual roots for higher-degree entries. Preserve an unscreened diagnostic arm for root histories. In the [separate native screen checks](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/screen/README.md), 223,616 optional prices matched across 468 inputs. Chart plus screen work rose 12.4% at the earlier watch cohort's first fork and fell 60.3% after the request.

The request-only screened policy used 386 proof attempts versus 379 on slots. Proof production rose from 1,712.41M to 1,744.91M and verification from 396.74M to 404.15M. Against exchange's 358 attempts, the corresponding differences were larger. No equal-wall-time speedup is inferred. A fixed whole-run proof allowance and a search-only alternative are useful controls before any default change.

## P1 and P3. Conditional discovery and evolving roots

[Directed geometry](directed_geometry.py) · [Motion](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/geometry/motion.tsv) · [Conditional measurements](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/geometry/contexts.tsv) · [Filter summaries](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/geometry/summary.json)

| First producer | Repair | Named request | Final gap | Route work M |
|---|---:|---:|---:|---:|
| Positive | 38,402 | 23,785 | 5,140 | 461.41 |
| Random reservations | 38,222 | 23,808 | 5,208 | 462.49 |
| Slots | 37,458 | 23,858 | 5,171 | 464.66 |
| Parent, eight places | 37,384 | 23,830 | 5,153 | 479.17 |
| Parent, nine places | 37,331 | 23,824 | 5,151 | 482.33 |
| Context, eight places | 37,331 | 23,824 | 5,156 | 485.33 |

The context rule used 1,530 partner checks, including 870 distinct-slot triples. It found 75 directed arrows requiring the hub, comprising 45 one-way cases and 15 reciprocal pairs. First repairs saved 1,071 over positive on 58 founders and 127 over slots on 21. The nine-place parent control matched every first price. Context spent 2.99M more lifetime work than that control and lost five points on one founder. A cheap full-parent pass remains a strong control wherever the whole local menu fits.

The [family deletion test](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/families.tsv) found that 44 of the 58 fresh improvements required one specific neutral permission and 14 required a pair. On 52 earlier finite pools, the corresponding counts were 12 and four. In all 74 informative cases, one minimal set sufficed at both the strict improvement and minimum-price thresholds. These panels exhibit complementarity and fragility. They provide no measured example of an opportunity surviving every individual deletion but disappearing when the whole family is removed.

In the observation-only series, every first request introduced a new winning root at all three access degrees. The 180 older roots kept their prices at every degree. All 104 measured older-root arrows persisted while all 34 envelope arrows visible after repair vanished. Fourteen of 42 measured envelope interaction changes crossed the request boundary with both singleton gains unchanged. Competition can hide a stable opportunity. Decaying its history without retaining root identity would lose that distinction.

Across the repeated schedules the 392 overlapping filter evaluations were all isolated reciprocal births or deaths. In the measured orientation their unit-scale filtered response was W/4. There were no changed spatial neighborhoods spanning at least three interacting contacts in this comparison. The exact synthetic tests distinguish richer wiring. The experimental graphs offer no basis yet for promoting a native spectral gate. Collect larger overlapping menus and measure delayed value conditional on direct motion before training one.

## P5. Changed-cover nominations

In the [fresh proof timelines](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/report/proof.tsv), changed and shuffled schedules each spent 29.32M on cover comparisons and nominated 629 priority cuts. Of these, 629 and 116 respectively were new. The changed order produced 1,274 priority receipt-case observations versus 1,063 for shuffle. Both arms finished at exactly the same gap on every founder. Both lost one floor point on five founders relative to default slots, for sums of 15,020 lower and 20,196 upper. The direct nomination effect is real. More observations did not improve proof progress within the cap.

The [d-series controls](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/proofs/runs.tsv) used shared donor admission, zero searches, zero extra proof candidates and 500M work per automatic proof. The main question was whether changed-cover priority improved verified bounds. The table gives the common result of ordinary, changed and shuffled scheduling. The separate [frozen optimizer study](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/frozen/runs.tsv) priced both new neutral producers on 18 historical menus. Neither found a hub on the ten d-series menus. These are bounded comparisons on specified inputs, not claims about the best historical trees.

| Input | Verified floor | Verified upper | Gap |
|---|---:|---:|---:|
| d1 | 10,854 | 11,870 | 1,016 |
| d2 | 484 | 493 | 9 |
| d3 | 7,362 | 9,365 | 2,003 |
| d4 | 9,370 | 14,240 | 4,870 |
| d5 | 392 | 392 | 0 |
| d6 | 833 | 853 | 20 |
| d7 | 4,164 | 4,247 | 83 |
| d8 | 2,206 | 2,217 | 11 |
| d9 | 1,770 | 1,770 | 0 |
| d10 | 601 | 629 | 28 |

Across these ten runs per arm, 600 covers had been introduced. Among 306 nominations per arm, 77 ordinary, 205 changed and 68 shuffled nominations were new. Cutoff observations numbered 105, 115 and 104 respectively. Only d5 and d9 closed, in every arm. The scheduling experiment added no new global minimum proof.

The larger [FH grammar](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/proofs/extended-FH/runs.tsv) exposed the memory limitation of a dense index. The final sparse implementation compared 12,694 previous and 28,774 current covers at 50,778,996 bytes peak and 81,955,348 work. Changed priority nominated 12 new covers versus 8 ordinary and 7 shuffled. There were no matching receipt cases. All three 4B-work schedules verified 52,243–59,416 after allowing 390 seconds for each complete run. The initial 210-second runs had insufficient verification time. The [Startmat donor](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/proofs/final-Startmat/runs.tsv) remained pending at the chart limit. No changed comparison was available, and no global interval was verified there. On the separate frozen FH menu, both discovery modes retained the positive fallback at 59,414 versus slots at 59,415. Both matched 59,412 on FHB.

## Verification and reproduction

The locked main experiment used build `94ef561e`. The timing run used `d599cc94`, adding request-only selection and sparse large-cover indexing. A [repeat check](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/validation/lineage.log) on four founders across all 14 original arms matched the earlier literal hashes, route charges, committed grammars, proof lists and endpoints. All 1,076 main, timing and repeated ledgers passed lineage extraction. The first d-series tests used the original dense selector. [Dense versus sparse checks](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/proofs/sparse_compare.log) confirmed the same selections there. The final large-input runs used the sparse implementation. See [public tests](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/validation/release-public.log) and [repository tests](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/validation/release-private.log).

Use Python with NumPy from the checkout root. The following commands reuse the archived runs and write independent graded tables in a new directory. The native frozen driver and the geometry check require the sibling input archives.

~~~sh
Q=../ogi-phylo-results/atg-directed-native.3Ugjqv0r
export OPENBLAS_NUM_THREADS=1
D=$(mktemp -d)
python3 -B docs/atg/directed_report.py "$Q/study" "$D/report"
python3 -B docs/atg/directed_oracle.py "$Q/study" --out "$D/oracle" --workers 2
python3 -B docs/atg/directed_geometry.py "$Q/study" "$Q/geometry" --test --check
python3 -B docs/atg/directed_families.py "$Q/study" > "$D/families.tsv"
cmp "$D/families.tsv" "$Q/families.tsv"
python3 -B docs/atg/directed_frozen.py "$(realpath "$Q/frozen")"
~~~

To recapture with an installed public release, set INSTALL to its absolute prefix. Use a fresh directory. Driver manifests pin their executable and paths. The [P5 capture](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/proofs/study.py) and [independent grader](../../../ogi-phylo-results/atg-directed-native.3Ugjqv0r/proofs/grade.py) are in the results archive.

~~~sh
D=$(mktemp -d)
python3 -B docs/atg/directed_trials.py "$D/study" prepare
python3 -B docs/atg/directed_trials.py "$D/study" run --install "$INSTALL" --workers 8
python3 -B docs/atg/directed_report.py "$D/study" "$D/report"
python3 -B docs/atg/directed_timing.py "$D/study" "$D/timing" --install "$INSTALL" --workers 8
python3 -B docs/atg/directed_frozen.py "$D/frozen" --binary "$INSTALL/bin/larch3" --cpus 3,4
~~~

Choose available CPU IDs for the frozen driver. The next comparison should test the inexpensive post-request singleton across other producer families, including exchange, while keeping total proof and search allowances fixed. For the certifier, evaluate whether a nominated cover actually resolves a remaining obligation per unit of verifier work before spending additional proof budget on novelty.
