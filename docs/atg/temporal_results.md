# Do prior contact effects improve a four-job decision?

[Native implementation](NATIVE-TEMPORAL.md) · [Trial design](temporal_trials.py) · [Training](temporal_fit.py) · [Grading](temporal_grade.py) · [Paired results](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/summary.tsv) · [Predictions](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/predictions.tsv)

**The predictive operator runs end to end. The additional history did not improve this decision.** Across 96 held founders, a rank-two residual model using only current information saved 122 changes at the fourth job. Including the earlier donor observation saved 95. Always submitting the cheaper immediate layout saved 117. The small difference between 122 and 117 is four better trees and two worse ones. There is little reason to deploy any fitted policy by default.

## Protocol

The [input plan](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/PLAN.json) pins the public binary, replay helper, runner and each input. We regenerated all 120 five-seed and 72 seven-seed founders used in the [four-round study](../../../ogi-phylo-results/atg-time.45BHtNrs/README.md). The additional 48 founders per family use generator indices starting at 190200. We replicated a random quarter of the column count with replacement, shuffled the columns and reversed donor order on odd indices. All test observation hashes differ from training. The same underlying geometry and planted interactions recur. This tests generalization to new instances of these generators. It leaves transfer to natural data open.

Each shared run uses one observation of the committed prefix of two input trees. The root producer then sees the third tree. Every fork pays for preview, pair probes, expansion, assignment and checks under the same budgets. Each run allows four search jobs, one per joint round, 100 million prefix work, 100 million work per root, five million work per proof, zero alternative proof candidates, 120 seconds overall and 16 search seconds. The held runs compare controls on the same initial parent grammar and literal. Every run reached four jobs with no pending update. Only the first root decision ever had a strict expansion gain. We matched 94 such forks among the 96 held founders. Both policies agree automatically on the other two. Proof and work amounts can differ downstream.

The [192 training pairs](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/train.tsv) compare full neighborhood expansion to retaining the first pass. Their trajectories reproduce the earlier aggregate savings of 141, 308, 366 and 340 after jobs one to four. Their lower bounds sum to six fewer points with expansion, including two stronger and five weaker individual outcomes. For each founder we trained on the four signed differences in checked tree price at the ends of the jobs. Lower bounds were evaluated separately. Every founder gets equal weight. The [frozen fits](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/models.json) use a ridge penalty of 0.1 and five grouped inner folds. [Native tokens](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/tokens.json) select the fourth-job horizon. All four models were sealed before the first held run.

## Admission on a common full menu

In [the held comparison](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/test.tsv) the candidate menu includes all one-hop neighbors under the same pivot restriction. The reference keeps the first-pass tree after paying for both alternatives. Positive savings mean a lower sum of tree prices. The lower column is the signed sum of changes to independently replayed lower bounds, where larger is better. Root work is cumulative over the run in millions of metered units.

| Gate | Expansions taken | Immediate savings | After one | After four | Better / tied / worse after four | Lower | Root work |
|---|---:|---:|---:|---:|---:|---:|---:|
| Base | 0 | 0 | 0 | 0 | 0 / 96 / 0 | 0 | 469.13 |
| Every strict expansion | 94 | 1,739 | −79 | 117 | 19 / 64 / 13 | 0 | 467.75 |
| Request direction | 15 | 90 | 44 | 94 | 8 / 86 / 2 | +2 | 471.58 |
| Direct temporal rule | 22 | 236 | 25 | 94 | 8 / 86 / 2 | +2 | 471.10 |
| Ridge on 12 direct fields | 69 | 1,425 | −43 | 88 | 15 / 71 / 10 | +1 | 467.53 |
| Ridge on all fields | 53 | 933 | −37 | 108 | 15 / 75 / 6 | 0 | 469.43 |
| Rank two on current fields | 69 | 1,374 | 6 | 122 | 17 / 70 / 9 | 0 | 466.93 |
| Rank two with history | 58 | 1,092 | −22 | 95 | 15 / 73 / 8 | 0 | 469.07 |

The direct model uses features 0–11. The snapshot ablation also includes 12–17, including **current** signed interaction extrema, and zeros the historical inputs. The full model uses all 28. It changed 17 actions compared with the snapshot ablation. Two led to better final trees, three to worse and twelve to ties. Five-seed savings fell from 105 to 103. Seven-seed savings fell from 17 to −8. A single donor prefix supplies limited history. Prior attempts, age, call index and several other channels are constant at this first decision. A model fitted here has no evidence about the effect of many successive paid attempts.

For a negative control we [permuted the history columns together](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/shuffle.tsv) across held founders within each family, keeping the same model and current features. Both actual branches had already been run to completion. The native decisions in the unshuffled run match the sign of the corresponding floating-point predictions. Of 256 shuffled assignments, 195 equaled or exceeded 95 changes saved. The shuffled mean was 105.94. This is a retrospective diagnostic. Permuting an observation can yield impossible histories.

Request direction and the temporal rule differ on seven actions, all ending in ties against each other. Each improved two lower bounds over base and lost none. The rank-two historical gate improved two bounds and lost two. These proof changes arise from the resulting path through the grammar and proof search. No new proof rule is involved.

## Ordering under a narrow menu

The [separate menu experiment](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/sweep/menus.tsv) uses the same held inputs. It admits three neighbors and always accepts a strict improvement. Direct order found 32 immediate wins over its first pass and temporal order found 14. Relative to direct, history ordering cost 401 extra changes immediately and 25 after four jobs. It finished better six times, worse four times and tied 86 times. All 25 extra changes in aggregate came from the five-seed family. One proof bound rose. The two orders consumed 450.98 million and 444.67 million root units, respectively. Matching the number of additions does not equalize compute.

## Checks and next use

All 1,344 runs went through native admission and independent replay, covering 8,364 proof entries. The feature ledger and the fixed-point action were checked at every predictive decision. No first decision changed sign under quantization. The [trajectory audit](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/validation/lineage.log) reconstructed 6,199 root and prefix calls, 12,553 snapshots, 931,210 edge occurrences and 1,303,360 explicit probe rows. Inputs recur across arms. These counts describe the audit workload.

The [neutral retention controls](temporal_probes.md) suggest a stronger experiment. Preserve a small number of explicitly tied donor alternatives that enable different future probes. Intervene at several later decisions in a trajectory and record a budget-matched continuation for each branch. Include a same-witness, different-rights comparison. Charge the work to reconstruct a donor if the alternative was released. Gate the expensive preview behind actual competition where possible. Retain the current-only predictor as a control.

## Reproduction

Use a Python environment with NumPy for training and grading. The public binary needs no model runtime. The test stage uses the saved tokens. The menus stage is separate. The runner requires fresh arm destinations.

~~~sh
Q=../ogi-phylo-results/atg-temporal.CjBMtnKj
out=$(mktemp -d)/sweep
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/temporal_operator_test.py
python3 -B docs/atg/temporal_trials.py "$out" prepare \
  --binary "$Q/install/bin/larch3" --helper "$Q/install/share/larch3/larch3_joint_replay.py"
python3 -B docs/atg/temporal_trials.py "$out" train --workers 8
python3 -B docs/atg/temporal_fit.py "$out"
python3 -B docs/atg/temporal_trials.py "$out" test --workers 10
python3 -B docs/atg/temporal_trials.py "$out" menus --workers 10
python3 -B docs/atg/temporal_grade.py "$out"
~~~

To check the archive without rerunning the solver, pass `"$Q/sweep" --out "$(mktemp -d)"` to the grader. To run the exported model with the shared command in the [public guide](../../README.public.md#steer-expansion-with-grammar-history), use `--root-gate predictive --root-model "$token"` with a token from the JSON object. The fitted full-menu experiment used `--root-expand 65536 --root-order direct`.

The [four experimental tokens](temporal_tokens.json) are included for inference without NumPy. This example reproduced the archived literal at TOTAL 137 including UA 1 and replayed the interval 93–137. Recorded elapsed times can change the proof file digests.

~~~sh
Q=../ogi-phylo-results/atg-temporal.CjBMtnKj
p="$Q/sweep/inputs/fresh5-000"
token=$(python3 -c 'import json; print(json.load(open("docs/atg/temporal_tokens.json"))["operator"])')
run=$(mktemp -d)/predictive
"$Q/install/bin/larch3" joint --shared-grammar --source "$p/0.pb" \
  --donor "$p/1.pb" --donor "$p/2.pb" --out "$run" --rounds 4 \
  --slice-jobs 1 --search-seconds 16 --proof-work 5000000 --proof-candidates 0 \
  --temporal --root-work 100000000 --root-prefix-work 100000000 \
  --root-expand 65536 --root-order direct --root-gate predictive \
  --root-model "$token" || test $? = 3
python3 -B tools/larch3_joint_replay.py "$run" --larch3 "$Q/install/bin/larch3"
~~~
