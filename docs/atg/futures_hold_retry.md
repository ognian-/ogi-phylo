# When the proof is cheaper than its supporting evidence

**A smaller verification retry preserved every verified gain on the held cohort.** A separate exploratory experiment then reduced the receipts themselves. The unchanged native verifier accepted all 64 projected candidates within the original 1M ceiling. This changed no tree, claim, observation or scoring rule.

## Held comparison

The [protocol](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/retry/plan.json) for seed 7719465 was fixed before reading fresh outcomes. The [runner](futures_hold_retry.py) was pinned before dispatch. The [previous study](futures_rights.md) supplied the hypothesis. Each of 64 base subjects and 16 paired four-allele controls has three trajectories. TBR24 continues from the current winner. The two fixed cursor plans first probe each position for two jobs. The final two slices go to the first position for `0100` and the second for `0111`. Repeated trajectory measurements are paired. The four-allele controls are analyzed separately.

The comparison starts after the paid continuation, with the original best tree and all verified earlier owners intact. Each trajectory has an independent 56M ceiling including the entire 4M common reserve. Test the unverified candidate from the 256k terminal proof attempt first, then the 3M attempt. A header may nominate a retry only if it claims more than the strongest verified opening or terminal floor, updated after any successful first retry. The independently selected TBR predecessor counts for grading. It is excluded from that trigger to retain the original rule.

Each authorized call receives at most 7M work from the remaining budget and the original byte limit. We charge every inspected header byte and every verification attempt including failures. The same eligible native call can support multiple policies. Each policy bears its own charges. No change is credited without a verified lower and upper matching the original claim. We compare four rules.

* **Baseline** keeps only the original verified evidence.
* **Small only** inspects and retries just the smaller candidate.
* **Gate** reads both headers but pays for the larger retry only after the same trajectory's smaller retry verifies.
* **Full** pays for every eligible retry.

The [results](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/retry/summary.tsv) give sums of verified all-topology lower bounds over separate alignments. Each entry under work is incremental, in millions of work units. No trajectory exceeded its ceiling. One reached exactly 56M.

| Group | Plan | Initial | Small only | Gate | Full | Small work | Gate work | Full work |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Base | TBR24 | 12,841 | 12,843 | 12,843 | 12,843 | 9.716 | 23.752 | 86.752 |
| Base | 0100 | 12,841 | 12,844 | 12,844 | 12,844 | 2.627 | 16.335 | 86.334 |
| Base | 0111 | 12,840 | 12,843 | 12,843 | 12,843 | 2.629 | 16.666 | 86.666 |
| Four-allele | TBR24 | 3,432 | 3,432 | 3,432 | 3,432 | 7.018 | 7.037 | 42.037 |
| Four-allele | 0100 | 3,432 | 3,432 | 3,432 | 3,432 | 7.018 | 7.037 | 46.555 |
| Four-allele | 0111 | 3,432 | 3,432 | 3,432 | 3,432 | 7.012 | 7.031 | 42.030 |

Six of ten smaller retries verified. None of the 54 larger ones did. The [six increases](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/retry/changes.tsv) occurred on three base subjects, test-029, test-052 and test-059. Gate met the registered criterion of preserving every full-retry gain while lowering work. It saved 63.0M under TBR24 and 70.0M in each fixed cursor plan on the base group. The respective unadjusted 95% intervals from 5,000 whole-founder bootstrap samples were [28, 105], [35, 112] and [35, 112] million. The simpler rule saved more. With no successful larger attempt, these data do not establish that a small success predicts a large one.

Omitting only the independent predecessor's proof expense and evidence in fixed-log accounting would save 277.4M on each base plan and 72.0M on each supplemental plan. It loses 11, 13 and 17 base lower points for TBR24, 0100 and 0111 respectively, and three, three and two on the supplement. We retained that evidence in all main comparisons.

## Exploratory experiment on independent proof components

The six successful retries all had `structural_lower == structural_intrinsic`. All 58 unresolved retries had a strict increase. The [native structural verifier](../../src/topology_certify_verify_banks.cpp) requests an integer surplus solve when that increase is claimed. It can also request one for allocation or binding evidence. Yet all 64 receipts credited their final bound to the cheap or blocks phase. Their structural and weighted floors were strictly smaller. This suggested testing whether the independent proof rows alone justify the stated endpoint.

[This experiment](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/retry/project/plan.json) was designed after observing the held outcomes. It starts independently at the same paid terminal logs. Its charges and results are separate from the registered retries.

1. For eligible version-two witness receipts with no refinement or continuation, retain the independent leading evidence and original end record. In a separate copy omit the structural, weighted and repricing suffix. Reset the corresponding counts, flags and optional bounds. Preserve the claimed endpoints, original generation telemetry and exact input files.
2. Run the unmodified final `larch3` verifier on the copy, with the original 1M ceiling. A candidate is credited only after native verification returns both original endpoints. Deleting evidence by itself proves nothing.
3. Charge inspected header bytes, input prefix and trailer bytes read, candidate proof bytes written, assembly thread CPU at 12.5M units per second rounded up, and all native verification. The separate [offline audit](futures_hold_retry_audit.py) scans both entire files. It checks every retained evidence row byte for byte, the permitted header changes, input and verifier script identity, and successful native receipts.

| Group | Plan | Original | Full retry | Projected | Increase vs original | Improved cases | Extra work M |
|---|---|---:|---:|---:|---:|---:|---:|
| Base | TBR24 | 12,841 | 12,843 | 13,171 | 330 | 12 | 3.508 |
| Base | 0100 | 12,841 | 12,844 | 13,170 | 329 | 12 | 3.398 |
| Base | 0111 | 12,840 | 12,843 | 13,169 | 329 | 12 | 3.418 |
| Four-allele | TBR24 | 3,432 | 3,432 | 3,633 | 201 | 6 | 1.726 |
| Four-allele | 0100 | 3,432 | 3,432 | 3,633 | 201 | 6 | 1.764 |
| Four-allele | 0111 | 3,432 | 3,432 | 3,633 | 201 | 6 | 1.774 |

Across the [same 64 nominations](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/retry/project/audit.tsv), the file total fell from 247,475,092 to 1,327,594 bytes. Direct verifier work fell from 389,864,507 to 11,955,847. Total incremental expense including assembly and inspected headers was 15,586,914. Peak route cost including the reserve was 48,815,750. For base test-029 under 0100, the original 3M-stage receipt exhausted a 6,670,334-unit retry. Its 21,112-byte projection verified the same 142 lower and 286 upper with 177,717 units.

The next test should emit a candidate containing only the dependencies of the winning proof, retain the original receipt as fallback, and check both the success rate and additional work on unseen data. These results cover a specific version-two layout. They do not justify trimming mixed proofs or receipts whose winning bound depends on the omitted evidence.

## Recheck

Run from the repository root with the archived numerical environment and results. The checks reconstruct every candidate and compare the paid native receipts, including a separate full byte audit for the exploratory experiment.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
F=$(realpath ../ogi-phylo-results/atg-futures.nXwQj86H)
cd docs/atg
python -B futures_hold_retry_test.py
python -B futures_hold_retry.py "$F" freeze --check
python -B futures_hold_retry.py "$F" run --check
python -B futures_hold_retry_report.py "$F" --check
python -B futures_hold_retry_project.py "$F" --check
python -B futures_hold_retry_audit.py "$F" --check
~~~

For a direct native recheck of the example above, from the same shell run

~~~sh
(cd "$F/hold/retry/project/cases/base/test-029/0100/large/native" &&
  "$F/release/final/bin/larch3" --script-mode submission --script verify.l3)
~~~
