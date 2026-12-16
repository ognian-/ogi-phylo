# Which interventions should Larch3 run, and which proof rows should it pay for?

**The most useful forecast on the fresh two-root menus included the next four search steps.** The selected branch matched the best available final score on 111 of 120 founders. Under a fixed work budget, skipping actions with identical responses to possible future donors beat taking the full list in price order. Grouping by today's topology performed just as well at the primary budget. On 96 additional founders, preserving the shared future donor when choosing up to two actions saved 25 points over treating their outcomes as independent.

**The new native C3/G4 search closes the five remaining gaps to known optima on the archived synthetic shape panel.** No historical d1–d10 interval changed. The small panel admits an exact reduction that does not apply to the larger biological alignments. Keep both new search directions optional.

## Preserve one scenario through the whole decision

The common index has two roles in this study. During forecasting, a possible physical donor is shared across the interventions being compared. Within each action and arrival, the grammar must choose a single legal topology for all sites. After several refinement steps, compare the actions **within** the scenario, then average. For proof, the common index is a rooted tree on a selected set of named observations. Sum across the paid sites before minimizing over this tree. Forecasting uses an assumed probability law. Proof must hold for every feasible tree.

### Buying a sequence of trials

The [prospective scheduler](response_schedule.md) used 120 founders disjoint from the previous 1,224. Each policy had 120 million units per founder, charging native work plus prediction and external verification CPU at a fixed conversion. Queues and forecasts were locked first. Only remaining work could change the decision to launch the next branch. The other actions were run afterward to measure the best available score. No policy received that information. The producer was a pinned earlier Larch3 build to keep the interventions comparable with prior trials. All forecasts and scheduling are research code in Python.

| Order or grouping rule | Trials | Verified score total ↓ | Excess over full menu | Charged billions | CPU seconds |
|---|---:|---:|---:|---:|---:|
| Full menu in price order until the cap | 391 | 39,982 | 82 | 7.478 | 674.36 |
| Current topology | 277 | **39,933** | 33 | **5.439** | **486.26** |
| Ten sampled donors | 303 | 39,934 | 34 | 5.942 | 530.40 |
| Fifty donors | 329 | 39,934 | 34 | 6.473 | 576.32 |

The primary contrast saved 48 points for fifty responses against the full queue, with a paired 95% interval of [14, 92]. The more detailed grouping missed eleven menu minima. The cheaper current topology missed seven. On founder 087 the additional distinction was worth 14 points. Five other founders collectively gave those points back and one more. At the separate 64 million native-plus-forecast budget, which excludes external replay, ten and fifty probes both attained all 120 minima in 412 and 484 calls respectively. The full queue missed three despite 896 calls. This changes the scheduling recommendation with the available budget.

The [independent audit](response_audit.md) found 4,061 pairs with identical fifty-donor responses. Every pair agreed in realized scores and differed in native work. In 282 pairs only one branch supplied a replayable lower bound. Giving the queue position to the historically cheaper member reduced the number of founders with no lower proof from 16 to 10 at the same score. Adding a reserve reduced it to nine. A queue can share an estimate. A new branch still needs its own admissibility and proof checks.

### Choosing a single intervention

The [temporal study](response_intervene.md) used 420 earlier complete menus for training and froze 54 policies before native outcomes. It separated the decision to act from the decision between equal-price submissions. The primary partner gate saved three points over the direct gate with paired 97.5% interval [−78, 78]. Spectral filtering of the partner histories saved three points from one win with interval [0, 12]. The matched shuffle scored seven points better than the spectral arm. There is no reliable extra benefit from filtering here.

The stronger secondary policy simulated one possible donor across all actions, then previewed the refinement producer. It submitted on 79 founders and held on 41. At action time it paid 109 points more than greedy. After four jobs it saved **232 points** against greedy and 264 against the unrestricted direct regression. One can see how this reversal develops by locking the eventual selection to a forecast at each horizon.

| Forecast horizon | Arrival | One job | Two jobs | Three jobs | Four jobs |
|---|---:|---:|---:|---:|---:|
| Excess final score over the 39,900 menu minimum | 301 | 180 | 141 | 58 | **43** |
| Founders matching the best branch | 73 | 88 | 95 | 107 | **111** |

All 7,200 stage prices matched the native outcomes **conditional on the realized donor**. The forecast used to choose an intervention never saw that donor. It integrated the stated discrete law. The [packed calculation](response_intervene_bits.py) reproduced all 360,000 stored scenario-stage prices. It evaluated just 1,090 distinct initial topologies on the 120 founders. Repeated state calculation fell from 7.71 to 1.92 CPU seconds, with a further 26.97 seconds for prefix capture and donor processing. This is a fixed-depth score comparison. The preview assumes a biallelic family with one unresolved star and a particular refinement producer. See the [spectral sampling experiment](response_intervene_probe.md) for a separate attempt to reduce the number of expensive forecasts.

On [four Startmat paths](response_history.md), averaging the response to a small discount at one common root reached all 325 attainable hits in one test and all 41 in a second. Only one transition in the second comparison provided useful opportunities. These are exploratory conditional chart gains. Their supports overlap and cannot be summed into a claim of a better tree.

### When is a second action worth buying?

A [separate locked comparison](response_portfolio.md) tested 96 more founders. We kept each action's forecast distribution fixed and changed only how the two actions were paired. Averaging the better score **within each common arrival** selected 156 trials and scored 31,539. Assuming independent arrivals selected 165 and scored 31,564. The 25-point saving [3, 58] came from four founders, with no losses. One founder supplied 13 points. Only the 309 distinct requested branches ran, so no complete menu minimum is available. The final replay passed every cap and reproduced all witness hashes and endpoints from the first, over-budget run.

A separate [retrospective allocation](response_schedule.md#exploratory-allocation-by-shared-future) prioritized expected improvement per unit of estimated work on the original 120 founders. It reached all 120 minima in 226 calls. This policy still needs a prospective test. Three other retrospective queues exceeded the joint allowance on at least one founder.

### Transfer to another arrival law and another producer

The [two transfer tests](response_schedule.md#transfer-checks) reused the first 32 founders. Changing two exposed slots to three gave the same score of 10,427 for the fifty-response and full queues in 87 and 111 calls. Giving the producer twice as many jobs, including paid moves, gave the same 10,168 in 80 and 98 calls. Current-topology grouping did slightly better on both panels. The first three-slot dispatch exceeded its replay limits. A complete repeat with the original lock passed and reproduced all 285 overlapping witnesses.

The frozen single-action forecast matched 30 of 32 menu minima with the altered donor. With the longer producer it saved 39 points over greedy [−5, 92]. All 384 forecasts conditional on the actual arrival matched the first four jobs on this producer. Only one score survived unchanged through job eight. This localizes an important limit on transfer to the remaining search steps.

## Native joint proof

[Usage](../../README.public.md#extend-a-verified-certificate) · [Validity and implementation](response_shapes.md) · [Synthetic experiments](response_proof.md) · [Biological alignments](response_records.md) · [Per-call comparison](response_records.tsv)

The new `joint --widen-shapes` command starts with an ordinary structural proof. Its `kind=q` rows certify weighted site excess on one common rooted topology of four to seven named tips with a fixed reference edge. Subtract the singleton floor of the **projected** observations, retaining the cost of alleles visible only on omitted tips. This gives a stronger valid row than taking a maximum with the full singleton floor in some cases. The native checker rebuilds each row, charges the original site capacities along with all other terms, verifies rounded cuts and the optional residue calculation, and checks the result before publication. Older verifiers need updating to read a q row. No forecast supplies arithmetic credit.

On the 133 eligible synthetic inputs with a structural receipt, C3 matched 64 known optima. Sampled shape pricing matched 112. Selecting representatives of all distinct informative profiles when they fit raised the count to 133. The other 67 had already been solved independently. Combined coverage reached **200 of 200**, up from 195. Of the 132 new publications in the eligible group, twelve included their own attaining upper witness. Equality to an externally enumerated optimum and a self-contained attainment claim are different checks.

The [strongest d1–d10 intervals](diverge_intervals.tsv) were independently rechecked and remained byte-identical. Only d5 and d9 are certified minima. No fresh d-series upper-tree search was run. Eleven paired trials charged 72.900 billion units to C3 and 98.055 billion to the joint search. The joint search admitted 38,470 shape rows. None appeared in the six published recipes. The two searches tied on the eight open records. Starting with older partitions the joint search finished 11, 1 and 4 points behind C3 on d1, d3 and d4. Three short restarts improved those older C3 runs equally with and without shapes.

The [fixed-bank comparison](response_records.md#a-separator-that-accounts-for-multiple-optimal-price-vectors) explains one failure mode. All 3,224 new inequalities excluded the price vector used to discover them. Each enlarged LP still admitted an alternative rational price vector with the same rounded objective. This rules out an extra rounded point from LP optimization alone on those specific banks. It leaves open new joint inequalities and stronger integer residuals.

## Research priorities

1. **Forecast the future producer and the donor jointly.** Compare expected improvement per unit of work with the best pair under shared arrivals. Reuse the cost of each distinct selected topology. Include reserve calls when the first representative is unlikely to supply a proof. Test [skipping proof generation when replay is unaffordable](response_audit.md#the-transfer-run-that-exceeded-its-reservation). Recheck every admitted action and receipt.
2. **Measure transfer across different grammar families.** Vary the mutation alphabet, number of unresolved parents, arrival process and producer. Compare cheap current grouping, common-root perturbations, exact small simulations, direct sampling and spectral sampling before promoting a default.
3. **Price over alternative optimal solutions.** Collect several optimal price vectors and seek a mixture of rows that excludes their entire convex hull. Check whether any other old optimum survives, then run integer packing and ordinary replay. A single observed violation was a poor measure of global value here.

The [research archive](../../../ogi-phylo-results/atg-response.ipIBLdJA/README.md) contains the locks, raw executions, retained failed attempts, verification logs and build fingerprints. Each linked study gives its own reproduction procedure.

The [development certification tests](../../../ogi-phylo-results/atg-response.ipIBLdJA/final/private-tests.log) passed 69 of 69. All 80 public tests passed across the [main run](../../../ogi-phylo-results/atg-response.ipIBLdJA/final/public-tests.log) and the [four-core plateau rerun](../../../ogi-phylo-results/atg-response.ipIBLdJA/final/plateau.log). The [32 research tests](../../../ogi-phylo-results/atg-response.ipIBLdJA/final/unit.log) can be run with `python3 -B -m unittest discover -s docs/atg -p 'response*test.py'`.
