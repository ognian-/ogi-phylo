# Paid native cursor forecasts

**A short review sometimes recovered a better tree. The one-point stopping rule traded score for work.** This report evaluates native decisions exercised on live grammar sessions. It uses the [frozen forecast](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/training.json), the [matched panel](horizons_panel.md) and the [native inference rule](horizons_native.md).

## Design

Seed 7719467 supplied 64 base founders and 16 paired four-allele controls. Both positions start inside one grammar. Each first receives two paid jobs. The short run then has four requested jobs left, the long run twelve. We compare three policies.

* **Fixed** commits to the initial higher-return position.
* **Review** renews that choice halfway through the remaining work, with two or six requested jobs left.
* **Stop** also reviews but ends cursor search if both estimated gains are at most one parsimony point. The terminal proof plan still runs.

The [dispatch lock](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/native.json) binds the candidate executable, replay helper, schedules, model and precomputed choices. The [runner](horizons_dispatch.py) consumes the fitted token. The precomputed votes never choose an action for Larch3. The runner compares them against emitted decisions after each call. Every trajectory has its own output, full physical admission and verification. The ceiling per trajectory is 56M or 88M units including the 4M common planning reserve and the charged opening. All terminal attempts use the same winner. Their production limits are 3M, 128k and 256k, each with a separate 1M replay allowance. We keep the strongest independently verified proof from the opening, both admissions and terminal attempts. Unsuccessful attempts still cost work.

## Matched outcomes

All totals are sums across separate alignments. Lower tree scores and higher proof floors are better. Work is in millions of units over each cohort, including its opening and planning reserves. Four-allele controls stay separate because they reuse founder layouts. The comparison holds the cap fixed. Realized costs vary.

| Cohort | Requested jobs | Policy | Checked tree | Verified floor | Work M | Stops | Switches |
|---|---:|---|---:|---:|---:|---:|---:|
| Base | 8 | Fixed | 19,043 | 13,818 | 2,825.70 | 0 | 0 |
| Base | 8 | Review | 19,032 | 13,818 | 2,927.93 | 0 | 25 |
| Base | 8 | Stop | 19,060 | 13,817 | 2,768.61 | 44 | 8 |
| Four-allele | 8 | Fixed | 5,777 | 3,822 | 725.02 | 0 | 0 |
| Four-allele | 8 | Review | 5,775 | 3,822 | 745.80 | 0 | 6 |
| Four-allele | 8 | Stop | 5,778 | 3,821 | 715.21 | 11 | 2 |
| Base | 16 | Fixed | 18,890 | 13,816 | 3,987.40 | 0 | 0 |
| Base | 16 | Review | 18,890 | 13,816 | 3,993.15 | 0 | 1 |
| Base | 16 | Stop | 18,894 | 13,816 | 3,933.13 | 6 | 0 |
| Four-allele | 16 | Fixed | 5,739 | 3,820 | 1,033.55 | 0 | 0 |
| Four-allele | 16 | Review | 5,739 | 3,820 | 1,040.95 | 0 | 1 |
| Four-allele | 16 | Stop | 5,739 | 3,820 | 1,040.95 | 0 | 1 |

On the short base panel, 25 switches improved four trees and worsened one. Review saved 11 points at an additional 102.23M units. The aggregate proof floor stayed level, although two owners moved in opposite directions by one point. The paired controls improved twice and worsened once. At the long horizon almost all decisions kept the original position.

The [test-018 ledger](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/live/short/native_review/base/test-018/run/LEDGER.jsonl) illustrates why the distinction between local and published prices matters. After three slices cursor 0 had reached 280 and cursor 1 still cost 282. The two remaining jobs had predicted returns of 0.480 and 1.923. Revisiting cursor 1 saved six local points, four of which reached the shared tree. The final score was 276 and the verified floor rose from 207 in the fixed run to 208. The reverse risk appears on [test-058](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/live/short/native_stop/base/test-058/run/LEDGER.jsonl). The best forecast of 0.545 triggered a stop at 303 with floor 222. Continuing cursor 0 reached 297 with floor 223.

No founder stopped after the opening probes. All voluntary stops occurred at review. In the short base comparison, stopping saved 159.32M units but missed 28 points on ten founders. The long base comparison saved 60.01M and missed four points on two founders. Paired bootstrap intervals from 5,000 whole-founder samples put the short base score loss at [11,48] and the long base loss at [0,10]. These descriptive intervals do not account for testing multiple policies. This model does not establish a default. In the [short](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/short/totals.tsv) and [long](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/long/totals.tsv) forced-path comparisons the four-move greedy control reached 19,030 and 18,866 on the base founders.

## Verification and limits

All 480 primary trajectories matched the frozen choices and every one of their 800 decisions matched the frozen vote fields. No probe was incomplete. The [primary results](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/first-3/summary.tsv), [paired contrasts](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/first-3/effects.tsv) and [ledger index](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/first-3/native_ledgers.tsv) cover 3,767 grammar commits and 1,404 verified terminal receipts from 1,440 attempts. The [independent short audit](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/short/dispatch-native_stop.tsv) and [long audit](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/value/long/dispatch-native_stop.tsv) also compare the stop policy's physical histories with separately paid forced paths.

All 358 compact terminal receipts verified, including 238 on the two reviewed policies. Six full receipts per 80-trajectory panel remained unresolved under the one-million replay ceiling. For example, on the four-allele test-003 case, the 3M producer proposed a 206 structural lower with refinement. A later receipt reported a tie at 115 between independent and structural lower bounds. Neither verified, so the credited floor stayed 99. On base test-039 the retained floor was 105. The proposed structural or cutoff floors of 182 and 183 remained unverified. These observations motivate a separate test of independent evidence on tied floors and a budgeted structural replay. They establish no stronger global bound.

### One-shot stopping control

We also paid all 160 fixed calls again with the same threshold enabled only at the first forecast. No initial forecast stopped. All 160 schedules, scores and floors matched their fixed counterparts. Total charged work differed by +113 short and −10,547 long across 80 subjects apiece. The long base runs on test-038 and test-043 used 8,893 and 1,337 fewer producer units respectively. In each pair the regional search reached its resource limit with the same seed and allowance but different trial counts. The remaining small differences came from verification.

Including this control, the [combined ledger index](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/native_ledgers.tsv) covers 640 trajectories, 960 decisions, 5,047 grammar commits and 1,872 verified receipts from 1,920 terminal attempts. The [grade manifest](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/grade.json) binds the source replay helper, per-policy purchases, [totals](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/summary.tsv) and [paired comparisons](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/dispatch/effects.tsv).

## Reproduction

The [grade script](horizons_dispatch_grade.py) reconstructs each sequence with the source replay helper and compares it with the original independent native check. The [extra audit](horizons_dispatch_audit.py) also repeated the entire verification in new processes for the 80 short stop trajectories. All 80 reports were identical. Audit CPU time is recorded separately from solver CPU time. The executable and original acquisition helper stay pinned under `release/candidate`.

Run these checks from the repository root with the archived inputs at their original absolute paths. The first three commands after setup read existing purchases. The last invokes an independent native replay on one trial.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
H=$(realpath ../ogi-phylo-results/atg-horizons.MyeWrJQf)
python -B docs/atg/horizons_dispatch.py "$H" --cpus 8,9,5 --check
python -B docs/atg/horizons_dispatch_grade.py "$H" --check
python -B docs/atg/horizons_dispatch_audit.py "$H" --method native_stop --horizon short --check
python -B tools/larch3_joint_replay.py "$H/dispatch/live/short/native_stop/base/test-000/run" \
    --larch3 "$H/release/candidate/bin/larch3" --work 1000000
```

For a quick summary check use `horizons_dispatch_grade.py "$H" --check --combine-only`. To purchase a new panel use an empty dispatch directory beside matching sealed schedules, forecasts and executable and omit `--check`. The fitted token and schedules bind specific input files. New inputs require fresh schedules, forecasts and locks.
