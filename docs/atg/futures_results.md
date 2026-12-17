# Which alternatives pay later?

17 December 2026 · [Previous recommendations](stitches_results.md#recommended-continuation) · [Register](futures_intervals.tsv) · [Evidence and logs](../../../ogi-phylo-results/atg-futures.nXwQj86H/README.md)

**A short forecast of the next physical changes helped choose between two positions in one grammar.** It saved 20 tree points over current price on 64 independent founders. Choosing which second position to buy remains harder. The best registered combination saved 16 points over a longer incumbent search at slightly lower total work, with considerable uncertainty. We also recovered 64 previously unverified proof candidates by dropping unused evidence from separate copies. All d1–d10 records stand.

## Founder decisions

We ran three fresh cohorts. Each has 64 independent synthetic base founders and 16 paired four-state variants. The four added columns recode a single pattern. Keep these stress tests separate. The numbers below are sums over separate base alignments. Use differences within each comparison. The starting cohorts, work limits, proof costs and even accounting for the controller reserve differ across experiments.

| Decision | Matched comparison | What happened |
|---|---|---|
| Continue a third opening | [Four more jobs after identical probes](futures_panel.md), seed 7719463, 256M ceiling | Delaying the third tail saved 7 versus two tails, but lost 2 versus spending the allowance on the current winner. No separate third continuation won in 46 distinct base forks or 13 paired forks. |
| Keep two positions in one grammar | [Charged displaced challenger](futures_rights.md), seed 7719464, 56M ceiling | Racing reached 18,777, 20 better than eight incumbent jobs, 5 worse than twelve. A later control allowing up to 24 jobs reached 18,759 and spent 45.8M less than racing. |
| Predict the purchase | [Direct, temporal, spectral and placebo](futures_race.md), same seed | Early label survival AUC was 0.792. Strict improvement over the eight-job control had AUC 0.394 for the same predictor. Temporal, quarter-spectral and shuffled quotas each saved 18. |
| Commit after observing two paid probes | [Native trial and fresh replication](futures_tail.md), seeds 7719464 and 7719465 | Four greedy NNI steps from each local tree saved 13 in exploration, then 20 [−10, 52] in replication. The smaller model using price and two gains saved 3, then 27 [4, 55]. The latter is a secondary comparison with current price. |
| Pay for a second position selectively | [Frozen 16-of-64 purchase rule](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/summary.tsv), seed 7719465 | Buy by direct survival estimate, apply four-step forecast, otherwise keep the incumbent for up to 24 jobs. Total 18,837 vs 18,853 at 2.860B vs 2.885B. Saving 16 [−15, 54], five wins, six losses. One founder supplied 12. |

Intervals are descriptive paired bootstrap intervals. The second cohort supplied both the opening comparison and the live cursor test. The independent replication supplied a new long control and two forced continuations per founder. The same-horizon comparison isolates steering. The long control includes what the incumbent could have earned with that budget. Interrupted jobs count as observed. The [native option](../../README.public.md) `--cursor-model` implements a signed, fixed-point post-probe decision. The [four-step physical forecast](futures_hold_grade.py) and the quota are research policies evaluated by replay on matched paid paths. All remain opt-in.

**A promising target for temporal spectra** is the excess terminal saving left after simulating physical moves. Of 83 points available by choosing the better forced path across the two base cohorts, 53 came from decisions with an initial price difference of at least two. The four-step forecast recovered 12 of these and 21 of the other 30. This [exploratory attribution](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/attribution.tsv) identifies precisely where adding history may help. The present spectral operator uses a centered sum of degree-normalized incidence and off-diagonal product kernels fitted to temporal residuals. It has no demonstrated incremental payoff over its shuffled control here.

## Preserve evidence even when a branch loses

[Earlier checkpoints](futures_panel.md) raised the sum of certified floors by four on the first cohort. Continuing the winner and verifying alternate checkpoints reached 18,962 / 13,037 at 10.711B. Tree and proof owners may be different, provided the reference and observations agree and both were paid for.

The [prospective retry](futures_hold_retry.md) on seed 7719465 verified 6/10 small candidates and 0/54 larger ones. The exploratory follow-up copied each candidate, removed unused structural, weighted and repricing evidence where the independent cheap or blocks price already supported the claim, and ran the unmodified native verifier. **All 64 copies verified inside 1M work each.** This is a count across trajectories, including shared founders. Sizes fell from 247.5 MB to 1.33 MB. Direct verifier work fell from 389.9M to 12.0M. Assembly and inspection bring the latter total to 15.6M.

For the longer incumbent control this raised verified base floors from 12,841 to 13,171 on 12 of 64 founders. The selective four-step policy rose from 12,840 to 13,170, also on 12. [Per-policy accounting](../../../ogi-phylo-results/atg-futures.nXwQj86H/hold/joint.tsv) includes all charges and the 4M reserve. This was an offline version-2 proof experiment. Its applicability to stronger, more complicated certificates needs separate evaluation.

## d10 and the historical standard

The [223 native checks](../../../ogi-phylo-results/atg-futures.nXwQj86H/release/register/grade/receipts.tsv) cover 212 previous receipts and 11 additions. The [final executable](../../../ogi-phylo-results/atg-futures.nXwQj86H/release/final-replay.tsv) independently reproduced the 18 distinct endpoint receipts and all additions. All historical intervals are byte-identical to the [previous register](stitches_intervals.tsv). They use fixed reference, unit scoring, free internal states and UA zero. The lower bound covers all topologies. The table records the strongest verified endpoints across studies.

| Case | Global lower bound | Verified tree | Gap |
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

### What a d10 tree costing 628 would have to do

Let E count positive units of site-cost increase from a specific 629 witness. The decreases must sum to E+1. Repeated sites are allowed. This measures a score-vector change independently of the number of topology edits.

* [Exact enumeration](futures_branch.md) reconstructs the 4,925 premises of the issued split receipt and uses two supplemental receipts. No vector remains at E ≤ 2, including all 222,778 increased pairs. Among 49,679,494 increased triples, the primary proof left nine vectors. The two supplements exclude six. The remaining three all increase site 411 and decrease sites 39 and 543 (one-based). They have no known realizing tree. The restricted E4 panel still has 121 of 309 vectors. Larger E remains open. A warm-started unrestricted search produced an E9 assignment later cut by a new pair.
* [Adaptive pair pricing](futures_dual.md) transferred 21 E2 cuts to 420/500 E3 assignments. Positive slack in at least one operand mattered for 152 of these transfers. A later set of 57 claims excluded 483/500. These overlap other exclusion counts.
* [Conditional charges and convex hulls](futures_growth.md) improved 466 of 467 local payments in a controlled refit, including 82/83 reserved regions of the same proof tree. For 18 restricted E4 assignments an audit found a stronger obstruction. At tight support cost, no choice of the hidden word can realize the requested caps. Yet their projected cost vectors are exact convex averages of feasible local spanning profiles. The audit reconstructs 48 trees for 12 distinct support and budget cases. Linear pricing on those coordinates alone cannot separate them. A two-way case distinction can. This is offline evidence for extending the verifier.
* [Full split repricing](futures_split.md) raised the weakest exact payment from 627.00015706622 to 627.06283098184. Only one region excludes 628 at the larger budget. It yields a five-site necessary condition. Folding 467 regions to 251 reduced replay work by only 0.04%. Checking the supporting projections dominates. The earlier global proof still costs less work.
* [Physical search](futures_signal.md) covered 241,511 distinct first topologies through price 632 and 693,009,941,504 possible TBR replies. None reached 628. All 28,574,757 transitions with first price 630–632 and second price 629 failed the strict third test. With both intermediate prices at 629, none of 107,035,869 transitions admitted a third move to any of the 55 E2 or three remaining E3 targets. Directed message reuse saved 77.4% of probes on the paired pilot. Other third-move paths remain open.

The [native d10 proof](../../../ogi-phylo-results/atg-futures.nXwQj86H/release/larch3-d10-628-layers.tar.gz) certifies 628–629. The [separate compact evidence](../../../ogi-phylo-results/atg-futures.nXwQj86H/release/larch3-d10-e3.tar.gz) supports the additional distance statement through independent enumeration. Neither resolves the last point.

## Recommended continuation

1. **Forecast the value of waiting.** Train on forced outcomes at several remaining horizons. Separate buying the challenger versus a long incumbent from committing after probes. Compare fixed commitment, a short additional probe on disagreement and a return to the displaced cursor. Keep one grammar and meter every probe. Freeze the price-and-gains model and four-step NNI as controls.
2. **Look for profitable reversals.** Build a time-indexed incidence matrix of introduced, displaced and reused productions against individual and paired site responses. Carry the identity of the physical witness and its shared chart. Predict the residual after short physical lookahead. Include a signed count control, time reversal, within-price shuffling and held-out founders. Measure missed gross gains and harmful switches by initial gap and horizon. Follow promising interactions into actual forced paths. Extend the input distribution beyond recodings of a single four-state pattern.
3. **Emit only the supporting proof.** Start with version 2. Generate a reduced candidate from the dependencies of the selected bound, retain the original fallback and leave verification unchanged. Test mutations, equal and competing proof owners, byte limits and the cost of unsuccessful attempts on unseen founders. For d10, prioritize sharing verified projection work.
4. **Branch where convex pricing fails.** Verify the tight support and exhaust hidden-word alternatives before admitting either side of a disjunction. Target the three E3 vectors, widen E4 and continue unrestricted search independently. In the physical search allow 630 on the second move and measure exact cut screens before funding a fourth move. Continue comparing against the full historical register.

## Verification

118 public tests passed, including the affinity-sensitive plateau test rerun separately, along with 106 development certification tests and 543 Python tests across 13 suites. The [ledger audit](futures_validate.py) reconciled 3,018 recorded joint calls. Detailed reproduction commands and budgets are in the linked studies. The numerical environment and sibling archives are required for full replay. From the repository root run

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
F=$A/atg-futures.nXwQj86H
K=$F/release
C=$K/final/bin/larch3
sha256sum --quiet -c "$K/CODE.sha256"
(cd "$F" && sha256sum --quiet -c release/EVIDENCE.sha256)
for s in futures stitches repairs turns cursors alternatives preserve bundles foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${s}*test*.py" || exit 1
done
for s in validate replay; do
  python -B "docs/atg/futures_${s}.py" "$F" --check || exit 1
done
python -B docs/atg/futures_ledger.py "$F" "$K/register" --check
cmp docs/atg/futures_intervals.tsv "$K/register/grade/intervals.tsv"
M=$A/atg-memory.Vqv2L2c4
python -B docs/atg/memory_optima.py "$M" "$C" "$M/release/optima" --check
tmp=$(mktemp -d)
tar xzf "$K/larch3-d10-628-layers.tar.gz" -C "$tmp"
(cd "$tmp/d10-628-layers" && sha256sum --quiet -c SHA256SUMS && "$C" --script-mode submission --script verify.l3)
tar xzf "$K/larch3-d10-e3.tar.gz" -C "$tmp"
(cd "$tmp/d10-e3" && sha256sum --quiet -c SHA256SUMS)
python -B docs/atg/futures_layers.py "$tmp/d10-e3" "$C"
~~~
