# Complementary constraints and early grammar decisions

17 December 2026 · [Verified intervals](foundry_intervals.tsv) · [Study archive](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/README.md) · [Native options](../../README.public.md)

**D10 advances from 621 to 622. D7 now has a second route to its optimum of 4,247.** The ten verified tree records are unchanged. Six intervals remain closed. The clearest optimization result is that two donors can provide a useful combination of productions even when each alone does nothing. That suggests a specific target for temporal forecasting. Predict when the *combination* will become useful and whether it can be published within the remaining budget.

## Global evidence

The [register](foundry_ledger.py) starts at [the preceding release](active_intervals.tsv). The installed verifier replayed all 107 prior receipts and 16 nominations. The [first 107 results](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/complete/grade/previous.tsv) match the old file byte for byte. The [new register](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/complete/grade/intervals.tsv) retains the original tree and lower-bound witnesses on ties. The entire replay was repeated. All scores include the fixed reference edge, with free internal states and observed UA cost zero.

| Dataset | Verified tree | Prior global lower | Current global lower | Gap |
|---|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 11,015 | 855 |
| d2 | 493 | 493 | 493 | 0 |
| d3 | 9,364 | 7,938 | 7,938 | 1,426 |
| d4 | 14,229 | 11,044 | 11,044 | 3,185 |
| d5 | 392 | 392 | 392 | 0 |
| d6 | 853 | 853 | 853 | 0 |
| d7 | 4,247 | 4,247 | 4,247 | 0 |
| d8 | 2,217 | 2,217 | 2,217 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 |
| d10 | 629 | 621 | **622** | **7** |

[Download d10 proof](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/larch3-d10-622.tar.gz) · [Download standalone d7 optimum](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/larch3-d7-4247.tar.gz) · [Additional replay records](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/kits/receipts.tsv)

The [kit builder](foundry_kits.py) separately verifies the later joint d10 proof and both d7 parity routes. The original d7 discovery source costs 4,291. For the kit we matched the observation and reference hashes, transferred the topology-independent evidence to the historical tree, and verified the entire new receipt, including attainment, at 4,247. These confirmations are ties and leave the register unchanged. Each compressed kit contains the data, receipt, script, checksums and instructions. The d10 kit also passed with an earlier release. The new d7 proof needs the binary threshold verifier introduced in `ed43753`.

## A · What makes a constraint bundle useful?

[Minimax program, rational witnesses and cardinality](foundry_face.md) · [Spectral, contact and direct selectors](foundry_signal.md)

A historical assignment is only one possible optimum. The signed minimax dual searches for a combination of rows that excludes **every** point on the old optimal face. On a d7 prefix of 1,115 active inequalities, exactly three additions from the 20,089 dormant rows are necessary and sufficient under this payment convention. An exact pair of primal and dual witnesses gives normalized margin 1/4. The hard refit charged 4,246.0034659741 and verified 4,247. This is a minimum within that catalog. It does not characterize the shortest possible proof.

The best inexpensive forecast projected each dormant normal onto directions still free under paid constraints. A 24-row list recovered 35 of 55 target rows across four held banks and the complete support on 32 of 40 frames. Restricting the signed game to that list improved 39 frames and captured 94.88% of the full margin on average. All eight methods missed all seven target rows with negligible or negative initial deficit, including the hard first d7 game. Repricing after each of four batches recovered 4,247 with both contact and learned direct ranking. Retain the full-face test when a shortlist stalls. Full minimax fits were frequently more expensive than simply solving the complete hard LP.

## B · Discovery, retention and proof

[Native network and equivalent-site tests](foundry_native.md) · [Crossed d7 banks and parity](foundry_growth.md) · [Native d10 branches and cross-dataset DP](foundry_regrowth.md) · [D10 growth and exact charges](foundry_parity.md)

* **D10.** Fragment regrowth continued across prefixes with no immediate payoff. Three v5 receipts independently replayed to 622. The smallest kit charges 621.0270445044. Pooling native discoveries with offline rows, repricing network connectivity and adding parity cuts produced the strongest exact charge, 621.7262259583. The native direct, fragment and insertion/deletion runs alone each verified 620. Discovery of 622 used offline optimization. The last combined relaxation still admits an integer vector of cost 623 across 251,741 inequalities. A wider 622 probe timed out. A feasible vector in this relaxation need not describe a tree.
* **D7.** Crossed compact masks reversed the ordering of two generators. From older cold banks that excluded the winning rows, the targeted study recovered a five-site inequality needed to eliminate a particular 4,246 assignment. Filtering out proposals explained by individual focal characters would have isolated that row immediately on each of three assignments. Network strengthening alone stopped at 4,245. The same pair method plus a new triple search found no violation on any of eight saved d10 assignments.
* **Why the last point is valid.** The checked packing on d7 charged 4,245.9999996499. Without residual pricing it verifies 4,246. The full residue DP exhausted its local cap. A fresh binary elimination proved that the cheap variable columns, including slacks, cannot span the right-hand side. Every integral solution must therefore spend at least 0.0000075873 more, enough for 4,247. The [independent row witness](foundry_growth_parity.py) checks this by integer dot products. Increasing either bonus while leaving the rounded score unchanged caused rejection. The historical Python checker expects an exact trellis optimum, so the two new threshold receipts use this separate arithmetic check.

## C · Early founder interventions

[Physical contexts, label agreement and compensation](foundry_policy.md) · [Main prospective experiment](foundry_panel.md) · [Delay and singleton controls](foundry_delay.md)

The panel began at the 64 original, unoptimized synthetic founders, before any producer jobs or wide construction. Its 2,433 native continuation calls received independent replay. All arms started at 28,151 summed over founders. Smaller scores are better. The work comparison takes the last affordable verified checkpoint per founder, charging all native acquisition, proof and verifier costs. The panel report adds planning and external validation sensitivity tests.

| Opening | Four jobs | Eight jobs | 64M native work | Lower gain on 60 initially covered founders |
|---|---:|---:|---:|---:|
| Ordinary | 22,244 | 20,102 | 22,829 | 13 |
| Path-first | 19,996 | 19,869 | 21,826 | 15 |
| Cheapest pair | 19,894 | 19,766 | 20,943 | 16 |
| Compensation | **19,884** | **19,755** | 21,032 | 15 |
| Minimax context regret | 19,896 | 19,768 | **20,942** | 16 |
| Direct forecast | 19,996 | 19,826 | 21,545 | 13 |
| Spectral forecast | 20,024 | 19,857 | 21,058 | 19 |
| Adaptive donor controller | 20,286 | 19,894 | 21,172 | **21** |

Path-first led ordinary by 2,248 after four jobs. The lead shrank to 233 [157, 310] after a common continuation, including 11 reversals to losses. Forcing equal numbers of paths and pure jobs on 16 founders left an estimated order effect of 32 [−18, 83]. Compensation's eight-job lead over the cheapest pair was 11 [−3, 29]. The adaptive controller improved 17 of 60 owned synthetic floors but trailed on tree score. There were four initially uncovered founders and 127 restarts without a verified proof.

**The most informative intervention controlled the two physical labels.** Coordinating stored genomes on a common scaffold let the grammar realize 256 combinations of triplet orientations plus the starting tree. Reoptimizing ancestral states remained unrestricted. With identical donor topologies, coordinated labels improved admission on 62 of 64 founders. On 16 held continuations, the four-job sum fell from 5,254 to 5,228. Retained proof fell by one on 15 covered founders. A later exploratory minimum-debt construction reached 5,220 and a topology oracle 5,211. The smallest required set of shared labels is a practical target for a native producer.

The donor controller never delayed admission, so a separate experiment moved the same compensation pair to just before job three on all 64 founders. Delay trailed immediate admission by 88 after eight jobs and by 763 at 64M. Only three late pairs improved the incumbent. On two of them, restoring the checkpoint and testing each donor separately produced no change even after continuation. The combined donors improved the chart by one and two, growing into **nine and eight** points at the finish. These six ablations were selected after observing gains. They establish the interaction in those cases and leave its frequency on new founders open.

## D · What the evolving geometry predicts

[Sheaf, directed transfer, dynamic mode decomposition and higher-order kernels](foundry_time.md)

The shared index is a complete physical derivation. The forecasting graph connects the source, single and joint admissions, and alternatives with common introduced or remaining improving clades. Its stalks carry conditional three-site and whole-alignment prices. Directed transitions and dynamic mode decomposition (DMD) add a time axis. Forecasts trained on earlier, already optimized founders were frozen before the guided trajectories.

Spectral saved 487 [76, 1,013] over direct at 64M but lost 31 at eight jobs. Only eight of the 487 points came from founders that could fund the same positive number of jobs. The cheapest pair beat spectral at both horizons. The exact higher-order kernel's earlier transfer advantage disappeared. The sharper result concerns *when* to measure. After observing two, four or six jobs across paid alternatives, DMD reduced final selection regret from 112, 53 and 15 for the current leader to 104, 46 and 9. These small exploratory savings assume all prefixes were funded. The two-job interval includes zero.

## E · A live adaptive schedule

[Native rule, all d1–d10 results and cross-fitted dispatch](foundry_schedule.md)

A second study isolates producer order and allowance on one live grammar, without donors or a restart at job two. It covers the ten named sources and the same 64 synthetic founders in 592 additional native calls. On the synthetic set, adaptive paths trailed early 5M paths by 454 after four jobs and led by 25 [−34, 82] at eight. Early 1M paths had the best average savings over stopping budgets through 64M, winning 57 times with seven ties against early 5M. On d1–d10, early 5M saved 411 at eight jobs versus 397 for adaptive. The native schedule and new proof searches are opt-in. The fitted donor and minimax selectors remain research drivers.

## Next experiments

1. **Screen for complementarity.** Cache the exact joint price of a bundle on a founder. On a later grammar that preserves those choices the earlier witness is still attainable. Test promising pairs alongside a small sample of apparently exhausted pairs. Look for new recombinations. On the proof side prioritize interactions left unexplained by all singleton checks. Compare with full hard LP support and the signed game at the next integer threshold.
2. **Buy forecasts at the point of disagreement.** Keep the current leader and one challenger after two jobs. Compare DMD, immediate price and random continuation, charging every discarded prefix. Predict time to *verified* publication and later gain separately. Carry proof owners independently of the chosen tree.
3. **Target d10 connectivity.** Use the last 623 assignment to prioritize low-slack supports whose admissible connector sets cannot connect the observed components. Refit and check the remaining 622 question explicitly. The absence of singleton, pair and triple occupancy violations makes a larger unpriced tuple sweep a lower priority.

## Recheck

The final build passed [107 public tests](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/second-public.log) and [95 development certification tests](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/second-dev.log). The [46 new Python tests](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/foundry-tests.log) and 102 prior tests passed. The [separate DP checks](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/cross/test.log) compare 150 polytomies and 750 subset optima against enumeration. Work is the primary resource measurement. CPU and elapsed times varied with contention and frequency throttling. Matched-work scores are retrospective cuts at completed checkpoints. Bootstrap intervals are paired by founder without corrections for multiple comparisons.

Use the adjacent archives and original numerical environment for full rechecks. Standalone kits only need Larch3 and the supplied inputs.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
U=$A/atg-foundry.uqqJNBeF
F=$U/release
L=$F/latest/bin/larch3
M=$A/atg-memory.Vqv2L2c4
sha256sum --quiet -c "$F/CODE.sha256"
(cd "$U" && sha256sum --quiet -c release/BINARIES.sha256)
(cd "$F" && sha256sum --quiet -c KIT.sha256)
for k in d7-4247 d10-622; do
  (cd "$F/kits/$k" && sha256sum --quiet -c SHA256SUMS && "$L" --script-mode submission --script verify.l3)
done
python -B docs/atg/foundry_ledger.py "$A" "$L" "$F/complete" --jobs 3 --check
python -B docs/atg/foundry_kits.py "$U" "$L" "$F/kits" --check
python -B docs/atg/memory_optima.py "$M" "$L" "$M/release/optima" --check
for suite in foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${suite}*test*.py"
done
~~~
