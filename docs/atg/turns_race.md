# Choosing a challenger from improving splits

**The opening cost forecast excluded 35 points of potential improvement. Ranking by split count missed two more.** On 64 fresh synthetic founders, the count saved one upper point and gained one lower point over linear ranking. The spectral tie rules did not change a purchased choice relative to linear tie-breaking. The larger opportunity appears to be predicting the cost of the proof schedule that will actually run.

## What was locked

The [design](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/plan.json) preceded the first native call on seed 7719458. The [opening seal](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/opening.json) beginning `227535ee` fixed the code, training sources and opening estimates before buying 192 two-job starts. The [decision seal](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/lock.json) beginning `229fc9ae` then fixed 640 policies and 108 additional interventions from those paid starts. No continuation job was acquired until both seals were in place.

Each policy has 256M native work per founder, including a prepaid donor menu and forecasting allowance. Calibration and application used 2.127 CPU seconds in total, within the eight seconds charged. The measurements exclude historical training, process imports and external audits. See the [paid panel](turns_panel.md) for proof purses, the common treatment of ten unresolved bootstraps and verification controls. Each policy preserves its strongest verified lower owner independently of its cheapest tree. All 748 purchased routes reconciled on call bills, schedules and endpoint owners. No historical d1–d10 result is inferred from this experiment.

For the other 54 founders, shared labeling, compensation and no donor each advance two jobs. The cheapest witness leads. Higher opening price breaks against a candidate and the arm name breaks any remaining tie. Each candidate gets a forecast of the cost of two more jobs on the leader and two on the candidate. A candidate is eligible if both pairs are predicted to fit. Price takes the cheapest eligible choice. The remaining rankers buy a second continuation if the best eligible linear margin is positive, then choose among all eligible candidates. Their 36 purchases cover exactly the same founders.

The [frozen model](turns_race_model.py) uses the [39 observed features](preserve_race.md#models-and-information-flow), ridge, normalized incidence and off-diagonal residual coefficients fit on seed 7719321. The continuation clock uses prior route costs from 7719322. Opening estimates use nine earlier neighbors from 7719323 with matching initial proof status. Seed 7719457 motivated the [direct count](cursors_race.md#a-lower-cost-ranking-hypothesis). None of these models was refit.

On a rooted opening witness, exchange a child subtree with its parent's sibling subtree. Reassign internal states and price the whole alignment including the reference edge. Keep only strictly cheaper trees. Count the distinct new descendant sets, giving a clade one vote even if different exchanges produced it. The direct rule prefers more such clades. Only on equal counts do the other count rules compare linear scores, linear plus one quarter of the spectral correction, the full correction or the shuffled residual control. The original implementation shuffles training residuals within each founder.

## What the interventions bought

The two candidate interventions on each ordinary founder were purchased even when the policy would have declined both. They share identical opening receipts and continue the original leader first in each round. Each route is charged in full. This lets us measure a candidate's effect under this scheduler even when another candidate was selected. It does not evaluate arbitrary unseen starts or longer horizons.

| Policy | Challengers purchased | Upper | Lower | Work, billions | Jobs |
|---|---:|---:|---:|---:|---:|
| Single shared | 0 | 18,984 | 13,176 | 6.033 | 672 |
| Leader alone | 0 | 18,919 | 13,176 | 9.945 | 888 |
| Price | 46 | 18,880 | 13,180 | 11.944 | 1,158 |
| Price with linear purchase rule | 36 | 18,880 | 13,180 | 11.521 | 1,104 |
| Linear | 36 | 18,864 | 13,179 | 11.791 | 1,104 |
| Split count | 36 | **18,863** | **13,180** | 11.782 | 1,104 |
| Count then linear, quarter, full or shuffled | 36 | 18,863 | 13,179 | 11.812 | 1,104 |

The challenger column excludes the ten common deferrals. Scores include them. All 64 founders retained checked lower owners. The direct count changed five decisions relative to linear. It saved one upper point on test-063 and gained one lower on test-023. Both savings have paired 95% resampling intervals [0, 3]. Against the three-opening leader alone it saved 56 upper points [25, 94] in 13 wins and gained four lower points [0, 9] for another 1.837B work. We resampled complete founders 5,000 times with seed 7719458. These are marginal intervals without multiplicity adjustment.

For each [paid intervention](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/candidates.tsv), let \(L\) be the leader-only price, \(F\) the best price from the starts and the leader's own publications in the paired schedule, and \(C\) the paired result. The net saving is

\[
L-C=(F-C)-(F-L).
\]

The first term measures the challenger's contribution beyond the delayed leader. The second measures the cost of delaying or shortening that leader. All 108 interventions had zero measured delay loss on this cohort, 28 lowered the price and nine raised the lower endpoint. This is a fixed budget comparison. Every extra branch consumed work.

All 54 paired contrasts were observable at job four. Of 21 differences at the final cutoff, ten were still tied at four and two had the opposite sign. On test-003 the advantage of compensation over no donor went from +2 at four to −1 at six. On test-012 the advantage of shared over no donor went from +1 to −2. Only 53 comparisons reached all later matched checkpoints. [The trajectory audit](turns_race_trace.py) leaves missing observations blank.

## Did the spectral correction find a tie signal?

Only 13 founders had equal counts, and only four of these had different final margins. Of six ties purchased by the common rule, three had different margins. All spectral tie variants and the linear tiebreaker made the same purchases. The full correction did reverse a predicted order on one further tie where the common purchase rule abstained, test-024. Both outcomes cost 286 there, though the no-donor route retained a 222 proof against 221 for compensation.

Over all 21 informative comparisons before filtering, linear and the direct count each got 15 correct, and count followed by linear got 16. Tied predictions earn half credit. On the 13 equal-count markets, root mean squared error for the paired margin difference was 2.37 linear, 2.40 quarter-strength, 2.55 full and 2.57 shuffled. If \(r\) is the linear forecast error, observed minus predicted, and \(d\) the change to the forecast, the reduction in squared error is \(2r^\top d-d^\top d\). For the full correction on ties the alignment term was −6.33 and the penalty 5.59. Both worked against the correction. Across all 54 markets the alignment was +18.99, below the penalty 48.83. The quarter correction reduced total squared error by 1.70 across those markets. These [continuous diagnostics](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/energy.tsv) do not establish an advantage in decisions.

## What the count measures

We traced actual clade identities into admitted offers and later search witnesses. Among 36 challengers selected by count, 69 of 132 counted clades occurred in later offers and 64 remained in their final paid witnesses. Of those, 31 never appeared in the leader-only opening witness, subsequent offers or later witnesses. Twelve of 13 winning challengers retained at least one counted clade. Eight retained a clade absent from that leader trajectory. A clade can have many physical realizations, so this tracks split uptake, without claiming the precise local exchange was executed.

The [supplementary probe](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/probes-plan.json) and [ranking rules](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/probes-ranks.json) were specified after initial policy locking and before reading continuation outcomes. For each of 162 ordinary opening witnesses, take the best improving exchange per distinct inserted clade in canonical traversal order. If no exchange improves, take up to eight neutral replacements ordered by clade bitset. Enumerate subsets whose central internal edges have disjoint endpoints, apply descendant moves before ancestor moves and verify that every selected clade survives. This is an exact calculation over the restricted menu.

* Across the starts there were 340 strictly improving clades. Summing independent gains suggested 637 points. The maximum additive score on disjoint moves totaled 545. Exact whole-alignment gains over disjoint subsets totaled 494. Seventeen witnesses had some superadditive subset and 39 had some cancellation. Two witnesses with no improving swap gained a point from simultaneous neutral swaps, the no-donor opening on test-029 and shared on test-059.
* We constructed two matrices. Each row represents one proposed clade. Columns are either signed changes in each site's cost or membership in each feasible nonempty subset. With nonzero rows normalized, the effective rank of the Gram matrix \(K\) is \(\operatorname{tr}(K)^2/\operatorname{tr}(K^2)\), zero for empty response. We preferred more independent site responses and, separately, greater compatibility through lower membership rank.
* Holding the purchase filter fixed, count followed by disjoint width, additive gain or compatibility rank each saved 57 points over the leader. Count alone saved 56. Using site rank to resolve ties saved 52. This [restricted diagnostic](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/probe-ranks.tsv) cost another 11.55 CPU seconds outside the prepaid policy model. These totals reselect paid branches and do not include the added diagnostic cost.

## Why repricing matters more on this panel

Always choosing the best measured intervention or abstaining could save 93 upper points over the leader. [The regret calculation](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/loss.tsv) attributes 35 missed points to eligibility and two to ordering for the count rule. The sign veto cost zero inside the eligible set. All 108 paired routes completed both job-four publications and 107 completed both tails. Forecast mean absolute error for the first two continuations was 5.28M on 90 ordinary routes and 98.87M on the 18 routes that deferred verification. The price had been estimated under ordinary verification even when execution would defer it.

**Post hoc fallback.** On eight founders where neither candidate was forecast to fit, a checked lower owner was available and at least 24M remained, enough for two minimum dispatch thresholds. In a separate [replay](turns_race_reprice.py), override both vetoes only there and buy the count winner, breaking ties by linear. Keep the actual native meter and proof scheduler. The minimum alone cannot guarantee either publication.

| Count then linear | Purchases | Upper | Lower | Work, billions |
|---|---:|---:|---:|---:|
| Original | 36 | 18,863 | 13,179 | 11.812 |
| Relax eligibility, keep sign veto | 38 | 18,852 | 13,180 | 11.859 |
| Override both only on empty eligible sets | 44 | **18,839** | 13,180 | 11.965 |
| Attempt a challenger everywhere with the floor and room | 54 | 18,839 | 13,181 | 12.420 |

The fallback saved 24 upper points in five wins with no losses for 153.49M additional work. The paired interval [5, 49] conditions on this exploratory choice. The maximum actual bill was 253.886M per founder. Extending all 54 ordinary challengers and using the full spectral tiebreaker gave the same upper price and one further lower point on test-024. These are selections among fully purchased hard-budget routes after seeing outcomes. The next prospective test should estimate the search bill under each permitted proof mode, then decide on purchase and verification together.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-turns.jvVVmx1v/race/) includes seals, decisions, per-founder margins, clock diagnostics, clade uptake, probes and receipts for repricing. With the archived cohorts present, run from the repository root

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
D=$(realpath ../ogi-phylo-results/atg-turns.jvVVmx1v)
python -B -m unittest discover -s docs/atg -p 'turns_race_tests.py'
for stage in opening lock
do
  python -B docs/atg/turns_race_lock.py "$D" "$stage" --check || exit 1
done
for part in grade inspect reprice probe trace
do
  python -B "docs/atg/turns_race_${part}.py" "$D" --check || exit 1
done
~~~
