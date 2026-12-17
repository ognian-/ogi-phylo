# Sharing a grammar across search paths and a site budget across projections

**The verified global interval for d10 is now 627–629.** The previous strongest proof gave 625. Two proof methods reached 627. The tree at 629 still owns the upper endpoint. Six of ten historical problems remain solved. No historical tree improved.

The most useful scheduling result on new synthetic founders came from delaying repeat verification after an unresolved first attempt. Two search positions on one grammar also recovered moves lost by following the best tree alone. Fixed alternation had mixed effects on later scores, so the new option is explicit. The strongest evidence for spectral selection in this round comes from choosing a small batch of complementary inequalities.

## Historical records and replay

[Full register](cursors_intervals.tsv) · [Prior register](alternatives_intervals.tsv) · [Native checks](../../../ogi-phylo-results/atg-cursors.dIplKHsI/release/register/grade/receipts.tsv) · [Version 5 proof kit](../../../ogi-phylo-results/atg-cursors.dIplKHsI/release/larch3-d10-627.tar.gz) · [Version 6 split proof kit](../../../ogi-phylo-results/atg-cursors.dIplKHsI/release/larch3-d10-627-split.tar.gz)

| Case | Previous best floor | Verified global floor | Best verified tree | Gap |
|---|---:|---:|---:|---:|
| d1 | 11,015 | 11,015 | 11,870 | 855 |
| d2 | 493 | 493 | 493 | 0 |
| d3 | 7,938 | 7,938 | 9,364 | 1,426 |
| d4 | 11,044 | 11,044 | 14,229 | 3,185 |
| d5 | 392 | 392 | 392 | 0 |
| d6 | 853 | 853 | 853 | 0 |
| d7 | 4,247 | 4,247 | 4,247 | 0 |
| d8 | 2,217 | 2,217 | 2,217 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 |
| d10 | 625 | **627** | 629 | **2** |

The [register builder](cursors_ledger.py) pins the old roster, observations, reference and proof owners. It replays every prior receipt and requires the complete 161-row table to match byte for byte. It then verifies new d10 receipts with the public executable and checks the hybrid arithmetic again in Python. Native verification is mandatory for each premise. A new endpoint must beat the best prior integer bound on the same observations and scoring convention. Equal floors keep the historical owner. Equal new records prefer lower verification work. All tree owners remain unchanged.

To verify either downloaded kit, unpack it into an empty directory, enter `d10-627` and run the following with a public build from `85fd9003` or later.

~~~sh
sha256sum --quiet -c SHA256SUMS
larch3 --script-mode submission --script verify.l3
~~~

Both must report `status=verified`, `accepted=1`, `lower_bound=627`, `upper_bound=629`, `actual_ua=0` and `globally_optimal=0`. The fixed reference edge is included. Internal states are free to change. These two proofs share projection premises but use different arguments to exclude 626.

## A · What remains useful after the grammar changes?

[Native cursors](../../README.public.md#keep-two-search-positions-in-one-grammar) retain separate rooted trees and producer menus in one incremental chart. Each starts on a checked named derivation. A local improvement can advance the cursor after settlement even when the shared minimum is much cheaper. All jobs use the same upper and lower owners. The replay helper checks turn order, charged membership, settled local transitions and job totals. A finished local menu makes no global search claim. This interface alternates slices within a process. A restored grammar needs explicit cursor inputs.

**Two active positions.** In [the controlled comparison](cursors_rights.md), 14 earlier and nine fresh founders qualified because a nearby source beat the incumbent's best interchange. At eight jobs, alternating matched the best scores of two independent four-job continuations on every qualifying founder while saving 702.5M work units in total. The second position supplied **70 distinct improving proposals** absent from ordinary merged search at job eight. Only 22 beat the shared incumbent on arrival. Of 184 jobs, 67 improved a position without improving the chart.

On the nine fresh cases, alternating scored 2,680 against 2,682 for ordinary merged search. Both scored 2,715 under the 256M publication cutoff. A separate race that gave the last four jobs to the early leader scored 2,674 at eight jobs. This leaves an opportunity to allocate slices adaptively on one chart.

**Physical labels.** In a separate experiment the search allowed internal vertices with identical child partitions to share choices. A dynamic program minimized missing edges for a target tree, then recovered donors whose existing topologies could carry the needed endpoint labels. Of 276 snapshots, 30 had room to improve, representing 15 distinct states across ten founders. All 30 reached the relaxed target on native readmission. On fresh test-061, relabeled literals costing 327 and 326 moved the chart from 303 to 303 to 297. The unmodified control later caught up. Keeping the original cursor avoided some later losses and also prevented some gains. This experiment enumerated small languages offline. A local version still needs a scalable implementation.

**Historical transfer.** The [source and local-exchange study](cursors_signal.md) tested all ten earlier grammars. Changing a single physical production near the traceback found both better donors obtained by a larger enumeration, using 417 versus 1,170 source entries. The direct two-position rule matched the best price on each finite menu. Fan ordering alone changed which trees were reachable within the shortlist. On d10 a move worth −4 on the incumbent became worth +1 elsewhere. With the source set fixed, ranking improved the early trajectory and tied by job six.

We also [admitted both competing donors](cursors_history.py) on the five historical openings where prices differed. Both arms restore the same paid grammar, submit the cheaper tree first, then run four two-job slices. They have identical grammar hashes after admission. The work below includes admission, search and verification, excluding the common proposal generator, old snapshots and external audit. The [paired traces](../../../ogi-phylo-results/atg-cursors.dIplKHsI/history/scores.tsv) are restart experiments on early trees.

| Case | After both offers | Merged jobs 2 / 4 / 8 | Alternating jobs 2 / 4 / 8 | Work in millions, merged / alternating |
|---|---:|---:|---:|---:|
| d2 | 500 | 495 / 494 / 494 | 496 / 496 / 495 | 16.7 / 20.9 |
| d3 | 9,408 | 9,404 / 9,400 / 9,393 | 9,401 / 9,399 / 9,397 | 233.0 / 252.5 |
| d4 | 14,495 | 14,486 / 14,479 / 14,464 | 14,486 / 14,486 / 14,479 | 337.0 / 354.1 |
| d6 | 858 | 854 / 854 / 854 | 854 / 854 / 854 | 24.2 / 34.2 |
| d10 | 639 | 632 / 631 / 631 | 632 / 632 / 631 | 17.9 / 21.7 |

For d2, two trees priced 501 and 502 combined to give 500 before search. For d3, alternation led through job four and lost by four at job eight. For d4 the merged endpoint improved by five over the best single-donor continuation. On d6 the sorted donor alone reached 853 while both dual admissions finished at 854. These reversals argue for separating the choice of what to admit from the choice of which tree to extend.

On the historical best trees, four rooted prune-and-regraft scans per case priced 30,193,460 moves with 136,309 ties and no strict improvement. A further 174,105,006 tested moves from 128 d10 starts at 629 yielded no gain. From earlier d10 trees at 631, 632 and 635 the same operation recovered 629 in two, three and six strict steps. No finite neighborhood scan certifies a global minimum.

## B · When to verify and when to continue

The [prospective trial](cursors_panel.md) used 64 founders disjoint from 2,432 earlier founders. The [forecast study](cursors_race.md) froze 2,560 decisions before the continuations. The hard-budget run charged the menu and current prediction fees in advance, checked affordability at each dispatch, passed the remaining allowance to the native controller and kept upper and lower evidence separately. The tariff excludes historical training and external audits. Identical calls were shared and fully billed to each consuming policy. All **640 schedules** stayed within 256M per founder and retained verified bounds. The largest charge was 252,793,538.

* On nine founders with unresolved initial verification and no lower owner, postponing repeat attempts, buying all starts and checking the winner at 128k production and 1M replay saved **42 tree points** in eight wins and one tie. Work fell from 1.859B to 1.330B. Coverage rose from five to nine. Adding the cheap final proof to the ordinary control also restored coverage, leaving its score at 2,848 versus 2,806. The score gain therefore belongs to the combined scheduling intervention.
* Over 64 founders, linear ranking scored **18,615** versus 18,636 for price with the same purchase filter. The paired 95% resampling interval for the saving was 5–41. Both kept a lower sum of 13,070. The incidence and quarter-strength spectral corrections tied linear. Full spectral scored 18,621. Paired and shuffled corrections both reached 18,610 through the same single founder. This panel provides little evidence of a spectral forecasting advantage.
* Two exploratory follow-ups warrant new trials. Retrying an unaffordable forecast under the actual native limit with deferred proof and a final winner check reached **18,575 / 13,071** on linear. A separate proof ladder on the nine triggered winners increased their retained lower sum from 1,130 to 1,133. Two larger allowance levels verified none of the 18 attempts. Intermediate levels supplied all three improvements. Preserve a cheap verified owner before trying larger limits.

## C · How the common topology changes the global bound

The [attachment chart](cursors_cover.md) now supports the previously rejected score of 103 on projection 449519. The [new pair inequality](cursors_branch.md) couples two unconditional unit projections by the shared tree. Project every observation, including the reference, to its two labels and form one edge per distinct pair. Before repeated labels are merged, connected regions on a tree meet in a forest. Each identification accounts for at most one independent cycle, and at least one unit of excess over its projection floor. The two projections together therefore owe their individual excess floors plus the cycle rank. **Every shared site pays twice.** Counting it once failed 89,215 small exact controls.

This analytically eliminates the pair's extra occurrence variables. All projections still pay against the same global site costs. The native verifier uses union-find. The Python check uses elimination over GF(2). The first packing reaching 626 verified at 624 with neither improvement, 625 with either alone and 626 with both, holding site usage fixed.

| Verified proof | Argument | Lower | Native verification work |
|---|---|---:|---:|
| Joined | 625.2834812869 including 37 pairs | 626 | 1,701,598,939 |
| Split | 351 leaves, each strictly above 626 | 627 | 2,908,734,359 |
| Search | 626.0347714653 including 55 pairs | 627 | 1,922,365,822 |
| Deeper | 626.2145788176 including 65 pairs | 627 | 2,178,166,149 |

The [adaptive growth study](cursors_growth.md) improved the rational bound after the split proof. Limiting every paid pair in Search to a single cycle lowered that fixed packing to 625.7292443544, certifying 626. The full rank matters. The smaller verification bill makes Search the registered owner at 627.

**Which proposals should be tried together?** The [diversity comparison](cursors_dual.md) found only 32 historical violation responses among 19,614 candidates. All policies eliminated the 61 old assignments with eight slots. At that quota the residual site-incidence spectrum gave the highest refitted LP at 624.9434 versus 624.9102 for harmonic site rarity and 624.7115 for direct deficit. At 32 and 128 slots rarity led. Spectral diversity beat direct deficit at all three quotas. These are exploratory fractional results on one menu. Only the exact native proofs enter the historical register.

**Why 628 remains open.** One integer assignment at 627 survived all 993,396 rows of Deeper. On that bank 239,295 tight projections gave just 5,243 distinct repeated minority classes. Intersecting those classes identified two verifiable pairs that each exclude this assignment. The new rows were verified at zero weight, so they do not increase the paid bound. Reoptimizing occurrence counts after changing site costs exposed **17 distinct replacements** passing all 993,398 rows, two at one transfer and 15 at two. Freezing the occurrence counts would have missed eight. These are feasible vectors in a relaxation. There is no tree of cost 627 established by this procedure.

**Do triples add information?** On [151 projections from the Deeper proof](cursors_cover.md#retest-on-the-627-packing), every pair passed at the fractional solution. Of 562,475 triples, 236 cut that solution. Refitting raised the numerical objective from 626.214579 to 626.239462. Eight additional pairs verified after the register closed eliminated 11 of the 17 replacement assignments. Triples eliminated exactly those same 11. **Six replacements remain** in this test. Triple pricing is still experimental and contributes no certified points.

## Next experiments

1. **Target replacements.** Apply the compressed square search to the six survivors first, keeping all 17 as controls and retaining a common index of repeated classes. Include positive-slack supports where multiple cycles can matter. After each batch, reoptimize occurrence counts and measure distance to the nearest surviving replacement as well as exact LP gain. Compare spectral and harmonic diversity on the same small budgets with projections grouped by held-out site sets. Test a native triple verifier on tiny products and measured fractional gains before scaling it up.
2. **Choose the next search position.** Expose controlled selection at slice boundaries. Compare merged, fixed alternating and two-slice races on identical admissions and work. Include one-change nearby sources under both fan orders. Try changed-path relabeling using existing endpoint labels and conditional inside and outside costs. Keep the prior tree as a possible next cursor. Predict gains after recombination and losses from displacing an active trajectory.
3. **Test proof-aware scheduling prospectively.** On disjoint new founders, lock the distinct improving split count against linear, and use spectral residuals to predict mistakes when the counts match. Test a rule that uses predicted cost to size verification, allowing guarded continuation with an existing proof. Compare a cheap final proof and a graduated retry ladder, charging failed probes and preserving every owner. Move only reproducible policies into the native controller.

## Recheck

The [archive](../../../ogi-phylo-results/atg-cursors.dIplKHsI/README.md) keeps the executables and original experimental paths. The final public build passed 112 tests. The development build passed its 100 certification tests. The nine Python study suites passed 317 tests, including 40 in this round. The final replay helper also checked the ledger structure of 762 live runs, 509 search and control runs and ten historical comparisons. These ledger checks complement the external proof replays.

Run from the checkout root with the archived research environment and sibling studies. The individual reports give generation and replay commands for the separate experiments.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
W=$A/atg-cursors.dIplKHsI
H=$W/release
M=$A/atg-memory.Vqv2L2c4
sha256sum --quiet -c "$H/CODE.sha256"
(cd "$W" && sha256sum --quiet -c release/EVIDENCE.sha256)
for s in cursors alternatives preserve bundles foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${s}*test*.py" || exit 1
done
python -B docs/atg/cursors_history.py "$W" --check
python -B docs/atg/cursors_ledger.py "$W" "$H/register" --check
cmp docs/atg/cursors_intervals.tsv "$H/register/grade/intervals.tsv"
python -B docs/atg/memory_optima.py "$M" "$H/final-install/bin/larch3" "$M/release/optima" --check
~~~
