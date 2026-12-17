# Which changes survive the next turn?

**Two-sided reconnection is now native.** A bounded search inside the shared grammar reproduced both d4 improvements and matched the exhaustive four-job outcome on all ten early checkpoints. The new d10 proof uses disjoint cycles to recover 628. We found no stronger verified endpoint on d1–d10.

[Current register](repairs_intervals.tsv) · [Previous register](turns_intervals.tsv) · [200 native checks](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/release/register/grade/receipts.tsv) · [New d10 proof kit](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/release/larch3-d10-628-centers.tar.gz) · [Best d4 tree and proof](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/larch3-d4-11044-14227.tar.gz) · [Study archive](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/README.md)

| Dataset | Global lower bound | Best tree | Gap |
|---|---:|---:|---:|
| d1 | 11,015 | 11,870 | 855 |
| d2 | 493 | 493 | 0 |
| d3 | 7,938 | 9,364 | 1,426 |
| d4 | 11,044 | 14,227 | 3,183 |
| d5 | 392 | 392 | 0 |
| d6 | 853 | 853 | 0 |
| d7 | 4,247 | 4,247 | 0 |
| d8 | 2,217 | 2,217 | 0 |
| d9 | 1,770 | 1,770 | 0 |
| d10 | 628 | 629 | 1 |

The [register](repairs_ledger.py) rechecked all 189 historical receipts and matched their table byte for byte. It then admitted 11 independently replayed d10 receipts. Ten verify at 627, one at 628. A separate Python reconstruction checks hybrid arithmetic using the verified premises. We retain the previous owner on ties. Both endpoints require the same observations and fixed reference under free internal states, including the reference edge. We also replayed all six published optima separately. Study scores, restricted chart floors and fractional prices do not enter this table.

## The last point on d10

[Integer search and new survivors](repairs_branch.md) · [Cycles and coordinated edits](repairs_growth.md) · [Disjoint repetitions](repairs_triple.md) · [Constraint forecasting](repairs_dual.md)

The [last 60 cost vectors](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/branch/last.points) are the most useful output of the search for 629. They meet the current inequalities at 628. Their realizability on any tree remains open. Any proof based solely on these inequalities and integer site costs will need a stronger premise to exclude them.

* Starting from 1,226 historical assignments, the first pair menu excluded 941. Tight squares alone reached 76. Allowing positive slack exposes cycles with a large enough rank to pay for that slack.
* Editing a projection by removing one site and adding two together helped eliminate an entire family of 1,038 distinct assignments from 24 origins and 45 repair sites. The combined bank of 1,210,600 rows left 12 old assignments. Recomputing integer neighbors with their occurrence counts produced 48 more. Even eliminating the entire old panel would be insufficient evidence of a global record.
* The fitted root price changed from 626.456772 to 626.490590. The 32 sampled leaves of the existing split all improved on refitting, by 0.098616 on average. These boxes use the 252 excess budget for excluding **627**. Excluding **628** requires a 253 budget and a complete proof.

### What did the new inequality buy?

If projections A and B have a cycle among their observed pairs, at least one projected genotype must be repeated in disconnected regions of a realizing tree. A second cycle against C can demand a different repetition. The new native `kind=u` verifier prunes leaves from the first graph, removes its surviving A labels from the second graph, and adds the two cycle ranks. It also checks the reverse order. Shared sites pay their full multiplicity. On 262,140 small controls, 15,904 bonuses were positive and 3,280 were tight.

The new split certificate retains 467 leaves. Its 35 center inequalities draw positive payments on 22 leaves. The [exact ablation](repairs_credit.py) fixes the tree, payments, site coefficients and branch corrections. It replaces each center bonus with the best earlier combination on the same three projections. If the three pair bonuses are `a,b,c`, their best fractional matching is `max(a,b,c,(a+b+c)/2)`. An ordinary triple consumes all three unit allowances, so choose the larger of that matching and the triple rank.

| Replacement | Leaves losing value | Leaves no longer proving >627 |
|---|---:|---:|
| Individual premises | 22 | 7 |
| Best pair combination | 22 | 2 |
| Better of pairs or ordinary triple | 22 | 2 |

[Exact fractions](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/release/credit.json) show 34 of the 35 center bonuses strictly stronger than the last control. This establishes value within this payment schedule. The [previous 628 proof](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/larch3-d10-628.tar.gz) remains cheaper to verify at 6.876B versus 7.729B units.

### Two distinct prediction tasks

Direct novel-hit counting transferred best across held repair origins. At 32 selections it covered 282 and 536 held assignments in the two folds, compared with 266 and 417 for spectral diversity on factored margins. For a second task, mask payments in 144 historical branches, admit eight triples, then refit only their older paid rows plus the new menu. Pressure weighted by exposure to earlier split boxes recovered **118** strict bounds. Direct recovered 39 and temporal spectral diversity 45. The pressure statistic uses mean exposure, so this is evidence for branch history without identifying the effect of temporal order. The restricted retrospective refits do not constitute an independent proof.

## Reconnecting the shared tree

[Search and independent controls](repairs_signal.md) · [Native implementation](../../src/larch3_joint_tbr.cpp) · [Public usage](../../README.public.md)

For each cut, retain the two component minima and the conditional Fitch sets at legal attachments. The joining cost counts disjoint sets. A union of reachable states bounds whole branches of possible attachments. Packed directed messages reuse the unaltered subtrees within a pass. A new accepted witness starts a new scan. The complete search covers the TBR neighborhood of the selected binary resolution. The optional K cap can miss improvements.

On all ten best historical trees the recursive bound reduced exhaustive work from 643.76M to 188.17M while preserving all 8,400,081 pair evaluations. K32 used 108.54M and evaluated 112,040 pairs. Neither full TBR nor the independent subtree exchange lowered any historical score. All 15 full TBR comparisons, including positive controls, matched the independent prototype.

On the older d4 source with 88 initial refinements, the shared controller found **14,229 → 14,228 → 14,227**. Both moves reattached both sides. A third pass found no further gain. K32 needed 238,700 pair evaluations and 105,161,877 constructor units across three passes. Uncapped search needed 23,947,876 and 331,021,984. K4 missed the first move. The small proof budget in this demonstration verified only 3,462 as a lower bound. The historical d4 certificate at 11,044 still owns that endpoint.

~~~sh
A=$(realpath ../ogi-phylo-results)
N=$A/atg-repairs.F9LZ0XcE
I=$N/release
O=$I/install/bin/larch3
out=$(mktemp -d)/d4
"$O" joint --source "$A/atg-ab.AcpRA1PF/proofs/d4/lower/source.pb" \
  --out "$out" --shared-grammar --construct tbr --tbr-positions 32 \
  --construct-passes 3 --construct-work 2000000000 --unguided --rounds 0 \
  --proof-work 24000000 --verify-work 100000000 --proof-candidates 0 || test "$?" = 3
python -B "$I/install/share/larch3/larch3_joint_replay.py" "$out" --larch3 "$O"
~~~

### Earlier d1–d10 grammars

The [four-job replay](repairs_continuation.py) restores each previous second snapshot and buys either no constructor, one refined nearest-neighbor interchange (NNI) scan, or one TBR scan. All use seed 788039, paths first, 5M path work and two jobs per slice. The [paid totals](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/continuation/outcomes.tsv) include the constructor, chart operations, producer, profiling and attempted proofs. External audit CPU is separate. This comparison fixes the job count. The policies spend different amounts.

| Opening | At admission | Two jobs | Four jobs | Constructor work | Total work |
|---|---:|---:|---:|---:|---:|
| None | 47,279 | 47,009 | 46,939 | 0 | 564.83M |
| NNI | 47,186 | 46,938 | 46,872 | 104.17M | 749.17M |
| TBR K32 | 46,761 | 46,640 | 46,589 | 85.24M | 726.26M |
| TBR full | 46,761 | 46,640 | 46,589 | 117.25M | 758.20M |

K32 and exhaustive scores agreed on every individual at each checkpoint. K32 saved 283 points against NNI, with 233 of those on d1 alone. Against ordinary continuation it saved 350, but ordinary search won on d6 and d10. The four policies each issued a lower bound on the same eight cases. The tiny early proof budget left d1 and d4 without a receipt.

The [exploratory extension](repairs_horizon.py) reran three arms through eight jobs. Every earlier score and scan charge reproduced. [Raw endpoints and work](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/horizon/outcomes.tsv) show how much of the opening advantage persisted.

| Dataset | Ordinary at 8 | NNI at 8 | K32 at 4 | K32 at 8 |
|---|---:|---:|---:|---:|
| d1 | 12,333 | 12,287 | 12,095 | 12,062 |
| d2 | 498 | 498 | 496 | 496 |
| d3 | 9,402 | 9,397 | 9,400 | 9,396 |
| d4 | 14,488 | 14,475 | 14,466 | 14,458 |
| d5 | 392 | 392 | 392 | 392 |
| d6 | 853 | 854 | 854 | 854 |
| d7 | 4,256 | 4,251 | 4,255 | 4,247 |
| d8 | 2,217 | 2,217 | 2,217 | 2,217 |
| d9 | 1,799 | 1,770 | 1,780 | 1,770 |
| d10 | 630 | 635 | 634 | 634 |
| **Sum** | **46,868** | **46,776** | **46,589** | **46,526** |
| **Work** | **879.86M** | **1,128.37M** | **726.26M** | **1,112.14M** |

At eight jobs K32 wins six and ties four against NNI. K32 used 1.4% less aggregate work. Of the 250 score points saved, 225 came from d1. Against ordinary search it saves 342 points at 26.4% more work. Even the four-job K32 total beats eight ordinary jobs at lower aggregate work, but individual spending varies. On d10 the 639 admission trails the ordinary path by four points at the end. On d8 the 76-point opening gain vanishes. No controller has been promoted to a new default.

### Can d10 proof failures suggest trees?

The [targeted reconnection study](repairs_signal.md#can-a-repaired-d10-site-vector-steer-the-tree) grouped near-optimal TBR moves by their exact site-cost changes. At price 629, 10,802 moves had only 14 distinct changes. On 16 selected historical targets, penalizing excess over target costs reduced the sum of closest distances from 102 to 59, versus 95 for ordinary price and 101 for shuffled targets. The closest approach still had distance three and needed a temporarily worse tree. Nineteen distinct tied donors added 1,280 edges across four shared charts without improving the tree.

All 60 later survivors increase costs at one-based sites **69, 372, 411, 495, 588** and decrease them at **318, 385, 612, 621, 624** relative to the 629 tree. In particular every survivor needs a two-unit increase at 411. A single binary TBR changes each site's joining cost by at most one. These targets therefore require coordinated changes. Earlier assignments eliminated by newer cuts did not always need that increase. This is a property of the sample, never a proof that every 628 solution must change these sites.

## Which opportunities should persist?

[Physical label repair and cursor choices](repairs_rights.md) · [Verification timing](repairs_panel.md) · [Forecasts and controls](repairs_race.md)

**Repair before the optimum is published.** On a fresh base cohort, a beam of width two with conditional outside costs recovered 491 of 499 available opening points at the same candidate count where direct scoring recovered 430. Admission enabled 494 points after incidental recombinations. All 78 physical donors individually cost more than the donors they relabeled, by 2,116 in total. The benefit depended on the combinations that became available. The four-state proposal code currently rebuilds the chart at each snapshot. Native admission and verification follow independently.

Across the 63 active founders, following the repaired chart through eight jobs scored 18,292 against 18,351 for ordinary continuation and 18,349 for repair only at publication. The 59-point saving cost 4.2% more work. The paired score difference interval was [−124, 5]. Verified coverage fell from 61 to 60, even though the same 60 owners gained three lower points. Racing both cursors scored 18,308 and did best on the 15 active four-allele controls, at 5,058 versus ordinary 5,089. Thirteen initially cheaper cursors were worse for the next two turns. Spectral ranking saved six over direct on the base cohort, with an interval spanning zero.

**Price the proof mode the controller will actually use.** A separate locked 64-founder trial paid every purchased branch and verification attempt against 256M per founder per policy. All 954 routes stayed within their allowances. These scheduling and endpoint studies used the previous installed executable to isolate policy effects. The new native constructor was tested separately above. Sizing verification, then deferring on a predicted budget veto when a proof was already owned, saved 60 points over stopping. Both retained a lower sum of 13,386. Forecasting suppressed proofs explicitly reduced four-call work MAE from 35.84M to 11.55M and false exclusions from 30 to zero among 118 completed interventions. The new timing forecast admitted more challengers and saved another 12 points over the guarded selector at an additional 434M across the cohort.

A retrospective variant deferred ordinary continuations and attempted one final 3M/1M proof when at least 8M remained. It kept the short two-attempt ladder on the three initially unresolved cases. All 64 endpoints matched the guarded policy (18,373 / 13,386) at 9.786B instead of 11.645B units, a **15.96%** reduction. This threshold was chosen after observing outcomes.

**Condition on movement.** On the locked test the residual spectral policy scored 18,354 against temporal 18,356 and shuffled 18,353. It retained one more lower point than shuffle. Neither tree-score contrast resolved a spectral advantage. A later analysis trained on earlier data and compared 59 complete pairs after paid probes. Holding the job-four order predicted 14 of 21 decisive job-eight results, with regret 16. Adding the difference in remaining strict gains predicted 18, with regret four. Linear changes in physical features reached 19 with regret three. A quarter-strength spectral correction tied that result. Full residual strength fell to 15 with regret ten. Buying both probes is a real cost and this delayed comparison was exploratory.

## Recommended continuation

1. **Seek a structural cut or a tree for the 60 assignments.** Use the common signed changes to prioritize small joint projections, then test whether the same coherent topology can realize their bounded site costs. Order proof candidates by unseen-family coverage and branch exposure separately. On the tree side, search pairs of compatible edits through 630–631, retaining different physical trees even when their immediate response vectors agree. Feed exact failures back as candidate premises only after checking their validity for all topologies. Refresh the integer survivors after every batch.
2. **Choose the opening under one hard budget.** Integrate construction with the online meter, reuse directed messages for unaffected components across accepted passes and test smaller-side caps. Compare K32, ordinary search, early label repair and a two-cursor policy on fresh grammars. Stratify by opening gain, then evaluate retained gains, reversals, proof coverage and charged work with and without d1.
3. **Test a paid decision at job four.** Lock the conditional terminal proof rule and compare it with guarded deferral. Predict whether the extra branch buys a better final result after the cost of the probe. Use summed strict gains as the baseline. Add changes in shared physical choices, then a small residual only where those predictions disagree. Include branch exposure, a shuffled control, a no-probe arm and an independent fresh test.

## Verification

The public release at `6556d0c4` passed all 116 public tests and 104 development certification tests. Eleven Python suites passed 414 tests, including 57 from this phase. The [ledger audit](repairs_validate.py) checked 2,760 archived joint calls, including controls and exploratory runs. The new certificate was also verified after extraction. We preserved the original import order in seven scripts pinned by the prospective trials. Ruff reports I001 on those scripts when run from the repository root. Run the following from the repository root with the archived numerical environment and sibling results. The full register command checks all 200 proofs from scratch.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
N=$A/atg-repairs.F9LZ0XcE
I=$N/release
O=$I/install/bin/larch3
sha256sum --quiet -c "$I/CODE.sha256"
(cd "$N" && sha256sum --quiet -c release/EVIDENCE.sha256)
for s in repairs turns cursors alternatives preserve bundles foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${s}*test*.py" || exit 1
done
for s in validate credit continuation horizon; do
  python -B "docs/atg/repairs_${s}.py" "$N" --check || exit 1
done
python -B docs/atg/repairs_ledger.py "$N" "$I/register" --check
cmp docs/atg/repairs_intervals.tsv "$I/register/grade/intervals.tsv"
M=$A/atg-memory.Vqv2L2c4
python -B docs/atg/memory_optima.py "$M" "$O" "$M/release/optima" --check
tmp=$(mktemp -d)
tar xzf "$I/larch3-d10-628-centers.tar.gz" -C "$tmp"
(cd "$tmp/d10-628-centers" && sha256sum --quiet -c SHA256SUMS && "$O" --script-mode submission --script verify.l3)
~~~
