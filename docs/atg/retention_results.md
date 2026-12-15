# Can grammar history predict which tied donor to keep?

[Native implementation](NATIVE-RETENTION.md) · [Exhaustive qualification](retention_oracle.md) · [Historical inputs](retention_frozen.md) · [Experiment archive](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/)

**Acquiring neutral productions helped on these planted grammars. History gave no additional aggregate saving over a learned current-only policy in the three-decision batch.** On 96 held founders, both models saved 120 changes after four search jobs relative to measuring the menus and holding. Ten trees improved, two worsened and 84 tied. Four independently replayed lower bounds improved by one each. The rest were unchanged. The runs do not establish an equal-time speedup.

## Experimental design

[The driver](retention_trials.py) pins the [plan and input hashes](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/PLAN.json) and uses the same [generator families and outer split](temporal_results.md) as the earlier expansion study. Each founder has a tree and two donor trees. The 120 five-seed and 72 seven-seed training grammars reward complementary contacts by design. The two held groups have 48 new instances each, changed column multiplicities, shuffled columns and alternating donor order. The grader checks disjointness by observation digest. These are new examples of related planted structures. Performance on natural populations remains open.

The earlier study gated a larger conditional chart. This experiment acquires a right before ordinary root repair. It uses no expansion gate. Keep the two baselines separate. Each branch has four search rounds, one job per round, 100 million work per root, five million per proof, zero alternative proof candidates, 120 seconds overall and a 16-second search allowance. The seed is 799403361. The default experiment makes three pricing calls before the first search. Each call allows 100 million work, up to 64 contacts and degree three. The spread control places one call before each of the first three searches. All searches and global bounds use the real shared writer.

### Build matched training responses

1. Measure the three slots while holding at each. At the first slot sample one eligible rank uniformly. For the first 12 founders of each family also draw a second rank without replacement where available. Record the inclusion probability.
2. Run each sampled branch from the same input with the previous actions fixed. Hold all later slots. Recompute the exact panel at each decision, charge tree construction and submission to the action that incurred them, and replay the proof receipts. Only the first draw advances the prefix.
3. At the next slot reuse that primary branch as the **control**. Match the entire prior panel history and the current source, witness, rights, pair prices and features before comparing scores. Each label is the price after job $j$ in the control minus that in the branch. Both can improve. The next-branch price is never an input.
4. Give each sampled action weight $1/(n\pi)$ with $n$ eligible and $\pi$ the inclusion probability. This gives each decision unit total weight. Equalize total weight per founder. Fit all four signed horizons with ridge 0.1 and grouped inner folds. [Freeze](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/frozen.json) the fourth-job integer tokens before starting any held trajectory. Each policy must face its own subsequent menus.

The [636 training comparisons](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/training.tsv) came from [828 full runs](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/train_runs.tsv). There were 576 distinct decision points, 504 with at least two eligible alternatives. The seven-seed family typically reached just one eligible contact at the third fork. All 1,260 accepted ties across these repeated trajectories changed the stored source and preserved the incumbent file byte-for-byte. The [snapshot audit](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/train-audit.json) found 1,968 pairwise pre-action comparisons with identical incumbent bytes but structurally different DAGs. Such comparisons share founders and prefixes. They confirm that the intervention changed the grammar. Shared prefixes limit the number of independent observations.

Only 29 of 636 action labels were nonzero after four jobs. The sum of the signed fourth-job labels was +252 on five-seed training examples and −33 on seven-seed examples. These descriptive totals include repeated prefixes. Large rare gains and cohort differences make aggregate scores sensitive to the panel.

## What history can distinguish

[The within-menu audit](retention_aliases.py) asks whether two eligible actions have equal current features and distinct historical coordinates. It also checks the unpooled signed field on comparable third partners, excluding the two actions being compared. A missing measurement cannot resolve a tie.

In the [training forks](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/aliases-train.tsv), 1,245 of 2,568 eligible pairs tied on the first 12 coordinates. **All 1,245 tied on all 28.** On comparable third partners the ordered signed observations also agreed. Of 1,056 eligible rights with historical measurements, only 13 carried nonzero previous mixed gain or its moving average. Some 71 moved in any coordinate and 44 in mixed gain. The direct and rank-two tokens agreed on the ordering of every training fork and abstained on the same 27.

For a separate retrospective check we screened [96 less structured grammars](../../../ogi-phylo-results/atg-retain.azY9KPvd/diversity/run.py) with three successive direct selections. Among 288 measured panels there were 46 with no neutral choice and nine with a changed owner score. On the [233 actionable panels](../../../ogi-phylo-results/atg-retain.azY9KPvd/diversity/selected-counts.json), 1,999 of 3,107 candidate pairs tied on current features. [Fifteen pairs](../../../ogi-phylo-results/atg-retain.azY9KPvd/diversity/aliases.json) had different histories across six decisions on four founders. All 15 received different hand-temporal scores.

We [replayed those alternatives and an explicit hold](../../../ogi-phylo-results/atg-retain.azY9KPvd/diversity/confirm.tsv) through four jobs, with the same preceding admissions and later holds. The higher temporal score won four pair comparisons and tied eleven. All four wins came from `prior-058`, where the higher score and hold ended at 27 while the competing branches ended at 28. There was no win over holding. This is a rare example of distinguishing avoidable harm, with no established transfer advantage.

## Held policies over three consecutive decisions

[Run-level measurements](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/policy.tsv) · [Family and overall totals](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/policy_summary.tsv)

Gains are sums relative to `hold`. Positive means fewer changes for TOTAL and a higher endpoint for the lower bound. “Before” measures the start of the first ordinary search after root repair and request handling. Tree comparisons use the final checked literal. Each row covers all 96 founders. An arm may differ from another even when the totals agree.

| Policy | Accepted | Before | Job 1 | Job 2 | Job 3 | Job 4 | Better / tied / worse | Lower |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Hold after measuring | 0 | 0 | 0 | 0 | 0 | 0 | 0 / 96 / 0 | 0 |
| First local ID | 288 | 119 | 135 | 6 | 35 | 97 | 14 / 73 / 9 | +2 |
| Seeded order | 288 | 67 | 95 | −36 | 19 | 64 | 12 / 74 / 10 | +3 |
| Best pair | 288 | 119 | 135 | 6 | 35 | 97 | 14 / 73 / 9 | +2 |
| Hidden triple | 288 | 148 | 173 | 51 | 70 | 116 | 16 / 70 / 10 | +3 |
| Fixed temporal rule | 288 | 148 | 173 | 51 | 70 | 116 | 16 / 70 / 10 | +3 |
| Current-only fit | 240 | 84 | 101 | 101 | 110 | 120 | 10 / 84 / 2 | +4 |
| Rank two with history | 240 | 84 | 101 | 101 | 110 | 120 | 10 / 84 / 2 | +4 |

The full ridge, within-founder history shuffle, omitted transport and omitted direction fits also had the same score and bound totals as rank two. The learned policy admitted 144 contacts on five-seed inputs and 96 on seven-seed inputs. It saved 102 and 18 changes respectively. Compare the early and late rankings. The triple rule led the learned policy by 72 changes after one job and trailed by four after four. Seeded order went from a 95-point advantage to a 36-point deficit and finished ahead by 64. Crediting a production at the next search alone would misstate its value.

There were also [348 randomly sampled held interventions](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/held_forks.tsv). Thirty changed the final score. When restricted to the sampled alternatives and a hold at each of the 288 matched forks, the [integer choices](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/held_choices.tsv) of both rank two and direct saved 142 in aggregate. The sum of the best observed nonnegative advantages was 231. This latter number uses hindsight. These fork labels condition on the sampled earlier choices and cannot be summed as an achievable trajectory.

### What the work meters say

The per-call caps, job counts, seeds and observation sets match. Realized costs differ. All columns are millions of units over the held batch. They refer to different meters and should be read separately.

| Policy | Retention | Root | Request | Writer chart | Profile | Proof | Verification |
|---|---:|---:|---:|---:|---:|---:|---:|
| Disabled | 0 | 249.6 | 723.4 | 41.0 | 285.8 | 2,678.8 | 591.3 |
| Measure and hold | 764.3 | 249.6 | 723.4 | 41.0 | 285.8 | 2,678.8 | 591.3 |
| Best pair | 724.5 | 256.2 | 1,913.8 | 56.8 | 394.4 | 2,662.8 | 592.0 |
| Hidden triple | 738.0 | 254.7 | 1,817.5 | 56.2 | 393.6 | 2,655.5 | 590.5 |
| Rank two | 720.9 | 267.6 | 1,624.4 | 54.1 | 369.2 | 2,688.9 | 596.1 |

Holding repeatedly prices an unchanged menu, while admitting removes missing marks and can shrink later panels. Admission raises separate costs, especially downstream request pricing. Disabling retention gave the same checked scores and bounds as holding. A study of equal elapsed budgets would need dedicated timing runs. These runs used shared hardware, with varying concurrency and a period of reduced CPU frequency.

### Compare with the earlier expansion policy

The [cross-check](../../../ogi-phylo-results/atg-retain.azY9KPvd/validation/previous.py) aligned all 96 [earlier trajectories](temporal_results.md) by observation and reference digests, initial source and witness bytes, search and proof settings. The earlier first-pass control, present disabled control and present hold had identical final literals and lower bounds on every founder. The earlier snapshot expansion gate saved 122 changes for 466.93 million root units. Rank-two retention saved 120 for 988.47 million root plus retention units. Both root totals include the optional measurements paid by their respective policies. The earlier experiment used a different binary and a prefix preview.

[The two strategies](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/previous.tsv) do have distinct wins. Retention beat the earlier snapshot gate on 13 founders and lost on 12. Taking the better observed final price for each would save 196 changes. That is a retrospective measure of complementarity. A decision about which producer to run would have to be made before either outcome is known.

## Interleaving search and retention

Moving the same three attempts to the starts of rounds one, two and three is a stronger test of transported information. The ordinary search now changes the grammar between observations. On [the rank-two trajectories](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/aliases-held.tsv), 72 of 721 eligible pairs that tied on current features acquired distinct histories and model scores. In the consecutive batch this count was zero of 600.

We then ran an [additional, post-hoc current-only control](retention_schedule.py) on every held founder, retaining the already frozen coefficients. The [first disagreement audit](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/contrast/decisions.tsv) checks the source, witness, panel features and pair prices through the shared parent. The two policies disagreed on 17 founders, always at slot three. In eight they chose different donors. In nine the temporal model abstained. Only one of the 17 panels showed any movement in the three-channel field on eligible contacts. The history also contains exposure, age and counts of retained or lost partners. Distinct scores by themselves are weak evidence for the value of transporting signed effects.

| Staggered policy | Admissions | Job 1 | Job 2 | Job 3 | Job 4 | Better / tied / worse | Lower |
|---|---:|---:|---:|---:|---:|---:|---:|
| Measure and hold | 0 | 0 | 0 | 0 | 0 | 0 / 96 / 0 | 0 |
| Hidden triple | 240 | 173 | 51 | 71 | 101 | 16 / 70 / 10 | +3 |
| Current-only fit | 253 | 101 | 101 | 100 | 124 | 11 / 83 / 2 | +4 |
| Rank two with history | 244 | 101 | 101 | 110 | 124 | 11 / 83 / 2 | +4 |

Against the [staggered hold](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/spread_summary.tsv), rank two finished four points ahead of its own batch result. The entire increase came from `fresh7-017`. The [current-only control](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/contrast/summary.json) made the same three choices there. The ten-point lead of history after the third job came from abstentions on `fresh5-000` and `fresh5-016`. Both differences vanished at the fourth job. At that horizon every founder matched the current-only fit on checked TOTAL and global lower bound.

## Interpretation for development

**Keep the feature off by default.** A tied donor can make a valuable production available earlier. It can also change the effective menu or cause extra request work. The triple rule is a strong positive control where a generator planted triple savings. [Unrestricted exchange](retention_oracle.md) is a particularly important comparator when affordable. The [historical FHB frontier](retention_frozen.md) gives a different obstruction. All contacts with minimal complementary savings through three later offers are initially uphill.

The next experiment should separate three questions.

* **Which producer is worth paying for?** Route between first-pass repair, expansion and retention under one work budget. Include the price of obtaining the routing features, a wider ordinary menu and an unrestricted exchange control. Reserve the full panel for genuinely contested forks.
* **Which information should persist?** Test forecasts at forks with new or displaced partners and changed response signs. Separate survival indicators from signed movement. Train on multiple interleaved jobs and compare direct, history and history-shuffled models on new founders before claiming transfer.
* **Which contacts deserve joint testing despite an initial debit?** Use the repeated FHB response classes to nominate one representative per distinct conditional pattern, with simple duplicate removal and greedy coverage as controls. Charge the complete joint construction. A dearer forced singleton cannot pass the neutral admission rule. Only a checked witness and independent global proof replay can update the corresponding certified endpoints.

## Verification and reproduction

The main study comprised 828 training runs and 1,884 held runs including the randomized forks and staggered arms. The subsequent current-only staggered comparison added 96. In total 2,808 independent native replays covered 17,086 proof entries with repeated sources and outcomes. Every run reached four searches with no pending update. [No run closed the global gap](../../../ogi-phylo-results/atg-retain.azY9KPvd/validation/review.log). The [batch](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/batch-audit.json) and [staggered](../../../ogi-phylo-results/atg-retain.azY9KPvd/longitudinal/spread-audit.json) audits distinguish the proof bound to a specific snapshot from a later successful proof. All 5,308 accepted retention transitions in the main study preserved the incumbent bytes and changed the source. The 253 subsequent control admissions did so too. A changed source digest by itself cannot prove a different topology language.

The campaigns used native revision `6a48f77`. Revision `bdfaf61` adds an internal panel guard and gives proof replay priority if the committed score reaches a verified floor mid-batch. The [compatibility check](../../../ogi-phylo-results/atg-retain.azY9KPvd/validation/final.log) found no such floor hit in the main study. Three fresh sample runs on that build matched every retention trace and both replayed endpoints. The final local build and the archived study binary have distinct digests.

Use NumPy for fitting and grading. The input folder below contains the previously generated and pinned 288 founders. To regenerate it, run the `prepare` step of [the earlier study](temporal_results.md#reproduction). Use a new directory for the study. A captured replay and matching command permit resumption of completed arms.

~~~sh
Q=../ogi-phylo-results/atg-retain.azY9KPvd
T=../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep
D=$(mktemp -d)/longitudinal
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/retention_trials.py "$D" prepare --inputs "$T/inputs" --install "$Q/install"
python3 -B docs/atg/retention_trials.py "$D" train
python3 -B docs/atg/retention_grade.py "$D" freeze
for stage in policy forks spread
do
  python3 -B docs/atg/retention_trials.py "$D" "$stage"
done
python3 -B docs/atg/retention_grade.py "$D" grade
python3 -B docs/atg/retention_grade.py "$D" spread
python3 -B docs/atg/retention_aliases.py "$D" > "$D/aliases-train.tsv"
python3 -B docs/atg/retention_aliases.py "$D" --split held > "$D/aliases-held.tsv"
python3 -B docs/atg/retention_longitudinal_audit.py "$D/runs" --out "$D/audit.json"
python3 -B docs/atg/retention_schedule.py "$D"
python3 -B docs/atg/retention_grade.py "$D" contrast
~~~

For separate snapshot reports, point the audit at directories containing only the training or held founder subdirectories, as in the archive under `validation/train` and `validation/held`. On held founders use `--schedule batch` or `--schedule spread`. The follow-up control lives under `contrast/runs` so that it cannot change the originally frozen set of runs.
