# Choosing a neutral parent for a specified producer schedule

[Registered design](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/plan.json) · [Frozen choices](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/lock.json) · [Native experiment](memory_panel.md) · [Previous panel](reach_temporal.md)

## Fresh acquisition and the prediction boundary

We changed the paths producer's position and spending cap independently. Early permits paths first. Late permits paths after five other jobs. The cap per path job is 1M or 5M native work units. Other producers can reset the schedule, so permission to run does not predict actual execution.

The [prefix](memory_temporal_prefix.py) uses seed 7719318 with a fixed hold and wide intervention on 64 synthetic founders. During setup the worker inherited the previous seed from an imported module. The duplicate check stopped generation before any acquisition. We archived that attempt in `temporal/duplicate`, set the seed inside the generating worker and resealed the same design. The [new roster](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/panel/fresh/actions/held/founders.json) is disjoint from all 2,048 previous founders.

The [menu](memory_temporal_menu.py) retains every equal-cost nearest-neighbor interchange (NNI) parent with an improving first action. For each such action it enumerates all improving NNI replies on the resulting child. It stops after the first improvement if no reply improves it. The quote is the cheapest terminal tree per parent, tied by canonical tree order. Every donor was independently repriced, materialized and read back.

* 478 tied parents gave 468 eligible proposals, 2,759 first actions and 15,426 strict replies. The 15,449 terminal paths reached 9,810 distinct trees within founder. Test-014 had two neutral parents and no eligible continuation. Ordinary search supplies its policy outcome.
* The [independent audit](memory_temporal_validate.py) rescored all neighbors without relying on the generating quartet screen. It reproduced every offer, first action, reply, clade mask and price. It also checked the complete named alignment and the physical parent and child by four-state Sankoff pricing.
* Registration preceded acquisition. The controls could run while fitting. The selectors saw no fresh continuation. The [launch](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/panel/choices-launch.json) pins 11,232 forecasts and 1,536 decisions before dispatch of the nominated branches. The 165 distinct pairs chosen by any primary model on any clock were paid on all four clocks.
* The menu cost 5.14 CPU seconds of enumeration and 102.67 of delivery across two workers, 58.37 elapsed. Projected features used 12.20 CPU seconds on discovery data and 8.37 on new data. The joint fit and lock cost another 1.08 CPU seconds. These costs are separate from native search and proof. This experiment materialized every pair to compare forecasts on identical inputs.

## What the selectors can see

On each eligible neutral parent the [feature builder](memory_temporal_profiles.py) records first split gains, mask ambiguity and changes of root support. For each first action it keeps the set of named reply splits on **that specific child**. It measures the overlaps between these sets, the frequency of individual replies, their aggregate gains and which are still strict one-step opportunities on the quoted terminal. It also counts and prices the terminal's own improving splits. Gains summed over alternative actions are descriptors. Their sum need not be jointly attainable.

We also estimate how the common grammar's response to a small site block changes with the two admissions. Take the 18 most frequent distinct biallelic site patterns in each alignment, breaking ties by first occurrence, and form six consecutive triples. Each is unweighted. For a triple, the root message has eight states. A child message minimizes over assignments at the child plus Hamming distance from the parent state. Sum messages across a production's children, then minimize over **whole** productions at that node. The fixed reference state contributes the final edge. Comparing the triple optimum with the sum of three singleton optima measures the price of sharing a derivation on these sites.

The registered version projects physical productions onto named descendant clades. It pools alternative production tuples with the same parent clade and recomputes after adding the neutral and strict trees in order. This can join production tuples that the original physical grammar keeps apart. It is an exploratory grammar relaxation and grants no admission or all-topology bound. A separate physical computation below measures this difference.

### Forecasting marginal gains

The [model](memory_temporal.py) uses 474 paid discovery pairs from [the previous standard schedule](../../../ogi-phylo-results/atg-reach.AOhb4FEy/panel/history.tsv) and 116 of those pairs from [the earlier timing intervention](../../../ogi-phylo-results/atg-reach.AOhb4FEy/spectral/clock/history.tsv). The intervention's one ordinary fallback supplies no label. Their settings were late at **500M** and early at **5M**. Timing and spending are confounded in training, and 1M lies outside both training caps. The fresh crossed comparisons measure whether this extrapolation works.

The schedule determines when a producer becomes eligible. Which producer actually runs also depends on the evolving optimization state. This forecast conditions on the available schedule at dispatch. The subsequent audit identifies the actual producer and records what it used.

Predict savings over each successive pair of jobs and total native work jointly. Give each observed founder within a training clock equal total weight. Include the timing flag, log of one plus the cap in millions and interactions of both with ten action features. The [common operator](memory_shared.py) supplies direct, degree-normalized, filtered second-order, residual and shuffled-residual scores. The last permutes training residuals within founder and clock. The price rule uses the same average future gain for every action.

Clip negative predicted increments and costs to zero. Pool predicted increments among equal-price proposals related by one permutation of equal-observation tips that preserves the incumbent and maps both donors. This gives 358 classes for scoring. Keep individual work predictions, since labels can change the cost. Take the lowest predicted eight-job score with lexical parent ties. The direct rule varied its choice across clocks on 16 founders, normalized on 16, spectral on 31, residual on 22 and shuffle on 22.

## Physical profiles and reuse

The [secondary plan](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/physical-plan.json) followed an admission audit during dispatch. We froze [additional forecasts](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/variant-lock.json) separately before the held score summary. These are exploratory. They cannot change the paid union.

The [overlay](memory_temporal_physical.py) reconstructs each physical internal node by its stored genome and unordered partition of named tips among child slots. It validates agreement of incoming genome paths, preserves named leaves and merges edges only at matching parent and child identities. The genome identifies the production. The scoring recurrence still minimizes over every internal state.

For each physical slot, pointwise minimum over its actual alternative children gives the message. Alongside the optimizer, count derivations by summing counts across alternatives and multiplying across slots. A donor invalidates changed physical parents and their ancestors. The previous chart supplies all other messages. This permits evaluation of many proposed admissions without publishing a full grammar for each.

Across 468 fresh proposals, 18,148 node evaluations sufficed on the two updates versus 135,157 from-scratch internal node visits, **13.4%**. The common bootstrap is excluded from both. This measures message recomputation, excluding edge indexing and copying. The Python simulation took 16.90 CPU seconds over fresh proposals and 17.36 over discovery.

| Response over the six blocks | Projected grammar | Physical overlay |
|---|---:|---:|
| Candidates with improvement on neutral admission | 54 | 86 |
| Candidates with improvement on strict admission | 324 | 438 |
| Total improvement on neutral admission | 61 | 103 |
| Total improvement on strict admission | 487 | 809 |
| Candidates changing at least one triple's sharing penalty | 145 | 237 |

The total changes differ between representations for 71 neutral and 323 strict admissions. A more permissive starting grammar can already realize combinations that a physical admission would unlock. Aggregate changes in these block objectives are neither verified savings on the whole alignment nor contributions to a global bound.

### What is measured after selection

The [native audit](memory_temporal_trace.py) operates on physical IDs, independently of the overlay. It compares all four starting grammar sources, then recomputes each block optimum by minimizing over a slot's actual children. A separate [counter](memory_temporal_counts.py) computes derivation multiplicities on the native graph. These are counts of choices, so two different labeled derivations can contribute separately even when they project to the same named topology.

The [grade](memory_temporal_grade.py) compares primary forecasts only on paid nominees. Each founder has equal weight. For absolute RMSE, average squared error within each founder first. For within-founder RMSE, remove each founder's mean prediction error and use founders with at least two measured options. Concordance compares unequal realized scores within founders, gives half credit to a tied prediction and averages founders with such pairs. All regret columns compare to the **best paid parent for that founder and clock**. They underestimate regret against all candidates when the paid union misses a better one. The ordinary fallback is included in totals and omitted from forecast errors.

The secondary [variants](memory_temporal_variants.py) compete within that same union. The physical variants substitute exact edge counts, changes of block costs, coherent gaps and log growth of derivation counts. Diagnostic direct ablations independently zero the block features, zero reply-derived features, or freeze the timing and cap inputs at a constant. These comparisons cannot establish which additional parents those rules would have discovered outside the paid set.

To measure which replies appeared, subtract named clades already in the admitted witness. Record the first appearance of each remaining split on an accepted proposal and separately test whether it persists in the witness after each job pair. A conditioned reply was legal after a first split present in the admitted witness. A reply-only split lies outside both the original improving first actions and the immediate improving actions on the admitted tree. These categories overlap. An exact match requires the entire accepted topology to equal an immediate improving NNI on the admission witness. A clade match alone does not establish that the producer followed its forecast path.

## Which projected replies appeared?

Across the 165 paid pairs, all [495 stage records](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/admissions.tsv) agreed with the physical overlay on every triple cost and the sum of singleton costs. Native counts matched on internal nodes, edges and [derivation multiplicity](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/counts.tsv) across 393 distinct source files. In contrast, the pooled clade projection differed on 1,876 of 2,970 stage-by-triple cells. This provides a concrete reason to preserve physical node identity before filtering or pooling incidence.

The [retention audit](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/responses.tsv) counts distinct named splits per branch. Each cell gives the number seen in accepted proposals, then the number on the final witness, across the same 165 nominations. Denominators in parentheses are eligible split occurrences. Columns overlap.

| Schedule | All replies (1,957) | Conditioned (932) | Immediately improving (570) | Reply only (995) |
|---|---:|---:|---:|---:|
| Early 1M | 306 / 280 | 205 / 189 | 196 / 184 | 101 / 86 |
| Early 5M | 380 / 334 | 255 / 228 | 227 / 197 | 133 / 116 |
| Late 1M | 266 / 264 | 216 / 214 | 241 / 239 | 51 / 51 |
| Late 5M | 280 / 277 | 225 / 222 | 250 / 247 | 56 / 56 |

At 5M, early paths retained twice as many reply-only splits as late paths. Late paths retained 50 more immediately improving splits. The distinction suggests keeping separate forecast channels for current improvements and more distant reachable splits. A path producer can introduce several changes in one accepted move. The counts measure overlap with forecast opportunities and give no unique credit assignment to individual splits.

The [producer records](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/producers.tsv) identify the source of the difference. On early 5M, paths introduced all 133 reply-only occurrences, with 10 of 709 accepted path proposals matching a one-step improving NNI on the initial witness. On late 5M, the paid producer introduced 35 of 56 reply-only occurrences and matched 133 of its 326 accepted proposals to immediate NNIs. The paths producer contributed the remaining 21 reply-only occurrences. These counts span 5,280 jobs on nominated branches.

## Measured regret

Each cell gives total regret after eight jobs, followed by regret at the last affordable checkpoint under a 64M suffix budget per founder. Lower is better. The [full scores](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/scores.tsv) include every job pair and the [loss table](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/losses.tsv) gives prediction errors. The last six rows are exploratory, ranked within a union that the primary rules selected.

| Rule | Early 1M | Early 5M | Late 1M | Late 5M |
|---|---:|---:|---:|---:|
| Price | 126 / 112 | 61 / 57 | 50 / 48 | 53 / 50 |
| Direct | 106 / 94 | 60 / 45 | 53 / 50 | 39 / 38 |
| Normalized | 136 / 117 | 71 / 44 | 68 / 62 | 68 / 67 |
| Spectral | 146 / 131 | 79 / 59 | 88 / 76 | 97 / 81 |
| Residual | 125 / 113 | 67 / 46 | 47 / 46 | 64 / 62 |
| Shuffle | 116 / 109 | 75 / 60 | 78 / 66 | 73 / 60 |
| Physical direct | 110 / 98 | 63 / 46 | 47 / 44 | 40 / 39 |
| Physical spectral | 115 / 95 | 83 / 62 | 38 / 33 | 37 / 35 |
| Physical residual | 125 / 113 | 62 / 45 | 50 / 45 | 47 / 45 |
| Direct without block features | 139 / 127 | 67 / 46 | 42 / 41 | 41 / 40 |
| Direct without reply features | 97 / 86 | 67 / 54 | 39 / 36 | 36 / 34 |
| Direct at constant clock input | 139 / 112 | 78 / 49 | 40 / 34 | 41 / 33 |

**The registered spectral model lost to direct on every clock.** It could improve the absolute forecast without improving the decision. On early 5M, for example, absolute terminal RMSE fell from 7.24 to 7.04, while within-founder concordance dropped from 0.58 to 0.47. The filtered policy lost 19 points after eight jobs.

**A different representation changed the late-clock result.** With physical inputs, spectral beat registered direct by 15 on late 1M and by two on late 5M. It still lost nine and 23 on the early clocks. On late 1M, 23 choices changed relative to direct, with eight wins, thirteen ties and two losses. At 64M this same choice gained 17. Spectral's late 1M concordance went from 0.51 to 0.75. Its regret also beat physical direct by nine on that clock. Removing the reply features from direct came within one point of physical spectral there and beat it by one at late 5M. These are small, multiply selected comparisons. No operator wins consistently.

The next test should freeze physical profiles before dispatch, hold the measured candidate union independent of the competing forecasts, and include direct without the reply summaries. Model the next producer's access to both immediate and more distant splits, and weight the corresponding score forecasts by its chance of actually running. A separate set of crossed training clocks would reduce the confounding between position and spending cap.

## Reproduction

Run at repository root with sibling archives and [native continuations](memory_panel.md) available. The first check reads the prefix records and receipts. The menu check regenerates 936 physical donor files in temporary storage and checks all frozen bytes. The two forecast checks recreate the independent locks.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
python -B -m unittest discover -s docs/atg -p 'memory_temporal_test.py'
python -B docs/atg/memory_temporal_prefix.py "$M" --check
python -B docs/atg/memory_temporal_menu.py "$M" --check
python -B docs/atg/memory_temporal_validate.py "$M"
python -B docs/atg/memory_temporal_profiles.py "$M" --check
python -B docs/atg/memory_temporal_profiles.py "$M" --fresh --check
python -B docs/atg/memory_temporal.py "$M" --check
python -B docs/atg/memory_temporal_physical.py "$M" --check
python -B docs/atg/memory_temporal_variants.py "$M" --check
python -B docs/atg/memory_temporal_trace.py "$M" --check
python -B docs/atg/memory_temporal_counts.py "$M" --check
python -B docs/atg/memory_temporal_physical.py "$M" --verify
python -B docs/atg/memory_temporal_grade.py "$M" --check
python -B docs/atg/memory_temporal_grade.py "$M" --trace --check
~~~
