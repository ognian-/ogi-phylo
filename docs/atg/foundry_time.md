# Temporal forecasts on a changing physical grammar

## Decisions and evidence

[Plan](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/plan.json) · [Frozen choices](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/decisions.tsv) · [Forecast seal](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/lock.json) · [Panel protocol](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/panel/plan.json)

For each of 64 new synthetic founders, the physical menu contains eight ordered pairs of donors. The initial grammar is just the original tree, with a ten-way root. Every offer names a real tree, and the forecast uses the shared chart after both trees have been admitted hypothetically. The registered forecast learned only from the [previous 125 randomly sampled pairs](active_temporal.md) on seed 7719319 with four crossed schedules. Those older starts already had four jobs and a wide proposal. All 20,480 action predictions and 2,560 decisions for seed 7719320 were sealed before the guided trajectories.

The selector maximizes predicted **signed gain at job eight over a no-donor continuation under the same schedule**. An action can improve when offered and still lose against ordinary search. Separate outputs estimate a strict win, survival of newly introduced clades, whether paths or paid search will run, whether any remaining improving NNI clade will appear, and native work. Probabilities are clipped to [0,1]. Ties use lexical parent ID. The panel dispatched direct and spectral under early5. The hybrid is the equal average of both response vectors before clipping and supplied a separate adaptive policy. Early5 uses paths first with a five-million allowance. The new panel restarts at jobs two and four and uses a common early5 tail. The training runs continued in one process. Changing that timing and starting much earlier both test transfer.

## A sheaf on physical alternatives

The [geometry](foundry_time.py) is a cellular sheaf on a graph. A common vertex represents the original chart. Each alternative extends it with a first-admission vertex and then a joint-admission vertex. A contact across two terminal vertices exists when they share newly introduced named clades or when their remaining improving clade sets intersect. Both edge types can occur on one pair. This is a set of feasible counterfactual histories up to the point of choosing. Future realized outcomes enter only as training responses.

The vertex stalk has six copies of a four-dimensional real space. Each triple uses three distinct representative site columns as in the [exact compensation study](active_temporal.md). For one triple use B for its cost, C for the full cost, b = min B, f = min C, r = min B at C = f, n = min B at C ≤ f+1, and q = min C at B = b. Each conditional minimum uses a common physical derivation for B and C. Internal labels distinguish physical slots while the score calculation reassigns states. The vertex signal relative to the starting triple price b₀ is

~~~text
x = (b − b₀, r − b, n − b, log(1 + q − f)).
~~~

Here x is a measured cochain. In general it is inconsistent across the edges. Each temporal edge compares both endpoint cochains through the same linear map

~~~text
R(x) = (x₁, x₁ + x₂, x₁ + x₃, x₄).
~~~

The two middle coordinates compare conditional prices at zero and one slack, including cases with unchanged unrestricted minima. A shared introduced clade restricts R to coordinates two and three. A common strict move restricts it to one and four. Each named restriction is scaled at both ends by the square root of the corresponding Jaccard similarity. Temporal edges have unit weight. These are affinity weights between named sets. They do not prove that the endpoints share an optimizing derivation.

For oriented edge uv the coboundary is the mapped value at v less the mapped value at u. The positive semidefinite Laplacian is its transpose times itself. We apply the spectral filters exp(−λ), 1−exp(−λ), and λ exp(−λ). On every terminal, the reader gets each channel's signed mean over the six blocks, its norm and the norm of the change from the first admission. This gives 36 measurements invariant to eigenvector sign and multiplicity. Reversing an edge alone cannot change that Laplacian. Temporal direction enters the identified endpoints, chronological differences and two separate forward models.

## Forward models and interpretation

[Named observations](foundry_time_data.py) use rooted leaf sets. Let N include clades introduced by either donor and absent from the source witness. The strict set S includes the newly formed clade of every improving rooted interchange on the cheapest of the starting tree and the two physical donors, in that tie order. At a multifurcation, swap one child of an internal branch with any sibling of that branch. The swap preserves degrees. The code counts forced-reference and forced-alternate votes with bit masks, charges the minority vote at each internal node and adds the reference edge. An independently priced chart can combine the donors into an even cheaper tree. S remains a pre-dispatch proxy in that case.

Each training sequence has an initial record and four published pairs of jobs. The eight coordinates are cumulative saving, sum and absolute sum of changes to the six witness triple prices, new clade count, fraction of N present, intersection with S as an indicator, and counts of paths and paid visits in this pair. At admission we use the whole chart price and named clades of the cheapest explicit tree. Each later observation uses the committed witness. The protection response is the final fraction of N present, defined as zero when N is empty. The reply target is occurrence of any member of S at any later publication.

* **Directed transfer** bins observations by cumulative gain of at least four, any retained introduced clade, and any paths visit in the latest pair. Fit a separate row-stochastic 8 by 8 transition at each of four steps with 0.25 pseudo-count per cell. Propagate the known initial state forward and keep all four probability vectors.
* **Dynamic mode decomposition** fits an affine map on the standardized successive observations. With input singular values s it retains up to six modes and weights each by s / (s² + 0.05 s₁²), with a numerical floor. Forecast four steps with the input clipped to five standard deviations. Retain the first, final and average predicted states.
* **Decoding** uses direct ridge on static physical prices, opportunities and stage summaries. Separate fits add each geometry. The normalized model uses degree-scaled positive, negative and zero incidence. The lifted model adds signed off-diagonal products. The registered spectral rule applies the latter to the residual of the static direct fit. Its placebo permutes residuals within each training founder. Weights give each founder equal regression mass. Each schedule has its own regressions and forward operators. No timing label from the fresh runs is used at dispatch.

## What transferred between previous trajectories?

The [historical study](foundry_time_history.py) reconstructed the 165 earlier selected pairs in [seed 7719318](memory_temporal.md). It then trained on those histories and predicted the independently sampled 7719319 panel. A second analysis held out founders of 7719319 by index modulo eight, excluding all their actions and schedules before refitting. Each analysis scores the same 125 pairs on 63 nonempty founders and four clocks. The remaining founder had no pair, so would contribute zero choice regret. The 7719318 training menu was selected by a union of prior policies. Both analyses are retrospective and reuse the same evaluation targets.

Each cell gives **regret at eight jobs / regret at 64M suffix work**, summed over the four clocks. Regret is the chosen cost above the best paid donor cost for that founder and clock. Smaller is better.

| Rule | Earlier panel → 7719319 | Eight-fold within 7719319 |
|---|---:|---:|
| Immediate price | 224 / 160 | 224 / 160 |
| Static direct | 143 / 93 | 263 / 183 |
| Direct with sheaf | 163 / 108 | 265 / 197 |
| Direct with forward transfer | 166 / 116 | 257 / 177 |
| Direct with DMD | 181 / 131 | 250 / 175 |
| Normalized | 191 / 142 | 249 / 163 |
| Full lift | 262 / 182 | 241 / 169 |
| Registered residual spectral | 202 / 155 | 247 / 183 |
| Shuffled residual | 202 / 147 | 263 / 197 |
| Hybrid | 195 / 136 | 237 / 178 |

[Earlier transfer](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/transfer-summary.tsv) · [Grouped holdout](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/warm-summary.tsv)

Static direct transferred well from the selected predecessor menu and poorly from other founders on the same panel. It had 67.7% and 47.6% agreement on strict within-founder comparisons respectively. That change in ordering matters more for selection than the change in signed gain RMSE from 5.05 to 5.16.

## Separating the signal from the projection

Two sensitivity studies leave all original decisions fixed. The [first](foundry_time_scaled.py) was [sealed separately](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/scaled-lock.json) before the paid forecasts were graded. The source of concern was visible from the inputs. The prior panel's immediate gains range from one to 15, with mean 6.39. The new menu ranges from zero to 150, with mean 81.25. For the selected early5 alternatives, 18 direct and 14 spectral estimates of final cost exceeded the cost already achievable at admission. Raw signed predictions remain frozen despite this calibration failure.

For the sensitivity study construct a canonical binary refinement of every offered tree and the incumbent. Keep the cheapest physically available cost or a cheaper constructed refinement with at most one strict NNI. Do this separately for the no-donor reference. Learn the residual difference after subtracting these two baseline forecasts, clip the residual at the 95th absolute training percentile, and enforce the admission upper bound on the predicted score. This is a forecast only. A hypothetical refinement is never injected into the paid grammar.

The [second study](foundry_time_factors.py) crosses six representations with seven decoders for early5. A useful simplification removes the variability of the 24 random pair probes. For standardized vectors x and y of width d, use

~~~text
K₂(x,y) = 24 ((x·y)² − (x⊙x)·(y⊙y)) / (d(d−1)).
~~~

Indeed each signed probe squares the signed sum and removes the diagonal. Independent signs cancel all distinct unordered pairs in expectation. The remaining terms are the inner product of all distinct pair features with the stated scale. This is the exact expected feature Gram. Fitting with it need not equal the expected fit over sketches. We add the same normalized incidence Gram, center with training weights, solve in sample space and keep the ridge divisor equal to incidence width plus 24. Dual memory scales with training sample count squared. No quadratic feature table is required.

On **early5 only**, with all three geometric inputs, the exact Gram yielded regret 26 / 17 in earlier transfer and 28 / 26 in grouped holdout. The fixed sketch gave 65 / 43 and 58 / 50. Direct on the same expanded inputs gave 39 / 34 and 52 / 47. The two comparisons share the same 27 founders with strictly different eight-job outcomes. This was an exploratory search over multiple combinations.

[All transfer combinations](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/factors-transfer-summary.tsv) · [All grouped holdouts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/factors-warm-summary.tsv)

## Matched evaluation on new founders

[Trace reader](foundry_time_trace.py) · [Charged checkpoints](foundry_time_held.py) · [Fixed-menu comparison](foundry_time_robust.py) · [Rolling predictions](foundry_time_roll.py)

Each founder had eight named proposals. Six fixed policies selected one each. Merging byte-identical ordered proposals leaves 242 paid alternatives. We use the path-first arm without a donor as the reference. All these branches run early5 through job eight. Adaptive branches have different interventions and are evaluated separately by the panel. Every fresh comparison at 64M charges the initial grammar, the donor admissions and the three restarts, including proof and verification work, through the last fully affordable published commit. The matched native budget excludes offline modelling. Historical comparisons use the original suffix accounting.

The full paid menu includes actions acquired precisely because the direct and spectral rules selected them. We therefore also grade each rule on the **199 distinct actions selected by four physical controls alone**. For a retrospective method we restrict its choices to the actual observations in the corresponding menu. Missing outcomes stay missing. Summary tables report how often the unrestricted nomination was actually paid. Only the original dispatches establish prospective policy outcomes. Pairwise agreement averages comparisons with unequal terminal scores within founder, then gives equal mass to each founder with any such comparison. The uncertainty intervals resample complete founders 5,000 times at seed 7719320, with no multiple-comparison adjustment.

The trace audit distinguishes an already available strict clade from an outside one. The latter is absent from the source and from **both** literal donors. We attribute its first appearance in any admitted offer to the producer named in that job. We count a later published witness containing it separately, and inspect the same clades in the matched no-donor continuation. A clade can appear without the exact proposed tree. These observations measure use and survival, leaving causal attribution to controlled interventions.

A further retrospective experiment asks how much the score ordering can change after the first two, four or six jobs. For each completed pair the available observations are score improvement, number of paths visits and number of paid visits. We use the current score as a persistence prediction. Alternatives estimate nonnegative remaining improvement by ridge on the latest pair, the full prefix, prefix path-graph heat diffusion, DMD, or the exact pair lift of combined features. Warm transfer trains on 7719318, fresh transfer on 7719319. The rolling reader sees the observed prefix of each compared branch. These comparisons assume that all candidate prefixes have already been paid. They assess the value of continuing one branch after those measurements.

### Held results

**The opening transfer failed to improve on the cheapest physical admission.** Compared with static direct, the registered spectral decisions saved −31 points after eight jobs (95% interval −131 to +72) and +487 at 64M (+76 to +1,013). Against the cheapest admission, both comparisons favored price. Spectral saved −91 after eight jobs (−158 to −31) and −115 under the cap (−196 to −44). Relative to path-first with no donor, spectral saved 12 / 768, direct 43 / 281 and price 103 / 883. The size of the work effect depends strongly on when a branch reaches a fully published checkpoint. On six founders initial verification already exceeded 64M. The independent budget reader initially rejected such inputs. It now follows the panel convention and keeps the original unoptimized score whenever no checkpoint fits. Every independently charged endpoint and terminal work total agrees with the panel.

In the table, coverage counts founders whose unrestricted choice was measured, including byte-identical aliases. Regrets use the available menu in each column. The 242- and 199-action menus have different hindsight optima. The final column is the founder-weighted signed-gain RMSE over all measured actions. For price it treats immediate savings as a forecast of the terminal advantage.

| Rule | Coverage / 64 | All paid regret, jobs / 64M | Fixed control menu regret, jobs / 64M | Gain RMSE |
|---|---:|---:|---:|---:|
| Immediate admission | 64 | 146 / 114 | 109 / 100 | 86.67 |
| Static direct | 64 | 206 / 716 | 189 / 679 | 19.58 |
| Direct with sheaf | 64 | 222 / 689 | 212 / 686 | 20.06 |
| Direct with forward transfer | 51 | 177 / 570 | 158 / 645 | 14.92 |
| Direct with DMD | 44 | 169 / 567 | 113 / 625 | 17.30 |
| Normalized | 15 | 227 / 475 | 100 / 474 | 8.24 |
| Full lift | 61 | 178 / 174 | 122 / 123 | 87.78 |
| Registered residual spectral | 64 | 237 / 229 | 141 / 289 | 84.78 |
| Shuffled residual | 58 | 235 / 209 | 166 / 403 | 79.21 |
| Hybrid | 63 | 236 / 236 | 152 / 417 | 51.22 |
| Constructed one-step quote | 64 | 149 / 126 | 112 / 112 | 11.11 |
| Scaled direct | 62 | 232 / 677 | 203 / 667 | 12.98 |
| Scaled residual spectral | 64 | 149 / 126 | 112 / 112 | 21.73 |
| Full exact pair Gram | 39 | 181 / 249 | 112 / 190 | 129.44 |
| Static exact pair Gram | 34 | 188 / 232 | 112 / 201 | 109.83 |

[All measured choices](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/fresh-summary.tsv) · [Control choices alone](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/anchors-summary.tsv) · [Paired uncertainty](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/contrasts.tsv) · [Decomposition grid](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/factors-fresh-summary.tsv)

The exact Gram's apparent advantage on earlier data disappeared. On the full measured menu it lost three points at eight jobs and 75 at equal work versus the full sketch. Its unrestricted choice was observed on only 39 founders. The scaled spectral model matched the constructed one-step outcome on every founder. Correcting a physically impossible cost improved calibration without demonstrating additional selection value. Combining DMD with the sketched lift produced the grid's lowest eight-job regret, 133. Its 64M regret was 204 and its advantage at eight jobs vanished on the four control choices. This is a lead for replication, subject to the 42-way search and incomplete coverage.

### Which possibilities were realized?

The [producer trace](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/events.tsv) covers 1,936 jobs on 242 distinct donor trajectories. Of 3,260 strict outside clade incidences, **305** first appeared in an admitted offer, all through paths. Of those, 277 entered at least one pair-end witness, 225 remained at eight jobs and 187 of the 277 were absent from the matched no-donor publications. Paths accounted for 13,640 points saved within these continuations, paid search for seven, and the remaining producers for zero. All branches reached paths. This fixed schedule provides no variation for learning a paths access decision. Among 3,946 clade incidences introduced by the two literal proposals, 2,182 were present at admission and 1,258 at the end. The corresponding no-donor witnesses contained 704 of them. These are counts across branches, including repeated use of the same founder.

The more promising use of temporal structure here was **forecasting after observing actual progress**. On the [rolling comparison](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/fresh-rolling-summary.tsv), picking the lowest current score after two, four or six jobs incurred final regret 112, 53 and 15. DMD gave 104, 46 and 9. The [paired savings intervals](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/fresh-rolling-pairs.tsv) against the current leader were −11 to +34, −1 to +18 and 0 to +16. At two jobs only seven founder outcomes differed. A direct last-pair regression gave 159, 46 and 9. This small result justifies a prospective test of a two-job screen with explicit charges for discarded branches. Keep the current leader, then choose which disagreeing alternative earns another pair using a forecast of residual gain conditional on actual path activity. Compare with price and a random second survivor. No unrestricted lower bound follows from these forecasts.

## Costs and checks

The [primary CPU accounting](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/time/cost.json) totals 18.21 single-thread process seconds. Historical training features took 9.81, new features 7.00, and fitting, serialization and input checks 1.39. The separate sensitivity fit took 6.46 CPU seconds. These measurements exclude building the menu itself, solver processes, external replay and validation. The exact-kernel grid is an exploratory decomposition study. The entire historical and forecast grid took 5.74 CPU seconds after its inputs were available. Timing on the shared machine varied with load.

Twelve tests check common sections, edge dimensions, basis and menu permutation invariance, a constant DMD, stochastic propagation, ignored held labels, four-state physical repricing via the independently priced source, binary swap agreement, constructed trace accounting, regret, exact pair features and the weighted dual solve. Reproduce in a checkout with the same sibling archives and one numerical thread. The lock binds absolute paths.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
U=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
python -B -m unittest discover -s docs/atg -p 'foundry_time_test.py'
python -B docs/atg/foundry_time_data.py "$U" --prior --check
python -B docs/atg/foundry_time_data.py "$U" --check
python -B docs/atg/foundry_time.py "$U" --check
for step in scaled history grade factors trace held robust roll
do
  python -B "docs/atg/foundry_time_${step}.py" "$U" --check
done
python -B docs/atg/foundry_time_roll.py "$U" --paid --check
~~~
