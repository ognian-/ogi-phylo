# Buying more search with a retained global proof

**Continuing search after a forecast veto saved 60 tree-score points across 64 founders.** Under the same hard budget and challenger choices, the combined verification policy won on 11 founders, tied on 53 and lost on none. It retained every verified lower bound. An exploratory policy that made one larger proof attempt only at the end matched all 64 score and lower-bound pairs while spending 16% less. That last result needs a fresh test.

## The held cohort

The [roster](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/roster.tsv) uses 64 fresh synthetic founders, seed 7719459, each starting from its first unoptimized physical tree. We checked disjointness against [2,560 previous founders](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/fresh/actions/held/founders.json). Each score and global all-topology lower bound belongs to a separate instance. Lower tree scores and higher lower bounds are favorable. The sums here describe the synthetic cohort only.

The [acquisition rules](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/plan.json) and [forecast design](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/race/plan.json) preceded the first native bootstrap. The [opening lock](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/race/opening.json) preceded all 192 purchases. The [decision lock](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/race/lock.json) fixed 832 schedules and 122 additional forced challenger interventions using paid openings before any subsequent jobs. The [ranking study](repairs_race.md) examines forecasting, candidate eligibility and displaced improvements.

All treatments used the [same installed Larch3](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/install/bin/larch3), unguided seed 788039, paths first with a 5M allowance, two jobs per slice. The budget was **256 million work units per founder and treatment**. We deducted the measured donor menu and a fixed reserve of eight CPU seconds per cohort for predictions at 12.5M work per CPU second. These [fees](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/fees.tsv) totaled 450,580,397 work. [Model fitting and application](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/race/cost.json) consumed 2.558 CPU seconds. We charged the entire reserve even to simpler methods. A raw bootstrap had a maximum of 160M, and we deducted actual work before continuing.

The meter includes import, chart, membership, producer, publication, trace, coordination, proof production and verification, including failed attempts. Matching physical requests with identical remaining allowances share one execution. Each schedule pays every purchased invocation in full, including discarded branches. Each native purchase was checked with the installed external replay program. We record replay CPU separately from the native hard limit.

| Opening | Original | Admission | After two jobs |
|---|---:|---:|---:|
| Shared | 26,318 | 19,860 | 18,814 |
| Compensation | 26,318 | 20,161 | 18,981 |
| No donor | 26,318 | 26,318 | 19,089 |

All [two-job starts](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/prefix.tsv) completed. Shared constructs the complementary labeling natively, at a total coordination cost of 13,459,674. Compensation imports the two prepared trees. Each opening restarts from the same raw founder. On 61 ordinary founders the cheapest purchased opening leads, breaking ties lexically. An optional challenger competes for two additional jobs and then four more, leader first at both stages. The single-start control retains only shared. On three founders the initial verification exhausted its allowance without a lower bound. Every method reserves 5M for terminal proof on those founders and continues all three arms in opening price order, deferring intermediate proof attempts.

## Paying for the next proof

We check both native work limits and the right to spend on a specific predecessor snapshot or literal. No search starts with less than 12M available. A partial return keeps all published achievements and stops further search. The best checked tree and best verified lower bound survive independently, regardless of which branches continue.

The ordinary request allows 3M automatic proof work and up to 60M verification, with 1M protected after the first attempt. We clamp production plus verification to at most half the remaining call budget. For **sizing**, estimate the first verification bill by subtracting 3M and the observed opening work outside proof and verification from the predicted total bill. Double the opening component on a four-job tail. Allow at least 1M on the first attempt and reserve another 1M, subject to the clamp.

The primary rule sizes each continuation. If the estimated call cost exceeds available funds and a lower bound is already owned, **defer** automatic proofs on that and all remaining calls using a one-unit preflight. If 5M remains after any deferral, issue one native `--final-proofs 128000/1000000,256000/1000000` on the winning literal. The protected 5M guarantees this call for initially unresolved founders. Preserve stronger evidence already owned after every attempt. We charge each attempt's actual production and verification work, plus literal intake and publication.

## The registered timing comparison

The [six timing controls](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/control-totals.tsv) use exactly the same planned challengers. Guarded ranking buys a challenger on 50 of the 61 ordinary founders. It extends split-count ranking with linear tie breaking by allowing competition when neither challenger fits the ordinary forecast, an existing proof is available and at least 24M remains.

| Verification policy after opening | Tree score | Lower sum | Jobs | Work, billions | Peak, millions |
|---|---:|---:|---:|---:|---:|
| Stop at first forecast veto | 18,433 | 13,386 | 964 | 11.635 | 251.19 |
| Retry with ordinary clamp | 18,393 | 13,386 | 1,002 | 12.038 | 254.20 |
| Retry with sized verification | 18,393 | 13,386 | 1,004 | 11.652 | 254.18 |
| Ordinary until veto, then defer | 18,373 | 13,386 | 1,096 | 12.031 | 253.98 |
| Defer on every continuation | 18,373 | 13,382 | 1,100 | 9.685 | 253.97 |
| **Size until veto, then defer** | **18,373** | **13,386** | **1,096** | **11.645** | **253.98** |

The [paired comparisons](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/control-contrasts.tsv) use 5,000 resamples of whole founders, seed 7719459. The 95% interval for the combined policy's 60-point gain over stopping was 27 to 98. It spent an additional 9.36M across all 64 founders. Compared with ordinary retry, it gained 20 points on seven founders with no losses, interval 6 to 37, and saved 393.54M. Under the same deferral rule, sizing saved 386.47M while preserving all endpoints. Clamping without deferral incurred two partial returns, sizing without deferral one. Combined reached the 12M dispatch minimum twice with zero partial returns.

For the combined policy, 13 ordinary founders crossed a forecast veto. Seven afforded the small final program, six retained existing evidence with less than 5M remaining. Eighteen ordinary founders improved their opening bootstrap lower bounds by 22 points in total. The strongest proof and best tree came from different calls on all 64 founders, including ties resolved by first publication. Throwing away proofs on uncontinued branches would have lost two points. The combined policy used 226.21 native CPU seconds plus 445.87 external replay seconds when charging shared calls to each consuming schedule.

[All primary runs](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/live/summary.json) cover 954 schedules, 7,187 billed invocations and 894 distinct executions. [Timing controls](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/control/summary.json) cover 384 schedules, 2,966 billed invocations and 963 distinct executions, some shared with the primary runs. The two independent reconstructions checked 3,656 and 3,587 commit and proof events respectively. No founder exceeded 256M. A path-only audit initially rejected four cached final receipts on tests 016 and 048. The [control check](repairs_panel_control.py) verifies both the exact literal hash and the commitment hash against the paid winner, the native request and the external replay receipt before accepting a different directory. The [four aliases](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/control/aliases.tsv) retain their original paths and charges.

## Challenger choices

These [primary schedules](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/live-totals.tsv) all use the combined proof rule. The challenger column counts ordinary founders purchasing a second continuation. Every method retained 64 verified lower owners.

| Method | Challengers | Tree score | Lower sum | Jobs | Work, billions |
|---|---:|---:|---:|---:|---:|
| Shared only | 0 | 18,468 | 13,386 | 560 | 5.641 |
| Keep leader after three starts | 0 | 18,412 | 13,385 | 800 | 9.812 |
| Cheapest eligible | 49 | 18,376 | 13,386 | 1,090 | 11.640 |
| Price with linear purchase rule | 39 | 18,392 | 13,386 | 1,030 | 11.241 |
| Linear | 39 | 18,381 | 13,386 | 1,030 | 11.347 |
| Split count with price ties | 39 | 18,385 | 13,386 | 1,030 | 11.449 |
| Split count with linear ties | 39 | 18,386 | 13,386 | 1,030 | 11.445 |
| Split count with spectral ties | 39 | 18,386 | 13,385 | 1,030 | 11.449 |
| **Guarded** | **50** | **18,373** | **13,386** | **1,096** | **11.645** |
| Proof-mode forecast | 60 | 18,361 | 13,386 | 1,156 | 12.079 |
| Temporal | 60 | 18,356 | 13,386 | 1,156 | 11.959 |
| Spectral | 60 | 18,354 | 13,386 | 1,156 | 11.992 |
| Shuffled | 60 | 18,353 | 13,385 | 1,156 | 11.994 |

In the [registered paired contrasts](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/live-contrasts.tsv), guarded gained 13 over linear tie breaking on three founders, interval 0 to 31. Forecasting the actual proof mode added 12 on two founders, interval 0 to 34. Both changes increased total purchases. Spectral gained two over temporal, interval −8 to 14, and lost one to shuffle, interval −10 to 10. These outcomes support better access to affordable continuations. The comparison with shuffle gives little evidence of a separate spectral advantage.

## What the proof attempts bought

The [three initially unresolved cases](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/ladder/live/results.tsv) all obtained lower owners from 128k production with 1M verification. The second attempt at 256k/1M strengthened test-041 from 137 to 139. Tests 029 and 061 retained 104 and 114 when verification failed. On the same winners a separate native command with 128k/1M, 256k/2M and 384k/4M produced the same retained sum, 357, costing 19.208M versus 4.059M for the short pair. None of the three third attempts verified. Three cases suffice for an implementation check and give little precision on the benefit of longer programs.

For ordinary founders the [incremental results](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/proof-totals.tsv) differ sharply. No short program improved prior ownership on the seven affordable combined-policy winners. As a secondary check, deferring at every continuation left 59 ordinary winners eligible for the short pair. It cost 86.937M and improved zero existing owners. Among the 54 of those with at least 15.536M left for a separate three-attempt purchase, the short and long alternatives cost 78.759M and 340.239M. Both retained the same prior sum of 11,553. The long program verified 20 second attempts versus 17 for short, with no stronger retained endpoint. We compare only fully funded attempts and preserve earlier owners after failures.

## Exploratory follow-ups

**Change the production budget once a lower owner exists.** Full deferral lost four points on three founders. Inspecting their ordinary proof bills suggested that a substantially larger production allocation could succeed with modest verification. We therefore tried [one terminal 3M/1M invocation](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/finish/results.tsv) on the same winning literal whenever at least 8M remained, replacing the short pair for ordinary founders. We retained the two-step rule for initially unresolved founders. Fifty-nine ordinary invocations were affordable, 56 verified and three improved the retained bound. Tests 038, 045 and 062 recovered one, two and one points. Two ordinary founders lacked 8M. All 64 score and lower-bound pairs matched combined at 9.786B work, peak 253.972M, a saving of 1.859B or 15.96%. The budget was chosen after seeing which proof calls had succeeded. A new locked cohort should test this conditional rule before adoption.

**Buying every alternative competes with finishing the leader.** After the primary comparison we [continued both challengers](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/triple-totals.tsv) in descending order of the already locked linear forecast. The comparator retained the same leader and highest-ranked challenger without the eligibility filter. Three triggered cases retained their original order. Two continuations scored 18,349 / 13,386 at 11.965B, three scored 18,358 / 13,385 at 13.625B. Both won four founders apiece with 56 ties. The interval for the two-arm advantage was −4 to 26. The three-arm schedule reached the dispatch minimum 20 times versus twice, despite funding 236 more jobs overall. See the [paired comparison](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/triple-contrasts.tsv) and [time-dependent analysis](repairs_race.md).

## Reproduction

The [primary report](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/report.json), [retention supplement](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/supplement.json) and [terminal-only supplement](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/finish/summary.json) record the data and code hashes. Run from the checkout root with the archived sibling directories and original environment. The control wrapper reconstructs both the ownership audit and the matched longer proof program, including content-verified directory aliases.

~~~sh
set -e
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../ogi-phylo-results/atg-repairs.F9LZ0XcE)
python -B docs/atg/repairs_panel_tests.py
for step in plan initial menu fees
do
  python -B "docs/atg/repairs_panel_${step}.py" "$R" --check
done
python -B docs/atg/repairs_race_lock.py "$R" opening --check
python -B docs/atg/repairs_panel_prefix.py "$R" --check
python -B docs/atg/repairs_race_lock.py "$R" lock --check
for step in live control
do
  python -B docs/atg/repairs_panel_stream.py "$R" "$step" --check
done
python -B docs/atg/repairs_panel_audit.py "$R" live --check
python -B docs/atg/repairs_panel_ladder.py "$R" live --check
python -B docs/atg/repairs_panel_control.py "$R" --check
python -B docs/atg/repairs_panel_report.py "$R" --check
python -B docs/atg/repairs_panel_triple.py "$R" --check
python -B docs/atg/repairs_panel_report.py "$R" --check --triple
python -B docs/atg/repairs_panel_finish.py "$R" --check
~~~

For a fresh acquisition point `R` at a new sibling directory, copy the original race plan to `$R/race/plan.json`, run `python -B docs/atg/repairs_panel_generate.py "$R"`, then run the sequence without `--check`. The binary remains pinned to the preceding turns release. Reacquisition measures a new CPU tariff. Path lengths can also affect the byte count billed to some receipts. Archive checks use stored measurements and reconstruct the exact recorded invoices.
