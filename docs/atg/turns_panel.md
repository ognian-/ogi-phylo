# A prospective test of proof timing and challenger selection

**Allowing search to continue with an existing proof saved 27 tree-score points over stopping at a predicted shortfall.** The cheap first proof covered all ten initially unresolved founders. A second attempt improved five of their bounds by 12 points in total.

We used 64 new synthetic founders, seed 7719458. The [roster](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/roster.tsv) takes each founder's first raw tree and checks for overlap with 2,496 earlier founders. Each problem has its own global all-topology lower bound. Aggregates describe this experiment only. The [historical records](turns_results.md) are measured separately.

## Decisions and payment

The [temporal design](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/plan.json) and [acquisition rules](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/plan.json) preceded the first native bootstrap. The [opening lock](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/opening.json) preceded all 192 purchases. The [decision lock](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/lock.json) fixed 640 policies and 108 additional challenger routes from paid prefixes before any subsequent jobs. The [forecast study](turns_race.md) describes the earlier training cohorts, the strict split count and the tie tests.

Each policy had **256 million work units per founder**. We used the [previous release](../../../ogi-phylo-results/atg-cursors.dIplKHsI/release/final-install/bin/larch3), unguided seed 788039, paths first with a 5M limit and two jobs per slice. The single raw bootstrap had a 160M hard allowance with actual charges carried forward. The measured donor menu and a fixed reserve of eight CPU seconds per cohort for predictions cost 474,128,064 units across 64 founders at 12.5M units per CPU second. The [calibration and application](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/cost.json) consumed 2.127 CPU seconds. We charged the full planning reserve. The execution meter includes import, chart, membership, producer, publication, trace, coordination, proof production and verification. Each consumed call is billed in full, even on a discarded arm. Identical physical purchases with identical remaining allowances share one execution. Independent external audit time is recorded separately.

| Start | Original | Admission | After two jobs |
|---|---:|---:|---:|
| Shared | 27,102 | 20,437 | 19,343 |
| Compensation | 27,102 | 20,692 | 19,483 |
| No donor | 27,102 | 27,102 | 19,589 |

All [two-job starts](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/prefix.tsv) completed. Shared constructs the complementary labeling from a single offered donor with the native coordination command. Its coordination charges totaled 13,858,056 units. Compensation admits the two prepared trees. Both successfully admitted both donors on all 64 founders.

Ordinary purchases allocate 3M automatic proof work and up to 60M verification, with 1M protected after the first attempt. Production plus verification is bounded by half the remaining call allowance. Each job dispatch requires at least 12M. With an existing lower owner, a predicted cost above the remaining budget switches further calls to one-unit preflight, effectively deferring verification. The best purchased literal gets a final ordinary proof if 12M remains. Every native invocation enforces its own remaining allowance. A partial call retains completed publications and stops further search.

On the 54 founders with an initial lower owner, the cheapest opening leads, breaking ties lexically. An optional challenger competes for two more jobs, then four, leader first at each step. The single-start control uses only shared. Tests of ranking hold the linear decision to buy a challenger fixed. A separate price rule buys the cheapest eligible challenger whenever possible. On ten unresolved bootstrap verifications all policies defer repeated proof attempts, continue all three starts in opening price order and reserve 5M for one small final proof. Checked lower and upper owners survive independently across every call.

## Comparing the choices

The [primary routes](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/live-totals.tsv) include the first 128k/1M proof on triggered founders. Each held all 64 verified lower owners. The [full registered ladder](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/policies.tsv) adds 12 to each lower sum at an additional 55.422 million work. It leaves all tree scores unchanged.

| Method | Two arms selected on ordinary founders | Tree score | Lower sum | Jobs | Work, billions |
|---|---:|---:|---:|---:|---:|
| Shared only | 0 | 18,984 | 13,176 | 672 | 6.033 |
| Three starts, keep leader | 0 | 18,919 | 13,176 | 888 | 9.945 |
| Cheapest eligible challenger | 46 | 18,880 | 13,180 | 1,158 | 11.944 |
| Immediate price with linear purchase rule | 36 | 18,880 | 13,180 | 1,104 | 11.521 |
| Linear | 36 | 18,864 | 13,179 | 1,104 | 11.791 |
| Strict split count, ties by price | 36 | 18,863 | 13,180 | 1,104 | 11.782 |
| Strict split count, ties by linear | 36 | 18,863 | 13,179 | 1,104 | 11.812 |
| Strict split count with quarter spectral, full or shuffled ties | 36 | 18,863 | 13,179 | 1,104 | 11.812 |

The [paired comparisons](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/live-contrasts.tsv) use 5,000 whole-founder bootstrap resamples with seed 7719458. Strict split count with price ties changed five linear decisions, saving one point on test-063, interval [0, 3]. It gained one lower point on test-023. It saved 17 tree points against immediate price with the same purchase rule, interval [1, 44.025]. Changing the linear tie rule to quarter spectral, full or shuffled residuals changed no selections. This cohort cannot tell whether the spectral rule ranks alternatives with equal split counts better.

The [usage table](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/live/usages.tsv) bills 5,764 purchases across 748 routes. These used 883 distinct native invocations, 2,286 jobs and 1,199 proof attempts. The independent installed verifier replayed each call. A [separate ledger reconstruction](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/live/marks.tsv) checked the bill at 3,481 publication or proof events and [traced both endpoint owners](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/live/owners.tsv). No route overran. The largest total was 253,885,657. One call on test-038 stopped for profile protection after two of four tail jobs. Both the price rule and a supplemental route used that partial receipt. Linear retained tree and proof from different calls on 61 founders and saved one proof point by keeping a discarded owner on test-054.

## How to spend the remaining allowance

The [verification comparison](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/control-totals.tsv) fixes linear ranking and all openings, varying only the suffix. A forecast veto means the next estimated bill exceeds the remaining work. The original guard stops. The clamp rule allows a continuation with an existing proof and ordinary verification limited by the actual remaining allowance. Sizing uses the same eligibility, setting a smaller first replay budget from predicted call cost minus 3M production and the opening's measured non-proof cost, doubling that structural estimate for four jobs. It retains a 1M replay reserve, floors the first allowance at 1M and respects the ordinary clamp. Deferral suspends verification after a veto and buys the final winner proof when affordable. Ten unresolved bootstrap founders follow the common rule throughout.

| Linear schedule | Tree score | Lower sum | Jobs | Work, billions | Verified attempts |
|---|---:|---:|---:|---:|---:|
| Stop at veto | 18,891 | 13,179 | 1,052 | 11.663 | 641 / 688 |
| Continue with clamp | 18,868 | 13,179 | 1,096 | 11.885 | 656 / 709 |
| Continue with sizing | 18,868 | 13,179 | 1,096 | 11.375 | 597 / 709 |
| Defer after veto | 18,864 | 13,179 | 1,104 | 11.791 | 648 / 695 |

The nine [affected founders](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/interventions.tsv) all entered with a verified proof. Deferral gained **27 tree points over stopping**, five wins and no losses, [paired interval](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/control-contrasts.tsv) [5, 55]. Seven retained enough for a fresh winner proof. On test-019 and test-020 deferral saved another two points each over clamp. Sizing saved 510,339,945 work over clamp while retaining the same scores and aggregate lower sum. It also produced 59 fewer verified attempts. Its usefulness depends on preserving prior evidence across the whole search.

After reviewing these controls we [combined sizing and deferral](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/hybrid/results.tsv). The exploratory schedule sizes ordinary continuation checks until the first veto, then defers checks as above. Three new physical purchases were needed. All prior purchases were rebilled at their actual costs. It kept the 64 tree scores and lower bounds from deferral, cost 11,279,367,257 units, saved 511,340,495 and verified 589 of 695 attempts. This combination needs prospective testing. The post hoc choice of combination limits the claim, even with exact endpoint replay.

## Keeping a cheap proof before trying a stronger one

The [terminal measurements](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/ladder/totals.tsv) for ten unresolved founders include every failed probe. Each proof starts from the same winning literal on its founder. The registered comparison runs the first three settings below in order. The six remaining settings form a subsequent exploratory cross to separate the two allowances.

| Production | Replay | Verified | Cost across ten, millions | Sum of retained lower bounds |
|---:|---:|---:|---:|---:|
| 128k | 1M | 10 | 3.963 | 1,242 |
| 256k | 2M | 7 | 11.287 | 1,254 |
| 384k | 4M | 1 | 44.135 | 1,254 |
| 128k | 2M | 10 | 3.963 | 1,254 |
| 128k | 4M | 10 | 3.963 | 1,254 |
| 256k | 1M | 7 | 8.287 | 1,254 |
| 256k | 4M | 7 | 17.287 | 1,254 |
| 384k | 1M | 0 | 15.639 | 1,254 |
| 384k | 2M | 0 | 25.636 | 1,254 |

**The second attempt added 12 lower-bound points on five founders.** Test-060 improved from 131 to 137, test-058 from 137 to 140, and tests 014, 045 and 052 each gained one point. Test-060 alone verified the third attempt and repeated an existing bound. All three 256k settings verified the same lower bounds on the same seven founders. On the other three, the extra verification budget increased spending without recovering a proof. The first 128k receipt preserved coverage on every failure. Peak cumulative work after the registered ladder was 164,132,230 among these ten, rising to 173,497,042 after the full cross.

A future test could try 128k/1M followed by 256k/1M and reserve larger checks for proposals with a distinct prospective improvement. This comparison selects settings from the current panel. The smaller second allowance needs a fresh test before adoption.


## Reproduction

The [report seal](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/report.json) records the primary outputs, proof ladder and controls. The exploratory combination has its [own manifest](../../../ogi-phylo-results/atg-turns.jvVVmx1v/panel/hybrid/summary.json). The following sequence runs the six unit tests, checks the frozen inputs, reconstructs all purchases and grades, and compares them with the archive. Run from the checkout root with the archived sibling directories and original environment.

~~~sh
set -e
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
D=$(realpath ../ogi-phylo-results/atg-turns.jvVVmx1v)
python -B docs/atg/turns_panel_tests.py
for step in plan initial menu fees
do
  python -B "docs/atg/turns_panel_${step}.py" "$D" --check
done
python -B docs/atg/turns_race_lock.py "$D" opening --check
python -B docs/atg/turns_panel_prefix.py "$D" --check
python -B docs/atg/turns_race_lock.py "$D" lock --check
for step in live control
do
  python -B docs/atg/turns_panel_stream.py "$D" "$step" --check
  python -B docs/atg/turns_panel_audit.py "$D" "$step" --check
done
for step in ladder report hybrid
do
  python -B "docs/atg/turns_panel_${step}.py" "$D" --check
done
~~~

For a fresh run, point `D` at a new sibling directory, copy the original race plan to `$D/race/plan.json`, run `python -B docs/atg/turns_panel_generate.py "$D"` and execute the sequence without `--check`. The fixed solver comes from the earlier cursors archive. A new measurement changes the menu tariff, and absolute path lengths affect some charged file sizes. The checks use stored CPU measurements.
