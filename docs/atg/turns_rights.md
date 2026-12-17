# Adaptive turns and physical label repair in one growing grammar

**Racing the cursors in a shared grammar matched every terminal score of a two-session race and used 23.2% less work.** Outside information also made the search for useful endpoint labels far cheaper in candidate count. A width-two chart recovered every available immediate improvement on these small panels. The two findings concern [previously seen challenges](cursors_rights.md), with no independent validation or d1–d10 record claim.

## Paid turns

The [design](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/plan.json) reused the original 14 qualifying founders of seed 7719323 and the later nine of 7719457. The latter group keeps the archive name `fresh`. A is a strict winner over the incumbent-only NNI nominee B when scanning parents through excess four. Every arm receives both physical donors A then B. Search uses seed 788039, immediate paths, 5M path work, four continuous two-job slices, 3M proof work and 59M per verification with 60M total.

Ordinary merged search follows the best shared witness. Alternate serves each cursor in turn. Race and gain each buy one slice per cursor. Race then selects the lower local price. Gain selects the lower price after subtracting that cursor's most recently observed slice gain, floored at zero. Both policies prefer the first cursor on ties. Reverse changes cursor order while keeping donor order fixed.

| Arm | Earlier 14 at 8 jobs | Work | At 256M | Later 9 at 8 jobs | Work | At 256M |
|---|---:|---:|---:|---:|---:|---:|
| Ordinary merged | 4,121 | 1.178B | 4,137 | 2,682 | 0.990B | 2,715 |
| Alternate | 4,114 | 1.352B | 4,131 | 2,680 | 1.090B | 2,715 |
| Race | 4,114 | 1.259B | 4,130 | 2,674 | 1.062B | 2,709 |
| Gain | 4,112 | 1.326B | 4,129 | 2,677 | 1.086B | 2,712 |
| Gain reversed | 4,112 | 1.318B | 4,129 | 2,674 | 1.090B | 2,709 |
| Earlier separate race | 4,114 | 1.693B | 4,139 | 2,674 | 1.329B | 2,712 |

The [work cuts](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/grade/totals.tsv) count completed publications by 256M work per founder, including acquisition, both scans, profiling, chart, trace, membership, producer, publication, proof and internal verification. This retrospective cut allows later work on the trajectory. The shared race completed 14 more jobs within these cuts than the separate race. Retained verified floors at eight jobs and 256M were unchanged across new arms, summing to 2,732 on 13 earlier founders and 1,572 on eight later ones. Two founders lacked a verified floor. Native replay checked tree and proof ownership independently.

Against merged search, race at eight jobs won/tied/lost 4/9/1 and 2/7/0. Approximate 95% [paired bootstrap intervals](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/grade/paired.tsv) for score differences were [−36, 19] and [−20, 0]. The early tradeoff matters. After four jobs the race was *behind* merged search by 17 and 19. A short horizon can favor concentrating the work.

The 161 primary and 138 additional paid runs cover all eight orders that serve each position once before revisiting either. [Replaying the chosen order](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/schedules/regret.tsv) reproduced every adaptive terminal grammar and witness digest. With hindsight the best final two turns reach 4,094 and 2,674. Of the earlier race shortfall of 20, forcing the third choice while optimizing the fourth costs 13, and the final choice costs another seven. Gain reduces these to 13 and five. It also loses three on later test-022 by switching back to A at the last turn. Reversing the initial order removes this loss. The next forecasting target is the **remaining gain after a full intervening turn**, especially at slice three.

## Incremental forecast for relabeling

`turns_rights_chart.py` projects existing physical rights onto child partitions. Each coherent subtree message carries both incoming-state costs per weighted reference-biallelic pattern. Leaves charge disagreement, siblings sum, and a parent-state transition takes the minimum of matching and flipping at cost one. The universal ancestor fixes the reference. The same subtree backs every pattern in a retained row.

Independent site minima give an optimistic inside vector. For an outside vector, add the other siblings' optimistic inside vectors to the parent's outside costs, minimize over incoming parent alternatives and cross the parent edge. Rank each partial assembly by the sum of within-site minima after adding this context and yet-unfilled sibling slots. The direct control drops the outside contribution except at the fixed reference. Keep at most K distinct conditional vectors per partial product. A child slot can pool many alternatives, then crosses at most K by K rows. This bounds product size independently of the number of complete trees. Pruning can discard the optimum.

New arcs dirty their ancestors. Propagate changed outside messages downstream and changed survivors back up. The implementation scans the partition order and only recomputes affected messages. Across 368 adaptive updates after initialization, 2,852 of 23,208 internal partitions needed inside recomputation, 13,657 received outside checks and 12,743 needed a fresh beam. In 78 updates the beam stayed untouched. Each incremental width-eight result agreed with cold recomputation. Scale to large, multiallelic grammars remains untested.

| Setup | Historical hits / 30 | Saving / 69 | Adaptive hits / 42 | Saving / 92 | Adaptive candidate rows scored |
|---|---:|---:|---:|---:|---:|
| Direct K1 | 20 | 57 | 26 | 72 | 41,803 |
| Outside K1 | 21 | 49 | 30 | 68 | 42,359 |
| Outside K2 | 30 | 69 | 42 | 92 | 52,151 |
| Direct K4 | 22 | 61 | 30 | 80 | 72,473 |
| Outside K4 | 30 | 69 | 42 | 92 | 76,003 |
| Direct K8 | 27 | 66 | 38 | 88 | 105,794 |
| Outside K8 | 30 | 69 | 42 | 92 | 114,284 |

The matched K4 and K8 controls isolate the contribution of the outside message. K2 is an exploratory smaller setting with no matched direct K2 measurement. The 276 historical observations include merged and both alternating orders at jobs 0, 2, 4 and 8. The 460 adaptive observations cover race and gain, both orders, at jobs 0, 2, 4, 6 and 8. Repeated states contribute multiple times. Hits and savings use the best of the incumbent and the proposed witness. The [adaptive grader](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/dynamic/exact.tsv) enumerated small named languages only after locking the donor menu. The largest envelope had 1,283 topologies. Both the exact envelope optimum and sitewise heuristic concern a restricted label relaxation. **Neither provides a global lower bound.**

## Physical admission

The primary K8 forecast specifies one coherent shape. A second dynamic program chooses existing endpoint labels on it to minimize absent physical edges. The proposer looks for actual donors containing the required partitions and changes endpoint labels in place. A bit-mask cover minimizes donor count, then the sum of added-edge counts, then literal debt. The library caps missing edges at 12 and remains exponential in that small number. Ordered donor trees, leaf observations and stored labels are checked on serialization. All changes must come from the same existing partition. This approach never submits the forecast topology directly.

The 72 triggers reduced to 19 distinct founder, depth, source-byte and witness-byte combinations across 10 founders. All 22 changed donors were admitted. The resulting shared chart matched the prepayment price at every checkpoint, **5,644 → 5,603** summed over the 19. Resubmitting the same original physical donors admitted none and exactly matched no-donor continuation. In these [91 controlled runs](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/report/summary.tsv), each checkpoint is restored once per arm, followed by enough jobs to reach eight. These are new sessions. Pinned arms preserve the old physical witness as the starting cursor and reset the producer clock.

| Continuation | States | Job 8 sum | Native suffix work | Fresh verified floors |
|---|---:|---:|---:|---:|
| No donor | 19 | 5,527 | 740.8M | 18 |
| Original donors | 19 | 5,527 | 746.9M | 18 |
| Relabel and follow the repaired chart | 19 | 5,525 | 701.5M | 17 |
| No donor, pin old position | 17 | 4,885 | 672.6M | 17 |
| Relabel and pin old position | 17 | 4,885 | 674.3M | 16 |

Native work starts at restart. Separate measured CPU times were 1.92 s for historical and 4.23 s for adaptive primary chart calls, excluding decoding and acquisition, plus 2.58 s for donor construction. The combined workload and hardware load varied. The table excludes these Python expenses and independent external replay.

Of three wins and one loss from following the repaired chart, two wins already occurred at job eight. Among the 17 states with jobs left, the ordinary no-donor sum was 4,883 versus 4,885 after repair. [Later test-038 at four jobs](../../../ogi-phylo-results/atg-turns.jvVVmx1v/rights/bridge/runs/trial-003/) improved 417 to 416 on admission, then reached 413 while its displaced path reached 409. Pinning restored 409. On earlier test-058 the new chart reached 250, while either pinned version and ordinary continuation reached 252. Pinning both versions always gave the same pairwise final score. Existing endpoint labels offer a reliable immediate gain here, with the remaining opportunity cost dependent on which trajectory survives.

Proof ownership also matters. On earlier test-033 the restarted proof on trial-015 reached 112 without admission and 77 after repair. On trial-018 a verified 112 became unavailable after repair exhausted the verification allowance. The other 16 paired fresh floors matched. An independently verified retained receipt on the same observations and reference would still constrain the new tree. These results favor keeping independently verified owners through every restart. The next controlled comparison should reserve endpoint repair for the last publication or preserve the previous trajectory as a separately schedulable cursor when admitting it early.

## Replay

From `docs/atg`, use the existing sibling archives and the pinned cursor build. Python 3.12+ and NumPy are required. The commands below check saved calls and rerun deterministic analysis. Each native purchase already ran the installed independent replayer. The original acquisition manifests and source snapshots for the two files with subsequent import or whitespace formatting are under `rights/bridge/purchase`. The current checks compare to the identical saved numerical tables.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
D=$(realpath ../../../ogi-phylo-results/atg-turns.jvVVmx1v)
python -B turns_rights_test.py
python -B turns_rights.py "$D" --check
python -B turns_rights.py "$D" --extra --check
python -B turns_rights_grade.py "$D" --check
python -B turns_rights_grade.py "$D" --extra --check
python -B turns_rights_screen.py "$D" --check
python -B turns_rights_screen.py "$D" --adaptive --check
python -B turns_rights_bridge.py "$D" --check
python -B turns_rights_transfer.py "$D" --check
python -B turns_rights_pay.py "$D" --check
python -B turns_rights_report.py "$D" --check
```
