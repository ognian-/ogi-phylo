# What a purchased donor reveals

The slot observation records the donor's top partition and which of its child groups gain a structural alternative relative to the prefix and current action. The runner can collect this after buying a donor, before paid refinement. A forecast uses the same convention on hypothetical donors.

## Native scope

`src/larch3_joint_slots.cpp` accepts a sequence of literal native trees on one validated ordinary reference and named observation basis, with at most 64 tips. The final tree is the donor. Slot extraction works on the top parent immediately below the UA. It reads one earlier tree at a time alongside the donor. Unordered partitions are exact bitsets over bytewise sorted sample names.

An older parent matches when its child partition and its full sparse internal genome agree. A slot of size at least three changes if no matching parent previously supplied that child's immediate split. Different literals can supply different slots. Child genome labels, the specific new splits, and changes deeper in the tree are omitted from the observation. This captures the eight triplet choices on the pilot. A general DAG would need explicit treatment of multiple incoming alternatives and deeper slot positions.

The output folds the tip count, number of top groups, each top group in order of its lowest tip rank, and the changed groups' lowest-rank bits into a 64-bit word. `next_slots.py` reproduces this convention. The result is a within-basis forecast key. It is unsuitable for proof checking or establishing exact graph equality.

## Frozen panel

The archive is `../ogi-phylo-results/atg-native-adapt.VO62Qkr5/slots`. We tested the linked implementation on all 64 founders and 12 actions per founder. Extraction used a median 173,278.5 work units per observation, ranging from 101,047 to 276,001. Reruns with one unit less than the measured work or one byte below the measured allocation peak stopped without returning a signal. Additional tests cover reordered siblings, recombination across matching literals, different top genomes, the 64th leaf, observation mismatch, DAG rejection and oversized inputs.

Across each founder's 512 possible partition and slot combinations, no keys collided or used the reserved zero value. Every realized code had positive forecast probability. The mean prior mass left by an observed code was 14.0%, averaging uniformly over the 768 action contexts. The observed donor gave a single code across the menu on 51 founders, two codes on four and three on nine.

| Observation | Mean entropy under frozen donor law, bits |
|---|---:|
| Top partition | 1.000 |
| Partition and changed count | 2.121 |
| Partition and changed positions | 3.807 |
| Complete donor identity | 5.614 |

Entropy measures how well the observation distinguishes donors. The mean within-founder range across actions was 0.257 bits for slot positions. Thus buying any action can reveal substantial information, while optimizing the first action specifically for this channel has less room.

## How much information concerns the second action?

For each fixed first action and hypothetical donor in the frozen direct model, the target is to stop if the first action already wins. Otherwise the target is the complete tied set of winning second actions. Within each observation cell, one common second action minimizes expected forecast regret. Regret is the better score of the two purchased actions minus the donor's minimum over the whole menu. Choosing the first action again represents stopping at no additional cost. A cell is incompatible when no common action eliminates regret. The results average all founders and first actions uniformly, with donor mass from the frozen law. Duplicate donor identities are pooled for entropy.

| Information after first action | Winner entropy left, bits | Mass in incompatible cells | Mean forecast regret |
|---|---:|---:|---:|
| None | 0.5814 | 33.33% | 0.09258 |
| First three score checkpoints | 0.1887 | 16.78% | 0.04247 |
| Checkpoints and partition | 0.1595 | 9.57% | 0.04182 |
| Checkpoints, partition and count | 0.1060 | 5.10% | 0.03290 |
| Partition and positions alone | 0.1110 | 3.28% | 0.01072 |
| Checkpoints, partition and positions | 0.0347 | 1.98% | 0.00905 |

Positions carry more decision information than counts under this model. Adding the forecast terminal score to the last row left expected regret unchanged. These are hypothetical responses using the same model both to choose and to score. They measure room for improvement under the model. Only separately verified outcome comparisons can establish whether it transfers to actual decisions.

## Exploratory transfer at fixed first action

We replayed all 768 fixed first contexts on verified outcomes, allowing one further purchase. Each arm sees only the first trajectory and its specified observation channel before choosing. Absolute comparisons price second-action improvements against the actual incumbent. The relative comparisons introduced after inspecting the absolute results compare each hypothetical donor's predicted scores for the two actions. The known-donor diagnostic uses the true donor identity to restrict the forecast model, with the same absolute decision rule. It is an information ablation, never a deployment input.

| Direct model | Total excess over verified menu | Second purchases | Contexts without a bound |
|---|---:|---:|---:|
| Trace | 282 | 558 | 55 |
| Trace and count | 281 | 525 | 54 |
| Trace and slot positions | 282 | 509 | 55 |
| Known donor | 363 | 503 | 56 |
| Relative gains with trace | 254 | 438 | 58 |
| Relative gains with trace and slots | 259 | 367 | 58 |

The apparent information advantage translated mainly to fewer second calls. Even conditioning on the true donor did not recover the forecast score advantage. An error in all terminal predictions for the same donor can distort the absolute threshold for buying another action. Scoring differences removes such a common offset. The observed mean gain per context for relative gains with trace was 0.0365, with a paired founder-bootstrap 95% interval of −0.0091 to 0.0977. The trace plus slots arm with absolute comparisons gained 0.0000, interval −0.0078 to 0.0104. We resampled 64 whole founders 5,000 times with seed 719003. The repeated first choices within each founder share the same donor and outcomes.

Spectral and shuffled channels produced identical totals in this test. Their trace-only absolute excess was 287, increasing to 289 with slot positions. All transfer comparisons are exploratory, account for calls separately and do not establish equal-cost superiority. A fresh test could combine paired improvements with insurance when no verified bound exists. Preserve the observed first score for stopping and measure how often a model wrongly predicts that all other actions are worse.

## Independent follow-up

Before running seed 7719311 we froze the fixed-first comparison of direct trace against direct relative trace in `slots/confirm-fixed-first.md` and `slots/confirm-fixed-first.sha256`. This supplementary analysis uses the same paired bootstrap and stopping rules. The policy lock and 64 founders are under `confirm/`. Additional comparisons use the existing quartet forecast and the same three early checkpoints. All 768 native observations were recomputed after the new policy freeze.

The frozen direct relative comparison did not reproduce the pilot improvement. Total excess rose from 241 to 263. Relative gains triggered 380 second calls instead of 571, with 59 contexts lacking a bound compared to 54. Mean score savings per context were −0.02865, interval −0.07422 to 0.00000. Direct trace plus slot positions reached excess 206 in a separate exploratory comparison. Spectral and shuffled channels again gave identical totals.

| Quartet forecast on the follow-up | Total excess over verified menu | Second purchases | Contexts without a bound |
|---|---:|---:|---:|
| Trace | 62 | 403 | 54 |
| Trace and count | 61 | 333 | 54 |
| Trace and slot positions | 3 | 328 | 54 |
| Slot positions and partition alone | 9 | 397 | 54 |
| Known donor | 0 | 325 | 54 |

The quartet comparison is exploratory. Under its frozen donor law, adding slot positions to the trace lowered the forecast mean regret from 0.07377 to 0.01097 per context. On verified outcomes this change gained 0.07682 per context, interval −0.00391 to 0.21494. The aggregate came from three winning founders and one losing founder. Relative and absolute rules had identical quartet totals. This suggests testing positions specifically in combination with a well-calibrated terminal predictor. The interval includes zero and the repeated contexts are correlated within each founder.

## Scaling beyond this pilot

A scalable extension could intern exact descendant sets on the validated source grammar and index each physical parent by its unordered child-set IDs plus its sparse genome. Matching children by exact immediate partitions can use the same local registry. Count references to each option so an action can be added and removed without rebuilding the prefix. This requires explicit semantics for multiple incoming alternatives, provenance and bypass. Evaluate those cases on grammar fixtures before using the representation for steering. Keep feasibility and proof verification on the exact grammar.

## Reproduction

Run from the repository root with a public binary in `LARCH3` and the archive root in `Q`. The table extraction is retrospective and requires the frozen policy manifest. It must remain separate from forecast construction.

```sh
python docs/atg/next_slots_check.py "$LARCH3"
python docs/atg/next_slots_panel.py "$Q" "$LARCH3" > /tmp/slots-repeat.tsv
cmp /tmp/slots-repeat.tsv "$Q/slots/native.tsv"
python docs/atg/next_slots_info.py "$Q"
python docs/atg/next_slots_value.py "$Q"
# Requires verified policy feedback and the checked action ledger.
python docs/atg/next_slots_transfer.py "$Q"
python docs/atg/next_slots_transfer.py "$Q/confirm"
PYTHONPATH=docs/atg python -c 'from pathlib import Path; import sys; from next_slots_transfer import compare; compare(Path(sys.argv[1]).resolve(), "quartet")' "$Q/confirm"
```
