# Finding complementary constraints and forecasting the next grammar

*16 December 2026 · [Continuation plan](memory_results.md#recommended-continuation) · Native revision `be09d5c` · [CLI](../../README.public.md) · [Experimental archive](../../../ogi-phylo-results/atg-active.yHXtlBEJ/README.md)*

**The verified global lower bound on d10 rose from 610 to 621.** Its verified tree costs 629, leaving eight points open. The gain came from recovering earlier projections, pricing missing ancestral genotypes, changing the sites on paid projections and checking small connecting networks. Native and offline search each reached 620. Pooling their discoveries and repricing gave the extra point, with ordinary native v5 verification. The ten verified tree scores are unchanged and six optimality proofs still close their intervals. The controlled forecasting trials give no basis for changing the default optimizer or replacing direct violation checks.

[Download the d10 source and proof](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/larch3-d10-621.tar.gz) · [Native 620 reproduction kit](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/larch3-d10-native.tar.gz) · [Proof construction and counterexamples](active_parity.md) · [New register](active_intervals.tsv) · [Prior register](memory_intervals.tsv)

| Dataset | Verified tree | Prior global LB | New global LB | Gap |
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
| d10 | 629 | 610 | **621** | **8** |

The [register builder](active_ledger.py) reissued the [82 prior verifications](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/complete/grade/previous.tsv) byte for byte and verified [25 additional nominations](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/complete/grade/receipts.tsv). A [separate arithmetic audit](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/complete/grade/arithmetic.tsv) rechecked their hybrid charges, using the native replay for the weighted and structural premises. Each entry binds the named observations and reference, with internal states free and the original upper owner retained. All [six self-contained optima](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/optima.log) also replayed. The d10 receipt uses the exact rational charge 6,203,466,280,749 / 10,000,000,000. Its ceiling is 621. The [new](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/kit-621.log) and [previous](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/union-extend-621/verify.log) verifiers both accepted it with actual UA cost zero.

## Why the two searches helped each other

The offline search found a feasible integer assignment of cost 620 for all 124,116 inequalities in one snapshot. It then excluded that assignment with new contacts. Three subsequent checkpoints saved the **same replacement vector**, which survived all 145,703 inequalities of the last offline snapshot. It contains one positive auxiliary coordinate, representing a particular occurrence in a structural block. A feasible assignment limits what that finite system can prove. It supplies no tree.

We [checked both distinct assignments](active_native.md#the-joint-proof-depends-on-different-reachable-supports) against independently evolving native banks on exactly the same columns. The native **619** checkpoint excluded them by 1,369 and 1,661 rows. Its 19,153 connector projections improved 2,526 existing debits and supplied 9,140 previously absent supports. Adding those discoveries to the offline catalog and refitting led to **621**. A run can therefore be useful as a source of projections even when its own proof falls short of another run. This was an exploratory combination. No learned selector received credit for the record.

A [follow-up comparison](active_native.md#which-projections-supplied-the-extra-point) separated stronger prices from new supports. The 2,526 price increases alone left the numerical objective unchanged. Just the 1,631 new projections violated by the replacement assignment sufficed for a [second verified 621](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/replacement-621/verify.log), with positive prices on 16 of them. The full fit gained another 0.104 in fractional value and paid for 26 new projections violated by neither assignment. This gives a concrete test for discovery beyond direct recovery.

## What changes the proof

A site projection with *D* distinct terminal genotypes costs at least *D* − 1. If its graph of unit changes is disconnected, every realization also needs unobserved intermediate genotypes. Several components may share one such genotype. Counting these contacts and bounding distances between components can recover charge lost by counting terminals alone. Recompute the right sides of cuts based on these rows. Combine rows only under a common capacity assignment. On the record path, repricing established 614, changing paid supports reached 619, and broader exchanges with small-network exclusion reached 620.

The native path is opt-in. The [working set](../../src/topology_certify_retention.cpp) retains paid and zero-basic decisions and all primitive inputs of selected cuts. A hash binds it to the full reconstructed bank. Every surviving integer challenge gets exact checking against dormant rows. Optional numerical reactivation can add a second fit per batch. A [restricted packing](../../src/topology_certify_active.cpp) is lifted to full row identities and checked again. Contact and distance floors, plus [exchange probes](../../src/topology_certify_growth.cpp) on supports with zero distinct-word excess, enter the ordinary weighted projection verifier. The external search over network exclusions remains separate.

* **d10** · [Matched refits](active_native.md) verified 610 for every control. Reusing an index reduced work from 31.51 to 12.18 billion units. Creating that index separately cost another 20.56 billion. The full bank stays resident. A single native connector upgrade and refit reached 612 from those same 48,117 rows, without a new proposal. The [four-stage native continuation](active_chain.py) reached 618, 619 and finally 620 after the initial refit.
* **d7** · In the [recovery test](active_retention.md), putting back the one missing row restored 4,247 only with the right companions. An index learned before closure excluded the historical challenger but stayed at 4,246 even after 256 fractional restorations. The [cold generation study](active_growth.md) starts with 19,984 earlier rows and no winning row, price hints or historical integer point. It reached **4,245**. A single integer assignment at 4,246 satisfies all eleven generated banks, so this combined system still lacks information needed for 4,247. The study also exposed a reversal. Direct exchanges verified 4,236 against 4,235 with contact probes. Tight rational brackets on the complete unrounded objectives put the probe bank ahead, 4,237.282 versus 4,237.033. The probe disadvantage appeared after choosing which rows to keep.
* **d1** · A [joint separation experiment](active_counter.md) asked whether a single assignment could satisfy the dormant inequalities anywhere on the optimal face of the active relaxation. On three related trajectories, batches selected from the positive multipliers of this minimax problem gave numerical gains on **26 of 26** steps. The same number of highest-deficit rows on those snapshots gained on **zero of 26**. On one path, 18 rows recovered the value reached by adding 907 with repeated top-64 pricing. The face calculation costs an extra full-catalog LP per step. The verified integer bound stayed 11,015.

## What predicts future value

The common question on the two sides is which choices can simultaneously preserve the current objective. For a grammar, restrict the price of a block to shared derivations attaining the best full score. For a relaxation, price a set of inequalities on shared assignments attaining the active optimum. In both cases the restriction can reveal value hidden by a price at one realization. The assignment space of a certificate and the derivation space of a grammar are different. The correspondence guides experiments and conveys no proof credit.

**Certifier.** The [held exchange study](active_spectral.md) compared 13 policies on three streams each for d6 and d10, with 624 rounds and 78 verified terminal receipts. The direct predictor combined current deficits, signed adverse responses and later use. With six slots for exploring less-sampled incoming sites it beat spectral on all three d10 streams at equal probe counts. Its top six of 24 actions captured 92.6% of measured delayed singleton gains against 63.8% for spectral. The common background contained 48 other exchanges. This intervention measures conditional gain with that fixed background. At matched discovery CPU, a cheaper price-times-mass control led. The different rankings matter because evaluating the adversarial LP consumed most of the rich model's time. These d10 runs started at 606 and verified 607–608. They fall below the prior record. Thirteen empty menus consumed their full scans under the documented amendment.

**Grammar.** The [full compensation study](active_shared.md) solved all 30 original, merged and expanded languages on d1–d10. Every minimum matched its incumbent. On d4 just six of 55 newly cheaper pairs could attain the new price at the full optimum. Among full-score ties, another 84 pair prices improved with flat unrestricted minima. Conditioning on the full score therefore both removes misleading local gains and reveals new ones. The [physical dynamic program](active_temporal.md) matched the enumerated compensation and one-step slack channels across 870 stages. It combines matching Fitch boundaries and can still grow exponentially. Paths first surfaced 144 of 179 observed replies outside the initial strict neighborhoods and first moves.

**Prospective decisions.** The [fresh optimizer panel](active_panel.md) independently sampled 125 donor choices on 64 synthetic founders. Every sampled choice and every ordinary control got all four schedules, for 756 continuations and 6,048 jobs. With no donor and 5M path budgets, scheduling paths early won 62, tied twice and lost none against scheduling them late. It saved 874 more points at eight jobs and 713 more at matched 64M suffix work. The spectral contrasts with direct were +16, −13, −10 and zero at eight jobs. All four intervals include zero. Direct without reply summaries had the lowest total sampled-donor regret on both the eight-job and 64M budgets. Most of the exploratory admission gate's advantage came from declining a donor. The separate 40 historical runs and 20 longer path-first controls yielded no offers. A scheduling gain on the fresh panel therefore supplies no historical tree record.

## Recommended continuation

1. **Find a small set of complementary rows.** Preserve direct exact recovery. Train on the positive support of the signed minimax dual, including rows with no current deficit. Compare direct, contact, residual and spectral shortlists on held banks. Ask a full-face adversary whether the shortlist truly excludes every old optimum. Record support size, recovered objective, complete LP cost, future payment and native verified endpoints. Use full pricing as the fallback.
2. **Measure discovery and retention independently.** Cross the source of each batch with the rule retaining it. Price the identical saved catalog both compactly and fully. Reserve some exchange slots for direct substitutions to avoid saturating the batch with connector probes. Seek fresh 621 challengers in the combined d10 bank and target the pooled d7 challenger with a bounded native network search. Track distinct surviving assignments and checked certificates separately.
3. **Predict whether to spend a producer visit.** Use the exact conditional block prices to label score-preserving choices. Predict whether a named alternative is reached, preserved and used by a particular producer. Randomize access to the producer on new grammars. Compare no donor, direct without replies, learned abstention and the residual spectrum under matched work. Include fresh named alternatives beyond the already exhausted historical path menus.

## Reproduction

All [106 public tests](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/public.log) and [94 development certification tests](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/dev.log) passed. The [31 new Python tests](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/active-tests.log) exercise projection and cut arithmetic, compensation, clock semantics, exploration and the estimators. Another 71 tests passed across the three prior Python suites.

The individual studies give the candidate pools, frozen schedules, amendments and replay commands. The [archive](../../../ogi-phylo-results/atg-active.yHXtlBEJ/README.md) contains the builds, inputs, logs and receipts. To repeat the aggregate checks from the checkout, use the same sibling archives and Python environment.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
U=$A/atg-active.yHXtlBEJ
F=$U/release
L=$F/install/bin/larch3
M=$A/atg-memory.Vqv2L2c4
sha256sum --quiet -c "$F/CODE.sha256"
(cd "$U" && sha256sum --quiet -c release/BINARIES.sha256)
(cd "$F" && sha256sum --quiet -c KIT.sha256)
(cd "$F/d10-621" && sha256sum --quiet -c SHA256SUMS && "$L" --script-mode submission --script verify.l3)
python -B docs/atg/active_ledger.py "$A" "$L" "$F/complete" --jobs 2 --check
python -B docs/atg/memory_optima.py "$M" "$L" "$M/release/optima" --check
for suite in active memory violation reach; do
  python -B -m unittest discover -s docs/atg -p "${suite}*test.py"
done
~~~
