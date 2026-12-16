# Choosing grammar branches and separating proof conflicts

The previous [adaptive study](adapt_results.md) left two practical questions. Can a short observation tell us which other grammar branch to buy? Can price history identify combinations of inequalities that improve a global proof? This round implements both decisions in the native public and development builds. We kept both modes opt-in.

## What runs in Larch3

* [Portfolio search and replay](../../README.public.md#choose-a-portfolio-of-grammar-branches) read a table of joint forecasts. The same donor scenario indexes every action, so two offers that help in the same circumstances cannot double their expected benefit. [The scheduler](../../src/larch3_joint_portfolio.cpp) caches winner masks, the posterior donor set and all shorter prefix matches. It can buy a final branch for proof coverage. A live purchase opens an independent shared grammar from a common frozen prefix. Its proof remains attached to that branch.
* [Physical slot feedback](next_slots.md) records where the actual arrival contributes a new child partition under a matching physical parent. It supports TREE inputs with at most 64 named tips. Parent genomes matter when comparing physical constructions. They place no restriction on reassignment during parsimony scoring.
* [Conflict widening](next_conflicts.md) retains six price vectors across three passes, prices complementary shape proposals, discovers incompatible pairs and rounds triangles. A new endpoint has to survive the ordinary independent verifier. The price history lives for one widening call. Only the verified recipe can pass between calls.

Forecast generation remains an offline research step. The native decision kernel accepts up to 64 actions, 64 donor scenarios and nine score positions. A two-call pilot considers replies conditional on the observation and can stop after one purchase. This is a finite decision problem. It cannot certify a tree's global optimality.

## Why the paid forecast changed

The [first panel](next_policy.md) tested the additional information in new slots. Under a learned direct predictor, slots reduced purchases from 102 to 91 across 64 founders. The sum of verified scores rose from 20,360 to 20,362. The 95% paired interval for score savings was −15 to 9. On one live founder the first purchase identified the exact arrival, yet the forecast had the two best interventions in the wrong order. Improving the posterior alone could not correct the price error.

The [quartet predictor](next_paid.md) instead follows the producer's first costly rearrangements. After the four pure jobs, the binary reduced trees in this experiment admit a cheap calculation. At an edge, count the biallelic sites supporting each of the three resolutions. The difference between the new and old support gives the gain from swapping subtrees. Predicting which moves the producer actually tries also requires its eligibility rules, site order and tie handling. The implementation scores each distinct ordered tree once and reuses it across donor and action combinations.

We developed this rule on 80 historical founders while the first panel was running, then locked its predictions before viewing the fresh outcomes. It reproduced 768 of 768 six-job prices and 766 of 768 eight-job prices when conditioned on the realized donor. Those are diagnostic scores. The decision policy had to integrate over all 50 possible donors before choosing the first action. In an exploratory replay, the quartet policy with slots spent 69 calls to finish two points above the twelve-action menu minimum of 20,337.

## Confirmation on a second panel

We locked the unchanged predictor, its controls and the portfolio policies on 64 further founders before launching their 768 continuations. The [first roster](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/fresh/actions/held/founders.json) excludes 1,536 previous observations. The [confirmation roster](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/fresh/actions/held/founders.json) excludes all 1,600. Each menu contains twelve actions including hold. The branches of a founder share one arrival and the same eight-job continuation settings. All twelve branches were run to score the alternatives a policy missed. The [live audit](next_live.md) separately checks whether executing only the purchased actions produces the same decision trace and verified witnesses.

The [prespecified scheduler comparison](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/policy/paired.tsv) saved **18 points** on six founders, with no losses and 58 ties. The 95% paired founder bootstrap interval was 3 to 38 points. The quartet policy used three more calls than the pure policy. Total measured charges increased from 1.737 to 1.802 billion units. These figures omit offline forecast generation. The charge includes measured external replay time, which varies with host load.

| Strategy on the confirmation panel | Calls | Sum of checked scores ↓ | Founders attaining menu minimum | Founders with a verified lower bound |
|---|---:|---:|---:|---:|
| Hold | 64 | 20,757 | 38 | 52 |
| Pure through job four, slots and Bellman | 70 | 20,558 | 58 | 58 |
| Direct paid, slots and Bellman | 99 | 20,559 | 56 | 60 |
| Spectral paid, slots and Bellman | 100 | 20,555 | 56 | 60 |
| Quartet, fixed choice of one or two | 100 | 20,540 | 64 | 59 |
| Quartet and Bellman, scores only | 78 | 20,540 | 64 | 59 |
| Quartet, slots and Bellman | 73 | 20,540 | 64 | 59 |
| Quartet, slots and greedy | 72 | 20,540 | 64 | 59 |
| Quartet, slots and Bellman with a third call for insurance | 78 | 20,540 | 64 | 61 |

Three founders had no verified lower bound available in any branch. Insurance recovered both remaining opportunities. These are counts of available proofs. No proof transferred between actions. The [full allocation results](next_policy.md) show that the richer scheduler need not win. Greedy required one fewer call with the same score. Slot feedback saved five calls relative to the same Bellman policy with scores only, with an interval of −1 to 11. The native policy ran on recorded responses for all 64 founders. The live controller purchased its own branches on the first 16. The two confirmation policies attained the menu minimum on all 16. Across both live cohorts, all 96 purchased branches matched independent runs in witness bytes, scores and proof brackets.

The separate [forecast comparison](next_paid.md) always bought two distinct actions using unrounded forecasts. The quartet pair scored 20,540 against 20,552 for direct. Five founders accounted for the difference. With the realized donor supplied only for diagnosis, the quartet forecast matched 768 of 768 six-job prices and 760 of 768 eight-job prices. The remaining errors involve a deeper search after a stall. A retrospective extension explains these misses and still needs an independent test.

These are two synthetic cohorts from the same donor and action generator. Their menu minima do not imply global optimality. No d1–d10 tree improvement follows from these experiments.

## Does spectral uncertainty locate valuable probes?

We [specified a secondary comparison](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/uncertainty-plan.md) before dispatching the confirmation panel. Fix each of the twelve first actions in turn. Choose a distinct companion either before seeing its response or conditional on the three pure checkpoints. For each policy the price of a pair is its lower terminal score. The predicted value of observing the first response is the expected reduction in this price. The [calculation](next_uncertainty.py) uses the same donor across the two forecasts. It also measures how much the predicted change in each intervention's advantage over hold varies across donors.

| Forecaster | Expected value of feedback | Realized saving per pair | Saving on top three probes | Predicted variance | Observed MSE |
|---|---:|---:|---:|---:|---:|
| Trajectory | 0.085 | −0.014 | 0.005 | 0.171 | 6.070 |
| Direct | 0.089 | 0.108 | 0.172 | 0.654 | 5.315 |
| Raw geometry | 0.083 | −0.013 | 0.016 | 0.837 | 5.804 |
| Spectral | 0.082 | −0.014 | 0.021 | 0.828 | 5.682 |
| Shuffled spectral | 0.083 | −0.016 | 0.016 | 0.807 | 5.655 |
| Quartet | 0.100 | 0.134 | 0.214 | 2.529 | 1.779 |

The [results](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/uncertainty-report.tsv) distinguish two jobs. The quartet and direct models both identified first actions where conditioning helped more than average. Spectral dispersion located some large direct-model errors. On the three highest-variance offers per founder the direct mean squared error rose to 9.40 from 5.32 overall. Shuffling gave the identical 9.40 and quartet dispersion found 11.31. This test gives little evidence for a distinct spectral advantage. Keep the permutation control. A useful next target is the uncertainty left **after** conditioning on the actual feasible move set, particularly unresolved ties and changes in search depth. The averages are descriptive. All twelve probes within a founder share one realized arrival.

## Global lower endpoints

The [d1–d10 audit](next_records.md) rechecked the strongest historical lower proof and verified tree for every basis. The [updated intervals](next_records_intervals.tsv) contain one change. **d4 moves from 11,042 to 11,043** against a verified tree of 14,229. A modulus-three correction adds two thirds before rounding. All three native modes issued the same receipt, using the same 407 hybrid entries as before. The minimal control reproduces it with 1.829 billion work units. Credit belongs to checking the previous packing again. The new conflict search added no further record. The two closed cases remain d5 and d9.

From weaker historical starts the new conflict search beat the better control by five points on d3 and d4 and lost 17 on d1. Removing triangle rounding at fixed masses cost two points on d1 and d3 and one on d4. Thus a useful inequality can still arrive in a worse overall packing. All 22 controls were repeated on the final binary. All 16 published receipts passed native replay and independent arithmetic reconstruction.

The [ceiling audit](next_conflict_residue.md) found nonnegative integer vectors satisfying **every stored hybrid row**, even unpaid ingredients, at 11,006 on d1, 7,934 on d3 and 11,043 on d4. Changing masses, rounding further combinations or using a new modulus on just these rows cannot beat those values. These vectors may have no corresponding tree. They constrain what this finite proof system can show.

## Recommended continuation

1. Port the quartet response calculation to a native library routine. Preserve physical branch order, the exterior Fitch message, nomination quotas and tie decisions. Test the deeper fallback on a new roster before enabling it. Extend the benchmark to nonbinary and multistate inputs, wider production menus and longer histories. Count cache construction and the shared chart in end-to-end comparisons.
2. Keep the inexpensive greedy policy and fixed-pair controls. Estimate the benefit of a proof-bearing alternative among tied predicted winners before paying for insurance. Compare a model that forecasts lower-bound improvement with the current binary coverage rule.
3. For each record, price directly against the stored integer vector. Reject a prospective separator that the vector satisfies unless it helps exclude another surviving vector. Retain multiple counterexamples. Seek bundles covering all of them, then reoptimize and replay. Measure new upper and lower records separately from recovery on weaker starts.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/README.md) contains both private input rosters, forecast locks, per-action receipts and test logs. The linked component reports describe the separate grade and regeneration steps. From the repository root with the archived environment, recheck both complete panels and the uncertainty study with

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-native-adapt.VO62Qkr5
python3 -B docs/atg/next_panel.py "$Q" --cpus 0,1,2,3 --check
python3 -B docs/atg/next_panel.py "$Q/confirm" --cpus 0,1,2,3 --check
python3 -B docs/atg/next_uncertainty.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'next*test.py'
~~~

Choose CPU IDs allowed by the local affinity mask. The [initial](next_fresh.py) and [confirmation](next_confirm_fresh.py) generators create new menus only in empty target directories. The first uses the earlier installed joint producer to preserve the original comparison. The second uses the new public installation. Both use the same continuation settings.
