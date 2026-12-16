# When to run the indexed path search

[Registered design](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/plan.json) · [Inputs](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/roster.tsv) · [Intervention lock](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/launch.json) · [Histories and proof pins](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/history.tsv)

**Moving the paths job to the start of each generation improved the eight-job tree on all 64 fresh founders.** It also increased total native work by a factor of 3.80. The effect survives a high fixed work limit. It reverses under tighter limits when the first two-job checkpoint is too expensive. On the six founders that stayed flat for four ordinary jobs, all six improved by job six with the ordinary clock. Delaying or omitting the paths job removed every one of those job-six gains.

## What was locked

The [input panel](shift_panel.py) used 64 new synthetic founders at seed 7719314. We took the hold action for each founder and ran four ordinary jobs. The [prefix](shift_policy_prefix.py) used the same wide donor policy on every resulting grammar. The score sum went from 21,012 to 20,280. These steps are common to all arms. The wide calls consumed 1.036 billion native units, outside the intervention accounting.

The [protocol](shift_policy_plan.py) corrected the proposed timing to the producer's actual job counter before the [panel launch](../../../ogi-phylo-results/atg-shift.vh99z6DD/panel/start.json). The [runner](shift_policy_run.py) then pinned the restored grammars, native installation and spectral forecasts before dispatch. It restarted four independent copies per founder. Each starts at seed 788039 and receives four rounds of two jobs. A change of generation restarts the menu. A path release can therefore fire repeatedly, or never fire. Omitting it leaves the other producers available. The [audit](shift_policy_audit.py) checks job order against the generation in every native job record. It also checks the physical source, witness, original basis, recomputed tree score, reference edge, cumulative work and independent receipt.

| Jobs before paths | Founders reaching paths | Path jobs | Sum at job 2 | Job 4 | Job 6 | Job 8 | Producer work | Total native work |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 advance | 64 | 324 | 19,117 | 18,850 | 18,795 | 18,786 | 7,775M | 9,524M |
| 5 ordinary | 12 | 12 | 20,119 | 20,025 | 19,904 | 19,803 | 589M | 2,506M |
| 7 delay | 2 | 2 | 20,119 | 20,025 | 19,958 | 19,875 | 174M | 2,091M |
| Off | 0 | 0 | 20,119 | 20,025 | 19,958 | 19,895 | 26M | 1,934M |

The primary contrast was ordinary minus advance at eight jobs. The saving was 1,017 points, mean 15.89 per founder with a 95% percentile interval of 14.22 to 17.61 from 5,000 paired founder resamples at seed 2782. Delay lost 72 points, omission lost 92 and both tied ordinary on 52 founders. The other comparisons are descriptive. All sums concern independent synthetic alignments. These results do not change d1–d10 records.

The intervention changes more than the timing of a single identical edit. The advance arm had 260 offers from 324 paths jobs. A successful early edit could expose a new start for the same producer. The delay arm often changed generation before reaching the paths job. This is a test of a repeated scheduling rule.

## Work and ownership

The [summary](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/summary.tsv) counts profile intake, chart, trace, membership, publication, producers and fresh proof production and verification. Advance consumed 172.31 CPU seconds in the solver and 47.49 in independent replay. Ordinary consumed 45.13 and 48.94. Peak measured RSS was 114,700 KiB for both. CPU measurements vary with host throttling. Solver counters are separate from CPU and from the extra terminal proof study.

The [completed-prefix analysis](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/budgets.tsv) uses equal allowances within each founder. The [grader](shift_policy_grade.py) credits only whole published checkpoints with all their proof attempts. If none fit, the common checked admission remains available. This is a retrospective work comparison. The solver ran every schedule to completion, and an online controller would have to predict the cost of the next checkpoint. The specific cap grid is descriptive.

| Native units per founder | Advance score | Ordinary score | Advance saving | Founders affording at least one advance pair |
|---|---:|---:|---:|---:|
| 16 million | 20,280 | 20,072 | −208 | 0 |
| 64 million | 20,081 | 19,881 | −200 | 11 |
| 256 million | 18,833 | 19,803 | +970 | 63 |
| Ordinary's realized work on each founder | 20,266 | 19,803 | −463 | 1 |

Every live suffix had three million fresh proof production units across attempts and 120 million verification units per attempt. Each schedule retained a lower bound for 60 founders. The live lower endpoints agreed across all 60 matched owners. The [terminal study](shift_policy_terminal.py) separately priced every last grammar with its own witness, three million production units and up to 500 million verification units. All 256 terminal receipts verified on the original observation and reference basis. Compared with ordinary, advance strengthened the terminal lower on four founders, tied on 42 and weakened it on 18, for a net loss of 13 points. For example, test-038 retained a live lower of 226. Standalone ordinary reached [227, 316] while immediate reached [225, 293]. Owning both receipts gives [227, 293] on this founder. The stronger tree and the stronger proof can come from different stages. Keep the prior receipt with its original owner when the tree improves.

## Can a shorter paths job pay for itself?

The [exploratory reruns](shift_policy_curve.py) used the same 64 frozen admissions, with 256 new independent native solves and replays. The work allowance applies to each paths job. It leaves the rest of the menu available. A separate single-job control stops after one immediate release at the ordinary 500 million path allowance.

| Schedule | Final score | Saving over ordinary | Producer work | Total native work | Verified offers / paths jobs | Stops at a work cap |
|---|---:|---:|---:|---:|---:|---:|
| Ordinary, eight jobs | 19,803 | 0 | 589M | 2,506M | 12 / 12 | 0 |
| Single immediate | 19,485 | 318 | 3,318M | 5,107M | 64 / 64 | 0 |
| Immediate 1M, eight jobs | 19,153 | 650 | 339M | 2,124M | 262 / 338 | 113 |
| Immediate 5M, eight jobs | 18,905 | 898 | 1,433M | 3,218M | 286 / 345 | 52 |
| Immediate 10M, eight jobs | 18,862 | 941 | 2,642M | 4,427M | 278 / 339 | 38 |
| Immediate 500M, eight jobs | 18,786 | 1,017 | 7,775M | 9,524M | 260 / 324 | 0 |

The [cost curve](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/curve/summary.tsv) shows why the one-million setting deserved a [new independent validation](shift_confirm.md). It beat ordinary on 60 founders, tied on two and lost on two. It consumed fewer total native units across all cases, but only 13 individual founders cost less. Its solve CPU sum was 45.52 seconds versus 45.13 for ordinary. No wall-time speedup follows. At a 64 million suffix allowance, five million saved 791 points and one million saved 604. At 16 million, one million saved 262.

Every measured path job respected its allowance. A work stop could still leave a checked improving tree. At one million, 225 jobs stopped on a strict proposal, 65 at the repair cap and 48 at the general work cap. Those last 48 included 37 verified offers. Changing the cap also changed the downstream choices. Five million beat the full immediate allowance on ten founders, tied on 26 and lost on 28. Each schedule retained 60 live proof owners with the same lower endpoints. The separate terminal proof study above covers the four original schedules.

## Restarting known stalls

The [historical study](shift_policy_historical.py) is a deliberately selected follow-up. Earlier panels had 93 histories flat through four additional jobs. We chose the first method alphabetically among the flat histories for each of the 43 distinct founders, then reran each schedule from the original admission. The [historical table](../../../ogi-phylo-results/atg-shift.vh99z6DD/policy/historical/summary.tsv) shows that the timing observed on the six fresh stalls also holds here.

| Schedule | Improved by job 4 | Improved by job 6 | Improved by job 8 | Terminal sum |
|---|---:|---:|---:|---:|
| Advance | 43 | 43 | 43 | 12,617 |
| Ordinary | 0 | 43 | 43 | 13,019 |
| Delay | 0 | 0 | 43 | 13,332 |
| Omit | 0 | 0 | 32 | 13,477 |

At eight jobs, immediate release beat ordinary in 42 cases and tied once. All 172 standalone terminal proofs verified. The repeated ordinary trajectory matched the earlier last two scores on 42 of 43 founders. For 7719312/test-059 the earlier 16-second slice stopped the paths job at a time limit after 27.56 million units. The new 60-second allowance permitted 76.23 million units. The final score improved from 399 to 395. None of the four new schedules reached a time limit during a path release.

## Reproduction

Run from the repository root with the archived installation. The run check validates recorded calls and the terminal check reissues independent native certificate verification. Substitute available CPU IDs as needed.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD
python -B docs/atg/shift_policy_prefix.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_policy_run.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_policy_terminal.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_policy_grade.py "$Q" --check
python -B docs/atg/shift_policy_historical.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_policy_grade.py "$Q" --historical --check
python -B docs/atg/shift_policy_curve.py "$Q" --cpus 4,6 --check
python -B docs/atg/shift_policy_curve_grade.py "$Q" --check
python -B -m unittest discover -s docs/atg -p 'shift_policy_test.py'
~~~
