# When to relabel an endpoint and when to revisit an old tree

**Following the repaired chart saved 59 points over ordinary continuation on 63 fresh challenges.** Waiting for final publication saved two. The paired intervals include ties. On a smaller four-allele supplement, racing the old and repaired positions performed best among the tested controllers.

## Prospective design

The [plan](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/plan.json) was fixed before generation. The 64 founders use seed 7719460. The first 16 also receive four additional columns with all four alleles represented, cyclically assigned in tip order, keeping the base scaffold. These are paired controls. All 80 observation and reference hashes were distinct and disjoint from the other 2,624 founders in the [panel register](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/panel/fresh/actions/held/founders.json). Results apply to these synthetic grammars.

Each opening uses the cheapest binary scaffold in the historical grammar menu. Its orientation code `k` determines two complementary trees by flipping alternating triplets, `k xor 85` and `k xor 170`. Both receive independently minimizing labels. The shared native grammar admits the first as its source and the second as a donor. The initial comparison intentionally creates scope for recombination. It never forces disagreement by editing assigned states.

### One shared derivation across all columns

`repairs_rights_chart.py` groups identical columns including the reference. Each slot offers child partitions that occur in the physical DAG. The inside relaxation first picks minima per site. The outside pass supplies costs from parents and their other children, with the universal ancestor fixed to the reference. Crossing a unit-cost edge maps each state's conditional cost to the smaller of its current value and one plus the minimum over all four states. This handles triallelic and four-allele observations without changing the model.

A bounded beam retains complete coherent named subtrees. Each row implies one common topology for all columns. It ranks candidate products by the cost of the selected subtrees plus the optimistic outside and remaining sibling messages. Direct drops the outside term except for the fixed reference. Both width-two controls score the same number of rows at opening. Only the conditional width-two proposal goes to native admission.

For each strict proposal, the [endpoint procedure](turns_rights.md) selects labels that already occur on the same partition and minimizes the number of absent physical edges on that shape. A cover over compatible literal donors minimizes donor count, then extra edges, then label debt. It permits up to 12 missing edges. Every materialized donor preserves its original ordered topology, reference and tips. The four-state envelope here rebuilds the current chart per snapshot. Only the earlier biallelic implementation reuses changed paths. The current exact diagnostic separately enumerates up to 100,000 small derivations, with all four states priced independently. These bounds describe the restricted language. All-topology floors require their own checked proofs.

## The endpoint opportunity decays quickly

The [ordinary-path cuts](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/cuts/summary.tsv) hold earlier jobs fixed. Each column of scores sums across the full population. Lower is better. The exact column grades all same-partition relabelings. Width eight recovered that exact optimum everywhere in these cuts.

| Cohort | Jobs | Before | Direct K2 | Outside K2 | Exact | Physical | Calls |
|---|---:|---:|---:|---:|---:|---:|---:|
| Base | 0 | 20,599 | 20,169 | 20,108 | 20,100 | 20,105 | 63 |
| Base | 2 | 19,165 | 19,116 | 19,110 | 19,109 | 19,110 | 22 |
| Base | 4 | 18,820 | 18,814 | 18,815 | 18,814 | 18,815 | 3 |
| Base | 6 | 18,711 | 18,708 | 18,708 | 18,707 | 18,708 | 2 |
| Base | 8 | 18,683 | 18,681 | 18,681 | 18,680 | 18,681 | 1 |
| Four alleles | 0 | 5,987 | 5,882 | 5,865 | 5,862 | 5,865 | 15 |
| Four alleles | 2 | 5,606 | 5,589 | 5,586 | 5,586 | 5,586 | 5 |
| Four alleles | 4 | 5,513 | 5,510 | 5,508 | 5,508 | 5,508 | 1 |
| Four alleles | 6 | 5,490 | 5,488 | 5,485 | 5,485 | 5,485 | 1 |
| Four alleles | 8 | 5,482 | 5,482 | 5,482 | 5,482 | 5,482 | 0 |

At equal width and 7,521 candidate rows the outside message captured 491 of the 499 available base points at opening. Direct captured 430. Incidental physical rights gained three additional points. Every one of the 78 base repair donors had a higher literal cost than the donor it relabeled, with aggregate debt of 2,116. The lower score came from newly available combinations in the shared chart. At width one the outside beam saved only 427. Exact coverage at width two in the [earlier study](turns_rights.md) therefore did not transfer fully. At publication after eight ordinary jobs, the only paid repair gained two points at about 63.0M native work. Jobs two, four and six were added as exploratory timing controls after the primary comparison was frozen. Their values cannot be added to each other or to the final savings.

## The two-turn forecast

In each active case A is the repaired winner and B the pre-repair winner. The four two-job slices use seed 788039, immediate paths and 5M path work. Ordinary search without early repair supplies both the no-intervention control and the endpoint-only policy. Early arms include following the shared minimum, advancing only A, advancing only B and a time-limited race. Race serves A and B once each, then prefers the cheaper local position on each remaining turn with ties to A. Four further schedules cover all continuations of AB.

The [training lock](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/model.json) precedes the fresh AB probes. Training uses 23 earlier two-cursor founders, four plans per founder, with founder means removed from the remaining one- and two-slice gains and producer costs. The signals combine each cursor's local and shared movement, observed producer and chart work, changed edges, nodes and chart states, and a signed price margin before and after the first two turns. `memory_shared.py` supplies linear ridge, spectral, residual and within-founder shuffled comparisons. The [predictions](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/forecast.json) were frozen before any of the four continuations or ordinary controls ran. The largest predicted two-turn gain wins, breaking ties by lower predicted producer work then plan order.

The scripts purchase every scheduled branch and independently replay the native ledger. A separate AB probe for forecasting is checked against every corresponding continuous run by producer work, local and shared prices, predictor vectors, physical grammar and witness digest. This supports a one-pass controller estimate. The separate `repeat_*` accounting charges both the actual probe and one entire repeated run, including their proof attempts. Each policy pays its own native acquisition, proof, verification and producer costs. A 256M publication cut reads the last completed point in the ledger. It does not stop the native process. The base Python endpoint pass including donor construction cost about 4.70 CPU s at opening and 1.64 CPU s at final publication. Those expenses, model fitting, exhaustive grading and external replays are separate from native work.

## What survived eight jobs

The [active trials](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/grade/totals.tsv) compare the same 63 primary founders and 15 paired multiallelic challenges that triggered a strict opening repair. The full ordinary-path table above includes the two inactive controls.

| Policy | Base 63 | Four alleles 15 |
|---|---:|---:|
| Ordinary, never repair | 18,351 | 5,089 |
| Repair only at final publication | 18,349 | 5,089 |
| Early repair, follow shared best | 18,292 | 5,072 |
| Early repair, pin repaired A | 18,313 | 5,072 |
| Early repair, keep old B | 18,342 | 5,082 |
| Race after AB | 18,308 | 5,058 |
| Direct forecast | 18,329 | 5,082 |
| Spectral forecast | 18,323 | 5,074 |
| Residual forecast | 18,327 | 5,062 |
| Shuffled residual | 18,334 | 5,071 |
| Hindsight over AB continuations | 18,259 | 5,052 |

The 494-point opening benefit fell to 59 points after eight jobs when following the repaired shared chart. Even that smaller saving exceeded final-only repair by 57 points. Race was stronger on the small paired multiallelic supplement. The spectral forecast improved on linear ranking in both cohorts but lost to the simple race in each.


All active one-pass eight-job scores were available at the 256M publication cut. Base native work was 3.784B for ordinary continuation, 3.848B for final-only repair, 3.945B for follow and 4.418B for race. Following won/tied/lost 27/21/15 against ordinary with a [paired score interval](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/grade/paired.tsv) of [−124, 5]. Its 26/21/16 comparison with final-only repair gave [−122, 6]. Ordinary and final-only retained 61 verified base floors totaling 13,008. The early arms retained 60 totaling 12,894. On the 60 matched owners their floor sum increased by three. All 15 multiallelic challenges retained proofs with a three-point increase from 3,775. This tradeoff favors evaluating the timing of proof retries separately.

### Temporal interpretation

The [credit table](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/temporal/credit.tsv) isolates movement along each active path. In all 63 base cases, the first six A cursor file digests and prices in ABAA matched six A-only jobs. The analogous B sequence in ABBB matched the B-only control on all 63. After AB the old position introduced 2,888 physical edges. Of those, 2,761 remained absent after eight A-only jobs. Removing endpoint labels left 846 distinct extra partition arcs summed across founders.

For 13 founders the cheaper local position after AB was the worse choice for turn three even with an optimal final move. Five tied at job six but had a strict two-turn preference. Relative to hindsight over the four continuations, the [race regret](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/temporal/totals.tsv) of 49 comprised 33 from turn three and 16 from turn four. Spectral regret was 64, split 31 and 33. At equal information the fixed ABAA schedule scored 18,318. The next comparison should update a two-turn forecast after seeing the third turn, while preserving both available trajectories.

On 182 [unequal final pairs](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/temporal/metrics.tsv), direct, spectral, residual and shuffled forecasts got 45.6%, 52.2%, 56.0% and 47.3% of orderings right. Every model's within-founder absolute error exceeded the constant-centered forecast. Spectral had eight wins and eleven losses against direct, with a six-point aggregate saving and interval [−35, 18]. Its one-pass estimate cost 4.596B, rising to 7.205B if the four-job probe is paid twice. Charging repeated acquisition puts its 256M score at 18,342. These data support using the race and following the repaired chart as controls in further trials.

## Accounting and reproduction

All 941 primary native sessions and 34 exploratory timing sessions passed independent replay. The [results directory](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights) retains the profiles, source and witness files, independent replay reports, forecasts and full native histories. Every session has 3M proof work, at most 59M to verify one receipt and 60M total verification. Earlier successful lower-bound owners remain eligible regardless of later retries, conditional on exact observation and reference hashes. Publication controls carry their unchanged histories into the endpoint call. An unavailable floor contributes zero to displayed sums and is excluded from paired proof comparisons.

The [active gate](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/rights/entry/paid.tsv) includes all strict proposals from the primary beam, with no suffix selection. The two inactive cases remain in the full opening and ordinary-path tables. Active comparisons are paired by founder. The 5,000 bootstrap replicates use seed 7719460 and sample whole founders within each cohort. They quantify marginal uncertainty for a tested policy pair. Several policies share the same founders and outcomes.

Run these commands from `docs/atg` with the archived numerical environment and sibling results. They check saved calls and reexecute the deterministic grades. The paid runs already executed the installed native replayer against each ledger. The original acquisition froze models, ran the two-turn probes and froze final predictions before buying ordinary and remaining trajectories. The multiallelic and late base runs used two additional workers with the same schedule and call checks. The `cuts` and `windows` scripts run separately from the prospective grade.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../../../ogi-phylo-results/atg-repairs.F9LZ0XcE)
python -B repairs_rights_test.py
python -B repairs_rights.py "$R" --check
python -B repairs_rights_menu.py "$R" --check
python -B repairs_rights_predict.py "$R" --check
python -B repairs_rights_run.py "$R" probe --check
python -B repairs_rights_predict.py "$R" --predict --check
python -B repairs_rights_run.py "$R" ordinary --check
python -B repairs_rights_run.py "$R" remaining --check
python -B repairs_rights_menu.py "$R" --terminal --check
python -B repairs_rights_audit.py "$R" --check
python -B repairs_rights_audit.py "$R" --terminal --check
python -B repairs_rights_grade.py "$R" --check
python -B repairs_rights_temporal.py "$R" --check
python -B repairs_rights_cuts.py "$R" --check
python -B repairs_rights_windows.py "$R" --check
```
