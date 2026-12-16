# Native temporal prediction, joint steering and integer separation

*16 December 2026 · Native implementation f96a8b9 · [Evidence directory](../../../ogi-phylo-results/atg-directed.LnrCh2No/README.md)*

**The largest observed opportunity was to construct a different continuation after two moves tie.** In an exploratory intervention across three synthetic panels, a second-step choice led to verified trees better than the previous twelve-action minimum on 12 of 192 founders. The same test also exposed one case where supplying a better tree weakened the proof found under a fixed work cap. Keep both proof candidates. **No d1–d10 endpoint improved.**

## What changed in Larch3

The [public interface](../../README.public.md) adds three opt-in operations. Existing schedules and certificate formats remain available.

* [Ordered temporal forecasting](phase_forecast_cli.md) runs in C++ through `joint --forecast`. A reusable bank joins directed subtree and exterior Fitch messages, preserves physical child order and prices eligible exchanges for two paid rounds. The native kernel accepts binary trees with IUPAC masks. The optional `--deeper` changes the predicted terminal price after a stall. Candidate eligibility is a model of the producer. It does not enumerate every possible exchange.
* [Joint steering](phase_policy.md) takes a `portfolio2` model with `--joint-steering`. It conditions on observed checkpoints and slots of the same hypothetical arrival across actions. After expected score and the Bellman call criterion tie, it prefers expected proof value until a proof has been earned, then lower residual risk and stable order. Each purchase still needs its own checked result. Offline Python constructs the scenarios, performs pure refinement and supplies the predictions. These forecasts do not automatically modify a running optimizer.
* [Directed separation](phase_counter.md) uses `joint --widen-counter` with `--points`. It ranks proposals by which of up to 64 integer site-excess vectors they exclude, retaining complementary rows before repacking. Input vectors guide search. Only replay on the all-topology basis can justify a new integer endpoint.

The common index has distinct roles here. Within a tree every site sees one derivation, and a single exchange changes the future choices for all sites. Within a forecast one physical donor indexes the outcomes of every possible action. Within a separation test one integer assignment must satisfy every inequality simultaneously. That last assignment may have no corresponding tree. This distinction prevents a measured grammar price or a failed integer search from becoming a global lower proof.

## What was known before dispatch

The [fresh roster](phase_fresh.py) uses seed 7719312, with 64 founders distinct from 1,664 earlier entries. Each 28-tip founder has twelve actions and 50 weighted arrivals. We sealed the forecast, policy, spectral predictions and live execution design [before dispatch](../../../ogi-phylo-results/atg-directed.LnrCh2No/schedule/producer/start.json). The [panel driver](phase_panel.py) ran the preceding installed producer on all 768 branches to preserve the comparison. The initial predictions were computed in Python. Native parity and execution were checked separately with the new installation. The experiments on selected stalls, tied moves, five-arm exchanges and crossed proofs are follow-ups.

| Fresh schedule | Purchases | Total tree score ↓ | Founders with a verified lower proof ↑ |
|---|---:|---:|---:|
| Hold | 64 | 20,549 | 50 |
| Single predicted action | 64 | 20,325 | 56 |
| Greedy, up to two | 77 | 20,296 | 56 |
| Bellman, up to two | 79 | 20,296 | 57 |
| Joint Bellman, up to two | 79 | 20,296 | 58 |
| Joint Bellman with one insurance call available | 85 | 20,296 | 61 |

All 64 menu minima were recovered by each adaptive strategy in this table. Only 61 menus offered any lower proof. The one additional founder for joint Bellman was test-063, where the best score and lower proof came from separate branches. Empirical per-action success rates matched this gain. In the original menus no founder had two distinct positive lower endpoints, so the data mainly test proof availability. The [2,560 native decision replays](phase_policy.md) include controls and uncertainty intervals. The [live study](phase_live.py) executed both Bellman policies on the first 16 founders. Each bought 20 branches, attained all 16 menu minima totaling 4,912, and covered 15 founders. [All 40 purchases](../../../ogi-phylo-results/atg-directed.LnrCh2No/live/results.tsv) matched independently executed branch results.

## Prediction and resource use

* The [temporal study](phase_temporal.md) matched both native modes to all 2,539 binary tree words from 272 founders. Conditional on the actual arrival, 759 of 768 terminal prices matched. The nine misses involved two unresolved ternary words. Before arrival, mean squared error for the change in advantage over hold was 1.680 for the quartet model, 1.683 with deeper search and 4.228 for direct prediction.
* The fresh panel contained no realized first-round binary stall. In a separate test, installing every donor where the two forecasts differed removed 441 points of absolute error over 110 branches. They represent nine words on seven founders. This checks how the fallback works, leaving its typical value uncertain.
* [Batching by founder](phase_temporal.md) reduced charged native work including setup from 31.71 million to 8.75 million units. Reusing the physical input and slot calculations reduced measured CPU for 64 model preparations from 18.35 to 10.32 seconds with identical model bytes. [At 1,024 tips and 4,097 sites](phase_scale.md) the cache saved 33.1% of distinct-tree kernel work while peak memory rose from 21.36 to 62.46 MiB. At 73 sites it cost 0.9% extra. None of these measurements establishes end-to-end optimizer speed.
* [Spectral downside](phase_spectral.md) had mean squared error 3.229, compared with direct 3.153, raw geometry 3.240 and shuffled 3.386. The paired intervals for the contrasts include zero. After proof utility, risk varied among finalists on only three of 79 purchases. It changed two purchases without additional score or coverage. The exploratory rule allowing a one-point expected penalty lost five realized points. The operator estimates residual risk on an existing menu. It has yet to demonstrate added value for generating new alternatives.

## Opportunities outside the frozen menus

The [paired donor study](phase_ties.md) compared one constructed donor per arm at the same four-job snapshot. Looking through equal immediate gains lowered the sum of all menu minima from 61,173 to 61,151 across the three panels. These additional admissions were exploratory and require more work than a replay. On the fresh panel alone the three gains were 325 to 323, 277 to 275 and 352 to 351. A [separate five-arm intervention](phase_forecast_cli.md) on one unresolved word gave a checked 220 against a previous 223. We keep all these results separate from the primary schedule scores.

The [six-tip reachability study](phase_forecast_cli.md) found a larger potential gain from admitting additional strictly improving exchanges than from resolving ties alone. Its arbitrary multistate starts have yet to undergo ordinary pure refinement. The most useful immediate test is to measure the same decomposition **after** real pure search and after incremental admissions.

## Global certification

The [record audit](phase_records.md) replayed 18 distinct historical inputs and nine newly issued proofs. All existing owners and [verified intervals](phase_records_intervals.tsv) stand. d5 and d9 remain exact. On older v2 starts directed prices gained 12 on d1 and eight on d4 relative to the conflict control and lost eight on d3. Shuffled prices won on d1. The improved d4 reconstruction used no new shape rows in its final receipt. Those figures measure recovery from weaker starts.

The first 48 [integer witnesses](phase_points.md) on d1, d3 and d4 all violated constraints restored at startup. We obtained replacements that obey every stored hybrid row and the restored ordinary bank at the previous endpoint. A second directed run still left the records unchanged. Both true and permuted prices produced rows excluding every sampled point. On the enlarged union of offered inequalities, [replacement searches](phase_counter.md) timed out even at the longer 120-second target. Neither feasibility nor infeasibility has been established there. Offline clique pricing reached the existing d4 floor of 11,043 through rational rounding alone.

## Recommended continuation

1. **Construct and retain competing continuations in the native grammar.** Emit the actual moves underlying the lowest tied terminal price. Reuse the chart, admit only verified improvements or deliberately purchased exploratory alternatives, and retain prior proof-bearing profiles. Test one remaining ternary with direct five-arm, resolve-first and ordinary controls. Freeze new donors and reserve longer histories before observing outcomes. Charge materialization, checks, cache setup and peak bytes.
2. **Measure proof value as a function of witness and work.** Use paired budgets and the crossed source/witness design from the [tie study](phase_ties.md). Compare retaining both receipts with a single incumbent and a fixed allocation. Build a temporal operator on transitions between these constructive choices, with future chart gain and proof change as separate targets. Match direct and shuffled controls on available actions, then evaluate novel nominations separately.
3. **Regenerate counterexamples after each bank change.** Start from the restored bank. Preserve diverse surviving assignments across tight faces. Compare candidate batches by jointly reoptimized rational objective, modular remainder and verified integer endpoint. Keep a distinct unresolved status for timed-out separation. Carry previous proofs through every switch and score against historical records.

## Verification

The public release tests passed all 88 cases across two invocations. The initial CPU restriction skipped the plateau case, which passed separately with unrestricted affinity. The development certification suite passed 76 tests. Python passed 20 new and 21 previous tests. [Logs and installation](../../../ogi-phylo-results/atg-directed.LnrCh2No/final) include the frozen binary. Component reports give their own commands. To re-read the full branch ledger and live subset with the same archived environment, use available CPU IDs in place of the examples where needed.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-directed.LnrCh2No
python -B docs/atg/phase_panel.py "$Q" --cpus 0,2 --check
python -B docs/atg/phase_live.py "$Q" --cpus 6,7 --check
python -B -m unittest discover -s docs/atg -p 'phase*test.py'
python -B -m unittest discover -s docs/atg -p 'next*test.py'
~~~
