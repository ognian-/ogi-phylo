# Choosing which alternative to keep after two jobs

**With the purchase decision held fixed, linear ranking saved 21 points over ranking by opening price.** On 64 new synthetic founders, neither normalized incidence nor a quarter-strength spectral correction improved the final score over linear. A learned contrast between challengers and a shuffled control each saved five points. Both owe their entire saving to the same founder.

These statements concern the matched reserve calls. The live trial changes the verification schedule, precharges planning and limits work within solver invocations. Its absolute scores are separate. No synthetic result changes the d1–d10 register.

## The frozen comparison

The [plan](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/plan.json) covers seed 7719457. The [opening seal](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/opening.json) beginning `ed8a1e58` binds both training sources and predictions for each opening before the first purchase. A [second seal](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/lock.json) beginning `60591e81` covers the 192 observed opening states, 512 candidate forecasts and 2,560 decisions before continuing any of them. Calibration and application used 1.709 CPU seconds including old-data loading, excluding process imports, the original training and donor menu construction.

Each founder starts from one tree. The three openings in order are complementary donors with shared labels, compensation and no donor. After two jobs on each, the cheapest tree leads. Lexical arm order breaks ties. The single-start control extends shared alone. Each other method buys all three openings. The leader-alone control keeps only the cheapest. Price keeps the cheapest eligible challenger. Eligibility requires predicted room for two further jobs each on the leader and that challenger. The schedule then buys those two pairs, leader first, and in the same order buys calls through job eight with intermediate publications at job six.

Every other method makes **exactly the same purchase decision**. It buys one challenger when the largest eligible linear forecast is positive. Only the relative ordering of eligible challengers changes. Equal predictions favor the cheaper opening, then lexical order. The target for a candidate is the best price from continuing just the leader minus that from both continuations at the same allowance. An improvement exclusive to a challenger may be offset by delaying the leader. We measure both terms separately.

The [predictor](cursors_race_model.py) uses the [existing 39 inputs and ridge coefficients](preserve_race.md#models-and-information-flow), trained on 7719321. The incidence correction keeps only degree-normalized incidence. The full correction also uses off-diagonal products. Shrinkage multiplies the full correction by one quarter, chosen from [earlier diagnostics](alternatives_race.md). The shuffled control uses residuals shuffled within training founders. Price-rank uses the linear purchase decision followed by immediate price.

For the new paired ranker, let the two standardized rows share incumbent coordinates \(u\) and differ on challenger coordinates \(v_1,v_2\). Clip each coordinate to ±6. Set \(d=v_1-v_2\). The paired design is

\[
z=\big[d,\,\operatorname{vec}(u d^\top)/\sqrt{17}\big].
\]

Using the 54 complete markets from 7719323 at 256M, regress the realized difference of margins minus the existing linear difference on \(z\) with no intercept. Include both orientations and use ridge penalty \(\operatorname{tr}(ZZ^\top)/8\). Add half the fitted correction, clipped to ±1 point, to the linear difference. The two candidate levels receive opposite half-adjustments. Swapping the candidates reverses the correction. The correction cannot change the purchase criterion.

## Matched reserve calls

The following totals use the native publication cutoffs on the matched panel. Smaller upper scores are better. A started invocation may finish late. The [independent calendar replay](cursors_race_grade.py) matched all 2,560 decisions on both publication and whole-call clocks including jobs, charges, overrun and each endpoint owner. At 256M the whole-call totals agree with the publication totals. Charging menu and predictor CPU before entry adds eight upper points to each three-opening result at 256M. The live budget experiment below uses its own exact fees.

| Policy | 64M | 128M | 256M | 512M | Purchases at 256M |
|---|---:|---:|---:|---:|---:|
| Single | 19,216 | 18,979 | 18,710 | 18,706 | 0 |
| Leader | 19,338 | 18,994 | 18,683 | 18,629 | 0 |
| Price-rank | 19,338 | 18,998 | 18,656 | 18,597 | 40 |
| Linear | 19,338 | 18,992 | 18,635 | 18,562 | 40 |
| Shrunk | 19,338 | 18,991 | 18,635 | 18,562 | 40 |
| Full | 19,338 | 18,995 | 18,641 | 18,586 | 40 |
| Paired | 19,338 | 18,993 | 18,630 | 18,557 | 40 |

At 256M, 54 founders completed all three starts and 48 could afford both candidates by the forecast. Linear saved 48 versus leader alone [21, 81], 23 versus price [6, 45] and 21 versus price-rank [5, 41]. Price took 48 challengers and scored 18,658. Linear retained 40, gained 48 beyond the delayed leader and lost zero to delay. The intervals use 5,000 paired whole-founder resamples, seed 7719457. The reported intervals are marginal and unadjusted for multiple comparisons.

| Ranker | Changes vs linear | Saving vs linear [95%] | Correct orders out of 12 | Error in predicted difference, RMSE |
|---|---:|---:|---:|---:|
| Price-rank | 22 | −21 [−41, −5] | 3.5 | 6.96 |
| Linear | 0 | 0 | 10 | 2.03 |
| Incidence | 3 | 0 [0, 0] | 10 | 2.01 |
| Shrunk | 5 | 0 [0, 0] | 11 | 1.95 |
| Full | 11 | −6 [−16, 0] | 9 | 1.94 |
| Shuffle | 11 | +5 [0, 15] | 12 | 1.91 |
| Paired | 4 | +5 [0, 15] | 11 | 2.00 |

Ordering counts cover all 54 complete founder markets before abstention, with half credit for a predicted tie. Only 12 had unequal realized margins. The error column includes all 54 paired differences. In [the prespecified strata](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/strata.tsv) the two challengers had equal opening prices in 10 markets and unequal prices in 44. Linear got 3/3 informative ties and 7/9 informative non-ties. All 54 began with proof coverage, so there is no 256M ordering estimate for the initially uncovered stratum. Zero-width empirical intervals reflect no observed differences on this panel.

Linear spent 12.016B units and published 908 jobs, covering 60 founders with a proof and adding 23 lower points on initially covered founders. Continuing the leader alone cost 10.282B, published 672 jobs and covered 60 with 21 added points. At equal published jobs without a work cutoff, linear lost 15 points to the leader at ten jobs per founder, then saved 12 at twelve [−4, 29]. At twelve the leader used 11.739B and linear 12.717B including all started calls.

## What appeared only on the challenger

Six markets had identical positive-part gains over the leader at job four and unequal gains at job eight. One reversed order. On **test-006** the shared leader stayed at 383. Compensation started at 384, reached 382 by job four and stopped improving. No donor started at 395, reached 385 at four and 377 at six. Only the paired and shuffled rules selected it. It had four distinct improving local split replacements on the opening witness, the others zero.

We [parsed the actual proposals](cursors_race_physical.py) from all 768 paid job pairs, matched them against 1,536 job entries and checked all 846 admitted offers. The reference set for a challenger includes the starting tree, donors, opening offers, opening witnesses and every proposal and published search witness of the leader through eight jobs. A novel proposal differs in rooted topology after canonicalizing child order. A novel partition has a previously unseen set of child clades. A physical star additionally records the parent and child internal genomes as reference-relative states. Counts are distinct within founder and arm, without treating raw file differences as novelty. These comparisons describe observed deliveries only. A grammar might implicitly generate additional trees.

At 256M linear's 40 challengers published 110 continuation offers. Across 36 founders, 97 distinct proposed topologies were new to the reference. Of 199 new partitions, 162 were present in the last paid challenger witnesses, 73 on challengers beating the fully extended leader. Of 599 new physical stars, 367 survived and 142 were on such winners. Price-rank bought the same number of challengers, with 68 distinct new topologies and 121 of 148 new partitions surviving. The difference in novelty is an outcome of selection and continuation.

## A lower-cost ranking hypothesis

After seeing test-006, we compared [simple reachability measures](cursors_race_local.py) on the four archived three-arm menus, replaying the present eligibility and linear purchase filters at 256M. The count of distinct improving local split replacements on the opening witness was useful. Each counted split comes from a strictly improving degree-preserving local swap scored over the full alignment. Different ways to reach one split count once. This feature is already available in the linear model. Ranking directly by the count separates it from the other coordinates. Equal counts break toward the cheaper opening.

| Seed | Informative pairs | Correct by count | Saving over leader by count | By linear | By price after best single swap |
|---|---:|---:|---:|---:|---:|
| 7719321 | 18 | 8 | 53 | 55 | 57 |
| 7719322 | 19 | 13 | 51 | 45 | 47 |
| 7719323 | 20 | 15 | 42 | 35 | 24 |
| 7719457 | 12 | 10.5 | 53 | 48 | 30 |

These are retrospective comparisons. The first two cohorts use different verifier regimes and supplied training or calibration observations. The count ranked poorly on 7719321. On 7719457 it recovered every point available within the common purchase rule, including the same test-006 switch as the shuffled and paired models. We considered several direct summaries, all reported in [the control table](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/local.tsv). A useful next test would register this count against linear and ask whether residuals predict the remaining errors conditional on equally many distinct replies.

## Timing, live enforcement and the cost of a veto

Opening estimates take the median arm cost among nine earlier founders with matching initial proof status, ordered by absolute differences in bootstrap work divided by 100k and score divided by 50, added together. The continuation forecast uses the [prior route estimator](alternatives_race.md#a-better-forecast-for-the-last-call) unchanged. On the 192 reserve routes, mean absolute work errors in millions were 8.55 for opening, 4.54 versus 5.25 for repeating the opening cost through job four, and 11.68 versus 50.23 for estimating the last four jobs.

The unguarded linear route overran on 14 founders. Rechecking before each continuation avoided all four continuation overruns but lost 17 upper points and one lower point. In particular test-021 and test-040 had verified an initial proof, then used almost the entire replay allowance on a second proof after a search improvement. The forecast anticipated another expensive attempt. Their actual leader continuations were much cheaper. Ten opening overruns remained, including one where the first proof succeeded after 56.96M replay work.

**Registered live trial.** The [live results](../../../ogi-phylo-results/atg-cursors.dIplKHsI/panel/live/results.tsv) pay planning fees before entry, preserve separate owners and enforce the remaining native allowance inside calls. Nine unresolved bootstraps triggered separate verification deferral, continuing all three starts and checking a final literal with 128k production and 1M replay units. Linear, incidence and shrinkage all reached 18,615 upper and 13,070 lower, compared with 18,636 and 13,070 for price-rank. Full reached 18,621 and 13,070. The paired ranker reached 18,610 and 13,070. Shuffle reached 18,610 and 13,071. All 64 founders retained verified coverage. These are sums of independent synthetic endpoints.

**Exploratory native retry.** After seeing the lost reserve publications, we [fixed a retry condition](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/intervene/plan.json) before viewing the completed live tables. Only a forecast veto after the openings with a verified floor, no bootstrap deferral and at least 12M remaining was eligible. We kept each live plan, donor purchases, fees and proof owners. Every subsequent call ran against its own remaining allowance. We stopped after any partial call or with less than 12M left. The two variants either retained the live verification purse, capped at half the remaining call allowance less 3M, or deferred new verification during continuation.

| Linear route | Upper | Lower | Total work, billions | Peak, millions | Extra completed calls |
|---|---:|---:|---:|---:|---:|
| Live forecast veto | 18,615 | 13,070 | 10.735 | 242.792 | 0 |
| Retry with normal purse | 18,579 | 13,071 | 10.941 | 253.393 | 10 of 11 |
| Retry with deferral | 18,575 | 13,070 | 10.852 | 248.391 | 12 of 12 |
| Defer then check winning literal | 18,575 | 13,071 | 10.869 | 248.391 | 12 plus 5 proofs |

Seven linear founders qualified. Six improved. Normal verification saved 36 [9, 68] over stopping, with one partial call. Deferral saved 40 [9, 75], including four extra points on test-008. The intervals condition on the chosen post hoc intervention. We then tried a [final verification](cursors_race_refresh.py) on the winning literal only where at least 12M remained after these retries. This uses the normal 3M production limit and the live replay purse. Five calls cost another 16.725M on linear across the cohort and recovered one extra lower point on test-021. The paired and shuffled policies both reached 18,570, with lower totals of 13,071 and 13,072 respectively. No intervention exceeded its 256M allowance or lost a previous endpoint.

Across all policies the [retry](cursors_race_retry.py) and final verification required 29 and eight distinct new invocations respectively. Identical invocations were reused but fully billed to each consuming policy. The stronger scheduling hypothesis is to use the forecast to size the next verification attempt, preserving search access where the native meter can safely enforce the remaining limit. The intervention was motivated by observed failures and needs a fresh test.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-cursors.dIplKHsI/race/) includes decisions, observations, per-founder receipts and checks. A preliminary reporting pass used the name `full` for both realized cost and a predicted score. This affected one rank diagnostic and was corrected to `pair_work` with a collision assertion. The sealed predictions, decisions, payments and policy totals were unchanged. The earlier diagnostic tables are isolated under `invalid-first-grade`.

From the repository root with the archived study and its predecessor directories present, run

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
W=$(realpath ../ogi-phylo-results/atg-cursors.dIplKHsI)
python -B -m unittest discover -s docs/atg -p 'cursors_race_tests.py'
for stage in opening lock
do
  python -B docs/atg/cursors_race_lock.py "$W" "$stage" --check || exit 1
done
for part in grade physical local retry refresh
do
  python -B "docs/atg/cursors_race_${part}.py" "$W" --check || exit 1
done
~~~

Each check rebuilds the indicated tables from saved calls. The original acquisition and both interventions used external verification separately from search billing.

A second verification from fresh processes matched every receipt for the 29 retries and eight literal refreshes. To repeat that pass after setting `W` above, run

~~~sh
python -B - "$W" <<'PY'
import csv, json, subprocess, sys
from pathlib import Path
w = Path(sys.argv[1])
install = w / "release/budget"
verifier = install / "share/larch3/larch3_joint_replay.py"
for stage in ("intervene", "refresh"):
    with (w / "race" / stage / "calls.tsv").open() as stream:
        calls = list(csv.DictReader(stream, delimiter="\t"))
    for row in calls:
        folder = Path(row["folder"])
        raw = subprocess.check_output([sys.executable, "-B", verifier, folder / "run",
                                       "--larch3", install / "bin/larch3"])
        assert json.loads(raw) == json.loads((folder / "check.stdout").read_bytes())
    print(stage, len(calls))
PY
~~~
