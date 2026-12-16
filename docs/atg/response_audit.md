# Which donors separate the actions?

The [prospective schedules](response_schedule.md) compare whole queues and charge for the actual forecasts. This supplement studies the structure and cost of obtaining those forecasts, plus the outcome of taking a representative from **every** class regardless of budget. None of its alternative forecasts changed those queues.

## Distinguishing scenarios

For a fixed founder let \(F(a,s)\) be the predicted named topology selected by action \(a\) upon arrival of donor \(s\). The same \(s\) applies to all twelve actions. For each of the 66 unordered pairs set

\[
D_{ab}=\{s\mid F(a,s)\ne F(b,s)\}.
\]

A subset of donors preserves the full partition exactly when it intersects every nonempty \(D_{ab}\). This follows by checking equality of two restricted rows coordinate by coordinate. Empty sets represent actions whose predictions agree everywhere. The [exact solver](response_audit.py) drops constraints containing another, then chooses one of the donors of the smallest remaining set and solves the residual problem. The [tests](response_audit_test.py) compare its results with enumeration. The empty selection is correct when every row is identical.

| Menus | Scenario count | Distinct pairs across menus | Minimum common set | Per-menu sizes 0 / 1 / 2 / 3 |
|---|---:|---:|---:|---:|
| Previous 240 | 50 | 7,200 | 22 | 46 / 95 / 90 / 9 |
| Fresh 120 | 50 | 3,859 | 20 | 16 / 46 / 50 / 8 |
| Three flips on first 32 fresh | 60 | 881 | 9 | 6 / 11 / 13 / 2 |

The [small certificates](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/cover.json) are for distinguishing forecasts on a particular finite menu. Computing them used the entire matrix. They provide no advance knowledge of which three coordinates to buy for a new founder. A common subset across a collection of menus is a harder requirement, since each pair in each menu needs its own witness.

Consider donors that copy a top genome from the prefix. Restricting to these 25 scenarios preserved all distinctions on the two-flip menus, while restricting to the 25 freely optimized top genomes lost 1,949 and 1,140 respectively. The three-flip test gives a clear limit to this rule. Keeping only the 30 template-matching scenarios lost 12 distinctions. Keeping only the other 30 lost 276. Even when a subset preserves action classes, probabilities require the multiplicity and mass of every relevant scenario.

The [supplementary lock](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/forecast.json) was made while the primary launch was running, before reading any outcomes. [Selection](response_audit_lock.py) greedily covers distinct pairs on the previous 240 prefix-only forecasts, resolving ties by the first scenario. The first ten cover 6,940 of 7,200 pairs. The full greedy list takes 24 coordinates. The same lock also prices all 60 ways of flipping three slots on the first 32 new prefixes. These are exploratory diagnoses. The original scheduler always predicted with the two-flip law.

## Computing all responses more cheaply

The [cached simulator](response_audit_bank.py) keeps the entire observation vector. It relies on two facts about this generator.

1. For a partition and given physical top genome, the rights of its eight slots completely specify the product of possible words. An arrival with a new top label creates one new word. If all its rights are already present, the earlier winner remains eligible and wins on ties. In other cases it is sufficient to compute the minimum and **all** winners once per partition and combined rights mask. The chart can freely relabel ancestors. Physical top genomes decide which rights are combined before that lookup.
2. Within each slot, for fixed named leaves, topology bit and parent state, [deterministic traceback](realize_trials.py) always returns the same child genome. The implementation checks this consistency across all supplied trees. On tied strict improvements the first newly selected child in native slot order determines the pivot. Previously available children retain their label and partition order. An absent bit appends one new choice, whose rank is already known. The calculation therefore needs no traceback of a hypothetical arriving donor. The tie resolver retains the physical top key and pre-arrival rights separately.

A more general grammar could contain several distinct child labels for one slot and bit. These would require preserving the individual ordered alternatives, or falling back to explicit chart evaluation.

| Recalculation on captured prefixes | Choices compared | Original CPU seconds | Cached CPU seconds |
|---|---:|---:|---:|
| 540 menus, two flips | 324,000 | 32.30 | 8.71 |
| 32 menus, three flips | 23,040 | 2.92 | 0.54 |

All 347,040 choices agreed with [full simulation](diverge_exact.py). All new pre-arrival and future words also matched the sealed forecasts. The [comparison](response_audit_cost.py) alternated execution order, recording each process's own [CPU time](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/timing.tsv) on the same captured record. It includes conditional scoring, scenario generation and resolution of ties. It excludes prefix capture, native branch execution and external verification. The workload ran concurrently with other studies. The measured 3.8-fold reduction in simulator time is a separate implementation result. The scheduled experiment paid the original cost.

The [combined adapter](response_audit_predict.py) exposes the usual ordered probabilities and codes. It passes those codes to [packed refinement](response_intervene_bits.py). For the fresh 120 captured records, it reproduced the entire [sealed forecast](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/preview.npz) including 6,000 scenario probabilities, 72,000 selected words and 360,000 predicted stage scores. A separate [timing pass](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/preview.tsv) used 2.283 CPU seconds. This comparison checks identical numerical forecasts. Their accuracy against native search outcomes is a separate measurement.

## Checking paid work and proof authority

The [native wrapper](response_work.py) charges all grammar session counters and the input, price, recovery, proof production and verification counters. Every paid action starts a separate solver process and external joint replayer. The native process caps proof production at 1,250,000 and internal replay at 7,000,000. The scheduler requires room for 16,000,000 native units before admission, then checks the realized total against that reservation. This is a whole-call validation. It cannot stop other native work in mid-call. A violation would invalidate the comparison.

[Independent reconstruction](response_audit.py) recomputes policy admission, every debit and the set of action requests, then checks the physical installations against their ordered donors. For each action it decodes the observed future donor and uses its partition, slot choices and top genome to identify the matching scenario in the locked table. It extracts the native witness topology by canonical named clades. This check compares a prediction with the **actual** arrival, even when several other hypothetical donors would give the same selected topology. The three-flip check indexes the supplementary three-flip prediction. The prospective three-flip policy had access only to the original two-flip prediction.

The scored tree is checked against every named leaf and the reference edge, including on branches that exhausted a proof allowance. In the 1,440 primary branches, 4,594 of 5,197 proof attempts earned credit. Another 658 attempts were skipped after a proof pool ran out. In 194 branches no certificate interval was available. In 170 others the last admitted receipt gave a higher upper bound than the latest checked tree. Every actual charge, including the cost of unsuccessful proof attempts, enters the comparison.

## Whole-menu diagnostic

The [primary audit](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/oracle/summary.json) reproduced 2,520 installed contacts and all 1,440 pre-arrival and arrival topology predictions. For this diagnostic, take the first member of each class in increasing current price order, even after the policy budget would have run out. A merged pair differs on at least one of the fifty original scenarios but has the same reduced code. The last column counts pairs whose final scores differed within the reduced classes.

| Grouping rule | Actions retained | Founders missed | Lost points | Merged pairs | Terminal disagreements |
|---|---:|---:|---:|---:|---:|
| Current word | 334 | 1 | 14 | 1,141 | 80 |
| Ten sampled scenarios | 422 | 0 | 0 | 543 | 19 |
| Ten historical greedy scenarios | 470 | 0 | 0 | 230 | 5 |
| All 24 historical greedy scenarios | 497 | 0 | 0 | 28 | 0 |
| All 25 template-matching scenarios | 501 | 0 | 0 | 0 | 0 |
| All 50 scenarios | 501 | 0 | 0 | 0 | 0 |

All 4,061 equal-response pairs in the full partition had equal score trajectories beginning at donor arrival. Every pair had unequal native bills. The retained branches cost 3.670 billion of the 10.451 billion total native units, a retrospective reduction of 64.9% before forecasting and external replay. A smaller hitting set that keeps exactly this partition would leave those bills unchanged.

For [founder 087](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/dispatch/test-087.json), eleven actions started with word 441. Both current and response policies bought cross and hold, which finished at 312 and 314. The response policy also bought 0-graft. Scenario 14 changed its selected word from 441 to 132. It went from 390 at arrival to 298 at the end. On a separate branch, 1-graft reached a better immediate 388, then finished at 312. The full response policy spent 57.632 million units including forecasting and external replay, compared with 38.334 million for current.

## Transfer across donor and producer changes

The [three-flip audit](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/triple/summary.json) and [two-job audit](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/producer/summary.json) use the same first 32 founders. In each, the audit recovered all 672 contacts and reproduced all 384 selected words both before and after the arrival under the corresponding donor law. The two-flip and three-flip simulations grouped the very same 1,231 pairs together. The two forecasts have different coordinates, yet they define the same partition on these menus. Every one of those 1,231 pairs had an identical score trajectory within each transfer run. Every pair had unequal native bills.

The ten historically chosen scenarios grouped 1,326 pairs without a terminal disagreement in either transfer. The fixed ten-scenario random sample grouped 1,313 pairs. Of these, 25 had different terminal scores after the three-flip arrival and one after the second producer became available. All these reductions kept the complete menu optimum for each of the 32 founders when allowed to finish every representative. The same was true of using the current topology alone on this subset.

## The transfer run that exceeded its reservation

The first [three-slot launch](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple-first/) failed its equal-budget check. Its 285 completed native calls remain archived separately. The two offending admissions both had space for the prospective reserve of 66 million units. External verification then consumed substantially more than the four seconds allowed in that estimate.

| Founder and first requester | Before | Native | Replay CPU seconds | CPU charge | Total | Excess over 120M |
|---|---:|---:|---:|---:|---:|---:|
| 029, current, 0-split | 39,586,523 | 5,401,539 | 6.860072 | 85,750,900 | 130,738,962 | 10,738,962 |
| 030, full, 0-packed | 40,677,750 | 5,374,706 | 7.164869 | 89,560,863 | 135,613,319 | 15,613,319 |

The transfer experiment restarted from its original inputs and frozen rules with four concurrent workers. The two executions must remain separate. [Overlap checks](response_audit_retry.py) reconstruct the first requests from their actual charges and compare the solver commands, inputs, meters, witness files, score trajectories and proof endpoints across repeated actions.

The [overlap report](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/retry.json) found identical terminal witness bytes, score histories and final proof brackets in all 285 repeated calls. The original four-second estimate was exceeded 19 times on those calls and zero times on repetition. Fourteen of the 30 complete first-pass schedules bought a different sequence of joint requests on repetition. This limits the portability of thresholds based on process CPU.

Only 49 repeated actions matched every native meter. On 235 the replay charge alone changed by between −8 and +110 units, comparing the original to the retry. Elapsed-time fields in the proof text vary in width, which affects the cost of loading a receipt. A small difference can change scheduling near exhaustion. On test-006, 0-packed, the initial proof occupied 291,434 bytes on the [first attempt](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple-first/actions/held/runs/test-006/0-packed/run/LEDGER.jsonl) and 291,431 bytes on the [retry](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/triple/actions/held/runs/test-006/0-packed/run/LEDGER.jsonl). The first verifier used all seven million units. The retry left three. The controller then spent 745,591 additional units producing three receipts for replay allowances of three, two and one. None earned any credit. An early affordability check against a known lower limit on replay work would remove these wasted attempts.

## Reproduction

The following checks use the archived paths and [main scheduling procedure](response_schedule.md#reproduction). The cached calculation and the timing run read only prefixes. The outcome audit requires each full twelve-action table, the raw native ledgers, all external replays and their logs. The retry check also needs the original failed transfer run. CPU measures can vary. The comparison scripts verify forecast values exactly.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-response.ipIBLdJA
python3 -B docs/atg/response_audit_lock.py "$Q" --check
python3 -B docs/atg/response_audit_cover.py "$Q" --check
python3 -B docs/atg/response_audit_cost.py "$Q" --check
python3 -B docs/atg/response_audit_predict.py "$Q" --check
python3 -B docs/atg/response_audit.py "$Q" --check
python3 -B docs/atg/response_audit_retry.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'response_audit_test.py'
~~~
