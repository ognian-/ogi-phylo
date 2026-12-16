# Independent validation of immediate paths under a per-job limit

[Registration](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/panel/registration.json) · [Validation protocol](shift_confirm_plan.py) · [Sealed launch](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/policy/launch.json) · [Histories](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/policy/history.tsv)

**The one-million strategy again produced better trees. Its aggregate work rose slightly on the independent cohort.** Against ordinary it saved 581 points, with 60 wins, one tie and three losses. Mean saving was 9.08 per founder, with a paired 95% interval of 7.55 to 10.61. Including the shared prefix, it consumed 1.21% more native work. Five million saved 933 points, winning all 64 comparisons, at 31.85% more work. These are synthetic histories and change no d1–d10 endpoint.

## Separate cohort and hypotheses

The one-million and five-million allowances emerged from an [exploratory grid](shift_policy.md#can-a-shorter-paths-job-pay-for-itself). We registered an independent validation at seed 7719315 before the [panel generator](shift_panel_confirm.py) ran. The primary comparison is ordinary minus one million immediate after eight jobs, accompanied by total work. The paired percentile interval resamples 64 whole founders 5,000 times at seed 2783. Five million and the fixed work envelopes are additional registered comparisons.

All 64 new synthetic founders entered the experiment. After the four ordinary hold jobs the total was 21,193. The [common wide proposal](shift_confirm_prefix.py) improved 63 founders. Test-033 retained the original score of 277 because wide skipped its ternary shape. The resulting admission total was 20,502. Acquiring the hold checkpoints cost 404.54 million native units. The wide calls cost another 1,122.90 million. These common costs enter **every** validation budget.

[Native runs](shift_confirm_run.py) restore the same admission for all three schedules, with identical seeds, four two-job slices and independently checked receipts. Ordinary places the paths producer after five jobs in each generation with the standard allowance of 500 million units. The other arms place it first with limits of one or five million per path job. New generations reopen the menu. The classification of a work stop is independent of whether the job already found a checked proposal.

## Matched outcomes

[Independent verification](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/policy/summary.tsv) succeeded for every live history and every separate terminal certificate. Work is in millions of native units. The final column includes both shared stages.

| Schedule | Job 2 | Job 4 | Job 6 | Job 8 | Producer work | Suffix work | All native work |
|---|---:|---:|---:|---:|---:|---:|---:|
| Ordinary | 20,339 | 20,220 | 20,131 | 20,024 | 285 | 2,119 | 3,646 |
| Immediate 1M | 19,865 | 19,629 | 19,501 | 19,443 | 320 | 2,163 | 3,690 |
| Immediate 5M | 19,547 | 19,236 | 19,128 | 19,091 | 1,490 | 3,280 | 4,807 |

The one-million schedule used less work than ordinary on nine of 64 founders. Its 329 paths jobs yielded 251 verified proposals. Of 126 work stops, 48 still had a verified proposal. The largest measured path charge was exactly 1,000,000. At five million, 358 jobs yielded 297 verified proposals with 59 work stops and a largest charge of 4,283,537. No job exceeded its per-path cap. Ordinary made nine path attempts, all productive.

All three schedules retained a live lower proof on 58 founders, with the same lower endpoints. Across all 64 independent terminal comparisons against ordinary, one million improved the lower on 14, tied on 44, and weakened it on six, for a net +8. Five million improved it on 11, tied on 47 and weakened it on six, net +6. The paired intervals for both mean changes include zero. The [first cohort](shift_policy.md) lost 13 terminal lower-bound points under full immediate release. Its exploratory 1M and 5M runs measured live proof retention only, so the two cohorts lack a matched terminal comparison at these caps.

## Work accounting

The [validation grader](shift_confirm_grade.py) charges acquisition, wide admission, restore, profile intake, chart, membership, trace, publication, producers, internal proof generation and verification. The [fixed envelopes](../../../ogi-phylo-results/atg-shift.vh99z6DD/confirm/policy/budgets.tsv) credit the latest fully paid checkpoint, allowing retention of the hold result if the wide admission alone is unaffordable. This is a retrospective comparison on recorded trajectories. The full runs actually executed and paid for all jobs. An online budget guard would have to reserve the next stage before starting it.

Each suffix has three million fresh proof production units across attempts with 120 million verification units per attempt. External replay and the separate terminal-only all-topology certificates are outside those counters. Each terminal certificate gets three million production units and up to 500 million verification units. The outcome of one schedule cannot supply another schedule's certificate. Stronger earlier proof receipts remain valid on the same observations and fixed reference.

| Allowance including common work | Ordinary score | Immediate 1M | Immediate 5M | 1M win / tie / loss | 5M win / tie / loss |
|---|---:|---:|---:|---:|---:|
| 16 million | 20,536 | 20,537 | 20,601 | 4 / 53 / 7 | 0 / 53 / 11 |
| **64 million** | **20,229** | **19,704** | **19,403** | **51 / 11 / 2** | **54 / 10 / 0** |
| 256 million | 20,036 | 19,479 | 19,219 | 58 / 1 / 5 | 58 / 0 / 6 |

At 64 million, 54 founders could afford at least one post-admission job pair under each schedule. Seven stopped at hold, one after wide and two after the new bootstrap. Total credited native work was 1.585, 1.799 and 2.705 billion respectively. The common limit leaves different amounts unused. At 16 million the five-million schedule could afford no post-admission pair. At 256 million, six founders under that schedule could afford the new bootstrap but no further pair. The two-job publication interval matters when the common prefix and proof attempts are costly.

The unrestricted suffix solver used 49.56, 55.24 and 80.04 CPU seconds for ordinary, one million and five million respectively. Independent replay added 72.37, 79.42 and 75.32 seconds. Peak measured RSS reached 142,896 KiB for each. The host clock varied, so the paired work counters are the better basis for comparison.

## Reproduction

Run from the repository root with the archived installation. The confirmation runner checks recorded solver calls and reissues the terminal verifications. CPU IDs may be changed.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD/confirm
python -B docs/atg/shift_confirm_prefix.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_confirm_run.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_confirm_grade.py "$Q" --check
python -B -m unittest discover -s docs/atg -p 'shift_confirm_test.py'
~~~
