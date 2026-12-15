# Does geometry predict which equally priced action will win?

**No new record.** This retrospective experiment uses two synthetic cohorts with existing two-job outcomes. It made no new tree or global proof. The data reveal a useful distinction between recognizing that two choices differ, ranking them correctly, and deciding whether to intervene.

[Study design](geometry_design.md) · [Executable pilot](geometry_forecast.py) · [All 78 rows](geometry_forecast.tsv) · [Original action protocol](survive_actions.md) · [Original fit](survive_predict.md)

## Where an extra signal could matter

I fit on the 140 earlier founders and evaluated on the other 60 from the survival study. Each has eleven physical proposals and a hold, followed by a common external arrival and two successive search jobs per branch. The two archives reuse case names. Each seed has its own decoder and input directory. The old outcomes have been examined in previous work, so even the disjoint 60 are development data for this question.

Of the 3,300 pairs of non-hold actions on the 60 founders, **2,305 tied on exact immediate price**. Only 79 of those pairs led to unequal terminal scores, on just 14 founders. Of 154 pairs tied at a strictly positive immediate gain, 51 differed at the terminal, on 12 founders. This is a rare-event comparison. The other ties remain in every full-menu decision.

* All 79 discordant pairs differed in the set of supported complete assignments. This alone has little specificity. Only four of **all 2,305** ties had identical sets.
* Pooling the child choices of different stored genomes under one named root concealed 19 of the 79 differences, including 13 of the 51 positive ties.
* For example, on seed 7719302, case `test-022`, both `1-split` and `1-graft` scored 478 immediately. Their physical charts admitted respectively 2 and 2 assignments under root A, 10 and 32 under root B. Their terminal scores were 378 and 389. The smaller chart won.

## What was measured

For each paid prefix and currently available package, enumerate reachable assignments separately at each exact parent key (root partition and stored genome), then take their union. In this generator each tuple specifies a whole tree. Compute 512 assignment cost vectors on original columns with the fixed reference and free internal states. Check every total against [the original scorer](frontier_trials.py) and every current unweighted gain against its measured action. The packed candidate and all sibling choices move together.

For a placement $x(D)$ and direction $g$, let $h(S,g)=\max_{D\in S} g^\top x(D)$. At stage $s$ use the same direction before and after the hypothetical addition of package $a$.

$$
R_{s,a,g}=h(S_s^{+a},g)-h(S_s,g).
$$

* **Slot** uses one root indicator and eight binary one-hot choices in the corresponding root's coordinates, with standard Gaussian directions. Multiplying the mean response by $\sqrt{2\pi}$ estimates the increment of normalized mean width. Its units are geometric.
* **Site** uses the negative vector of per-column costs. Each direction has independent exponential entries of mean one. Every column uses the same winning derivation. The all-ones direction exactly recovers immediate gain. Random positive directions test sensitivity to different column weights. These weights are hypothetical and unavailable as evidence of future donor probabilities.
* **Joint** concatenates the two separately centered, unit Frobenius norm response matrices at each stage, leaving zero matrices zero. It retains both sets of unscaled marginal summaries. This adds normalized kernels and tests no explicit cross-products.

Each proposal known now is also priced against both preceding prefixes. This asks how the same addition would have behaved there. Those are reconstructed historical prices at today's decision time. They cannot be used for a prediction made at the earlier time.

Center each row over directions and form $K=XX^\top/\mathrm{tr}(XX^\top)$, defining the zero case as zero. Use both raw $K$ and $F=K(K+0.1I)^{-1}$ via an eigendecomposition. The local features are diagonal, row sum and response to the vector of immediate gains. Stack three stages into 33 rows to read out the two current-to-past blocks. Use the same-offer entry and the sum over that lag's offers. These are symmetric covariance operators with ordered readouts. Directed flow and a sheaf require additional experiments.

Every extension uses [the original win/loss/tie and size models](survive_predict.py) with fixed regularization. A forecast exceeding half a point triggers the best predicted action. Otherwise hold. The direct baseline already includes current and historical prices, availability and physical donor facts. The following nested comparisons distinguish information in the views from the effect of decomposing them.

| Row suffix | Additional information over direct |
|---|---|
| moments | Mean, standard deviation, fraction positive at the current stage |
| cov | Moments and current raw operator |
| spectral | Cov and current filtered operator |
| lag_moments | Moments at all stages |
| lag_cov | Lag moments and raw current and lag operators |
| history | Lag covariance and current filtered operator |
| transport | History and filtered lag operators |
| unaligned | As transport, with past directions independently permuted per view and stage, preserving each within-stage kernel |

## Retrospective results

At 256 directions per view and seed 271828, a correct forecast on a discordant pair earns one hit and a forecast tie half. The founder average first divides by the number of discordant pairs **within each** of the 14 affected founders. Savings are terminal changes relative to holding summed across **all 60**. The last column preserves every direct hold and allows reselection only within the exact immediate price chosen by direct.

| Forecast | Hits / 79 | Founder average | Saved | Saved with tie breaking only |
|---|---:|---:|---:|---:|
| Immediate only | 39.5 | 50.0% | 95 | 103 |
| Direct | 31 | 35.2% | 115 | 115 |
| Slot transport | 40 | 44.5% | 71 | 111 |
| Site moments | 33 | 33.5% | 49 | 117 |
| Site spectral | 36 | 29.0% | 47 | 86 |
| Site lag covariance | 38 | 34.5% | 78 | 86 |
| Site history | 41 | 43.4% | 80 | 86 |
| Site transport | 43 | 52.2% | 78 | 86 |
| Site unaligned | 37 | 37.6% | 68 | 91 |
| Joint transport | 48 | 55.1% | 68 | 86 |
| Joint unaligned | 44 | 37.8% | 85 | 86 |

**The strongest control for interpreting the 43 hits is 39.5.** Any predictor that ties all equal-price pairs earns 39.5. The direct predictor orders these particular pairs poorly while making useful decisions elsewhere. The site transport model's 78 savings are 37 below direct, with a descriptive paired interval of −132 to +40 for the difference. Its loss Brier score of 0.228 on 149 improving offers lies between direct's 0.234 and immediate-only's 0.222. The perfect retrospective selector restricted to direct's holds and price classes would save 139. That leaves only 24 points recoverable by such tie breaking.

The joint transport result weakened to 46 and 36 hits under a second random seed and a 1,024-direction run. Site transport gave 42 and 45, versus 42 and 48 with broken alignment. The site operator therefore has **no established advantage from temporal alignment**. The direction sets are redrawn, so increasing their count also changes the sampled directions. All intervals in the TSV are paired percentile summaries from 4,000 whole-founder draws versus direct. They are unadjusted for selecting among models. Monte Carlo repetitions are measurements of sensitivity on the same founders.

The single largest full-menu saving among the 78 rows was **131**, from plain site lag moments at 1,024 directions. Its difference against direct was +16 with a paired interval of −82 to +103. The same setup saved 89 and 86 at 256 directions. This makes the unfiltered response history an essential control.

The next useful observation is the response to a *specific possible exterior or sibling arrival*. The present probe changes column weights or rewards slot identities. A change of physical availability can occur without either perturbation. Measure which mechanism predicts the next grammar before testing terminal value again.

## Reproduce

From the checkout use Python with NumPy and SciPy. The archived runs used here are [earlier](../../../ogi-phylo-results/atg-realize.tKbsBRi2/actions/) and [later](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions/). The script reads menus and literal files from each sibling `physical/` directory and the scored action tables. It does not rerun native search. The JSON default includes the alias census. Pass `--tsv` for the table, retaining the header once.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/geometry_forecast.py ../ogi-phylo-results
python3 -B docs/atg/geometry_forecast.py ../ogi-phylo-results --tsv
python3 -B docs/atg/geometry_forecast.py ../ogi-phylo-results --tsv --seed 42
python3 -B docs/atg/geometry_forecast.py ../ogi-phylo-results --tsv --draws 1024
~~~
