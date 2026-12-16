# Shared shape pricing on d1–d10

**All eight open records held.** No new lower bound exceeded the strongest [previously verified interval](diverge_intervals.tsv). The [new record table](../../../ogi-phylo-results/atg-response.ipIBLdJA/records/intervals.tsv) exactly reproduces the previous file and keeps each earlier lower and tree owner. Only d5 and d9 are certified minima. This study did no upper-tree search.

The most informative result came from testing **3,224 violated shape inequalities against three frozen C3 relaxations**. Every inequality ruled out the price vector used for its discovery. Every enlarged relaxation still admitted a different vector with the same rounded objective. This explains how a large supply of violations can coexist with zero gain. It also suggests a more selective discovery experiment.

## Matched native trials

[Driver](response_records.py) · [Paired results](response_records.tsv) · [All trials](../../../ogi-phylo-results/atg-response.ipIBLdJA/records/trials.tsv) · [Independent replay](../../../ogi-phylo-results/atg-response.ipIBLdJA/records/receipts.tsv)

Each comparison gave the two commands the same named observations, starting proof and limits. A call allowed 120 billion work units, 4 GiB and 480 seconds, including intake, discovery, replay and publication. The additional independent verifier ran in a separate process. The C3 control used `joint --widen`. The joint command used `joint --widen-shapes`. Each pass could explore 512 four-tip, 256 five-tip, 48 six-tip and six seven-tip panels. Early stops and duplicate suppression can reduce these counts. There was no external portfolio selection.

| Starts | Calls per method | C3 work, billions | Joint work, billions | Joint shape rows admitted | Joint receipts emitted |
|---|---:|---:|---:|---:|---:|
| Eight open records | 8 | 48.242 | 68.484 | 28,397 | 3 |
| Three older partitions | 3 | 24.658 | 29.571 | 10,073 | 3 |

All 11 pairs completed. The C3 results reproduced the six previously published [incremental receipts](diverge_wide.md) byte for byte and the other five decisions. The new shape search admitted 38,470 rows over the eleven calls. No shape primitive survived into any of the six emitted joint recipes, even as a zero-mass ingredient of a rounded cut.

On each of the eight open records we allowed five passes, width 16 and up to 24,000 groups per pass. The d1, d3 and d4 producers emitted verified ties. On d2, d6, d7, d8 and d10 both methods retained the independently checked starting bound without publishing a replacement. Distinct tree and proof owners remain important on d7 and d8.

The older v2 starts allowed four passes at width 10 and 12,000 groups. These measure reconstruction from a smaller bank. The strongest existing bound on each input remains the comparator.

| Case | Older v2 | C3 | Joint | Joint minus C3 | Historical record |
|---|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,982 | 10,971 | −11 | 10,999 |
| d3 | 7,771 | 7,806 | 7,805 | −1 | 7,931 |
| d4 | 10,920 | 10,946 | 10,942 | −4 | 11,039 |

Admitting valid inequalities can steer the later search toward a weaker published recipe. Only three of the fifteen numerical solves converged in **each** older-start arm. A change to the pool can alter the pivot sequence, subsequent projection choices, cuts and integer repair. The comparison cannot assign a causal share of the losses to any one of these mechanisms.

### Hold the panel size fixed

We also restricted the joint command to one named panel size per run. Each size retained its usual panel allowance. All twelve calls started from the strongest d1, d3 or d4 receipt and returned verified ties with no retained shape row. The differing allowances preclude ranking intrinsic computing costs by panel size.

| Named tips | Panels examined | Shape rows admitted | Converged solves of 18 | Work, billions |
|---|---:|---:|---:|---:|
| 4 | 6,542 | 6,654 | 5 | 53.307 |
| 5 | 3,840 | 5,347 | 6 | 53.580 |
| 6 | 720 | 1,022 | 9 | 47.991 |
| 7 | 90 | 145 | 9 | 45.063 |

## Delay the shape proposals

[Second-pass driver](response_records_late.py) · [Results and costs](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-late/trials.tsv)

We restarted from each verified C3 result in the older-start table. Both branches received an additional pass at width ten, one group and ordinary cut discovery. One branch could also price twelve seven-tip panels. This was an exploratory extra budget. The second C3-only branch controls for the additional pass.

| Case | First C3 result | Extra C3 | Extra C3 with shapes | Shape rows admitted |
|---|---:|---:|---:|---:|
| d1 | 10,982 | 10,984 | 10,984 | 24 |
| d3 | 7,806 | 7,815 | 7,815 | 12 |
| d4 | 10,946 | 10,950 | 10,950 | 23 |

The three gains over the restart inputs were fully reproduced without shape proposals. Both methods excluded every shape row in the final packing. Combined work across the three two-step searches was 28.942 billion with the ordinary restart and 29.051 billion with the shape restart. Neither total includes verification by external processes.

## Why thousands of violated inequalities need not improve a bound

[Finite LP driver](response_records_pool.py) · [Separator audit](../../../ogi-phylo-results/atg-response.ipIBLdJA/search/README.md) · [Exact objectives and replay](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-pool/matrix.tsv)

This is a separate control on the [historical finite banks](flow_bank.md). It fixes all the older inequalities and cuts, including unused alternatives absent from the compact native receipts. Each bank has an exact packing and a nonnegative vector of site and occurrence prices matching its objective. The latter is a dual certificate for the packing LP.

For each input we nominated one batch of shape rows against that same vector. A four-state Sankoff enumeration reconstructed each debit. For every proposal the debit strictly exceeded the weighted sum of the old site prices in rational arithmetic. We then added **all** the rows from that batch, resolved the LP, and checked a new candidate dual against every inequality using rational numbers. Native replay checked the resulting packing separately.

| Bank | Original rows | New rows | Positive site prices before → after | Increase in dual objective | Rounded LP optimum |
|---|---:|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-pool/d1/dual.json) | 11,810 | 1,130 | 287 → 450 | 0 | 10,999 |
| [d3](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-pool/d3/dual.json) | 6,037 | 968 | 237 → 396 | < 0.000000000001 | 7,931 |
| [d4](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-pool/d4/dual.json) | 4,265 | 1,126 | 155 → 290 | 0 | 11,039 |

On d1 and d4 the original rational packing and new feasible dual have identical objective. On d3 the feasible dual lies less than one trillionth above the packing. Their ceilings coincide. These witnesses constrain only the continuous relaxation on each specified pool. Further cuts, a new pass at different prices or other support choices may increase an endpoint. The vectors need not describe any legal tree.

### A separator that accounts for multiple optimal price vectors

The minimum of each row's violation over a set of earlier optimal price vectors is a useful first screen. A stronger test looks for a **mixture** of inequalities that stays violated across their convex hull. For a row $a_r x\ge h_r$, write $g_r(x)=h_r-a_r x$. Given a finite list $X$ of feasible price vectors at the current optimum, compute

$$
\max_{p\ge0,\ \sum_r p_r=1}\ \min_{x\in X} \sum_r p_r g_r(x).
$$

If this is positive, linearity excludes the whole convex hull of $X$, even if no single row does. Minimize the same weighted violation over the full old optimal face. A nonpositive result supplies another price vector to add to $X$. A provably positive result excludes every old optimum. This justifies testing a bundle at fixed admission count. It still takes a feasible packing and independent replay to establish a stronger global floor. The three experiments above tested individual batches and leave this iterative approach open.

## Reproduction

Use the sibling results archive and Python with NumPy and SciPy. Run from the checkout with an empty destination directory. The primary driver checks 18 distinct historical packages with the pinned earlier verifier. The 34 discovery calls, six short restarts and three finite-bank checks used the archived study binary in `build1`. Its digest is in each run manifest. The later `build2` can include the complete panel when there are at most 64 informative sites and seven distinct profiles. The [d-series counts](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-final/counts.tsv) all exceed 64 informative sites. A [separate replay](response_records_final.py) with this build checked all [21 distinct source and proof pairs](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-final/receipts.tsv) among the 33 emitted files. The reported discovery work and decisions are from the earlier build. To replay the primary study from scratch and compare every saved file, run the last command.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
A=../ogi-phylo-results
P=$A/atg-response.ipIBLdJA
B=$P/build1/larch3
D=$(mktemp -d)
python3 -B docs/atg/response_records.py "$A" "$D/records" --binary "$B"
python3 -B docs/atg/response_records_late.py "$A" "$D/late" --binary "$B"
python3 -B docs/atg/response_records_pool.py "$P/search" "$D/pool" --binary "$B"
python3 -B docs/atg/response_records_final.py "$P" "$D/check" --binary "$P/build2/larch3"
python3 -B docs/atg/response_records.py "$A" "$P/records" --binary "$B" --verify
~~~
