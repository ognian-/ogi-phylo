# Complementary productions, paid forecasting and integer certification

**d10 advances from 622–629 to 624–629.** The previous release verifies the new 142-row certificate. The new native verifier also checks a six-leaf branching proof using an earlier collection of constraints. Six optima stay closed. The best known trees are unchanged.

The [previous experiments](foundry_results.md#next-experiments) asked when combinations become useful even though their components look exhausted. On both sides a single shared object matters. The optimizer needs a complete derivation taking all requested productions. The certifier needs to rule out every assignment that could pay for a cheaper tree. Temporal selection needs the futures of competing offers on the same founder. We used the shared-index idea from the [ATG research program](shared-topology.md) to design the experiments. The validity of the bounds comes from the parsimony inequalities, integrality and independent exact replay.

[Verified intervals](bundles_intervals.tsv) · [Conventional d10 kit](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/larch3-d10-624.tar.gz) · [Split d10 kit](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/larch3-d10-624-split.tar.gz) · [Kit checksums](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/KIT.sha256) · [Experiment archive](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/)

## Global register and historical optimizer trials

We reissued all 123 [previous receipts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/complete/grade/receipts.tsv) and appended six d10 v5 proofs. The [129 receipts](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/complete/grade/receipts.tsv) preserve the old prefix byte for byte. The [separate checks](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/kits/receipts.tsv) include three v6 proofs. We replayed the six [optimum kits](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/optima.log) as well. Each comparison pins the observations, reference and scoring, including the reference edge. A fresh trajectory can trail a historical result. Only a strictly better verified endpoint moves the register.

| Dataset | Prior global LB | Global LB | Verified tree | Gap | Fresh start | Paired admission | Control job 4 | Pair job 4 | Work M, control / pair |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| d1 | 11,015 | 11,015 | 11,870 | 855 | 12,533 | 12,533 | 12,374 | 12,374 | 103.8 / 250.6 |
| d2 | 493 | 493 | 493 | 0 | 503 | 503 | 496 | 496 | 10.9 / 18.6 |
| d3 | 7,938 | 7,938 | 9,364 | 1,426 | 9,415 | 9,415 | 9,405 | 9,405 | 94.8 / 343.0 |
| d4 | 11,044 | 11,044 | 14,229 | 3,185 | 14,513 | 14,510 | 14,502 | **14,495** | 117.5 / 363.4 |
| d5 | 392 | 392 | 392 | 0 | 400 | 400 | 394 | 394 | 8.8 / 18.7 |
| d6 | 853 | 853 | 853 | 0 | 865 | 864 | 853 | 853 | 23.9 / 33.9 |
| d7 | 4,247 | 4,247 | 4,247 | 0 | 4,291 | 4,290 | 4,262 | **4,261** | 50.6 / 97.3 |
| d8 | 2,217 | 2,217 | 2,217 | 0 | 2,311 | 2,311 | 2,220 | 2,220 | 26.0 / 43.4 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 1,809 | 1,809 | 1,809 | 1,809 | 16.1 / 24.8 |
| d10 | 622 | **624** | 629 | 5 | 644 | 644 | 632 | 632 | 22.3 / 32.7 |

The [20 native runs](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/history/scores.tsv) cross the previous early 5M path schedule with paired admission. Each starts from the original DAG. For the pair we supplied the archived pre-search witness as a TREE donor after checking byte equality to each fresh bootstrap witness. Larch3 made its companion by switching each disjoint rooted triplet. Two slices of two jobs used identical search settings, seed 788039 and a 3M proof allowance. All 20 outputs passed independent replay. The short runs produced the same lower endpoints in each arm, with no verified lower endpoint on d1 or d4 within that allowance.

This exploratory construction saved eight points at four jobs. It cost 1,226.43M versus 474.77M native units including 559.32M in coordination. The calculation charges profile work, the cumulative chart, trace, producer, membership and publication counters, proof production and verification. It excludes external replay. Equal jobs do not imply equal work. A better first tree and selective perturbations are important for scaling.

## A · Which combinations are worth pricing?

[Physical label experiments](bundles_paired.md) · [Delayed joint pricing](bundles_probe.md) · [Threshold minimax and hard LP controls](bundles_cap.md)

The new native `joint --shared-grammar --coordinate-donors shared` jointly labels two supplied trees along matching ancestral partitions. The `complement` mode builds a companion from one. The DP charges each matched transition twice, independently prices subtrees after disagreement and checks both files on readback. The physical node identities can expose new combinations in the DAG. Subsequent ancestral state choices remain free. See [public usage](../../README.public.md#keep-a-shared-grammar).

* On 64 fresh synthetic founders, sharing labels on the same donor topologies improved admission from 20,286 to 20,024 and two-job totals from 19,112 to 18,961. A sparse exact mask search cut the additional literal cost of sharing from 482 to 173 while preserving admission. It gave up 19 points by job two. Different choices among tied admission topologies account for 18. On another founder an identical initial witness led to different later scores because the remaining productions differed.
* After two jobs, an absence-mask DP over physical edges certified the cached minimum for all 1,360 ordinary offers. Both strict delayed improvements required the pair. They saved 17 and five at job eight. Twelve sampled exhausted pairs stayed tied. On 46 deliberately constructed challenges a new derivation required both donors and the later grammar. A one-letter discrepancy in an internal label removed all 46 gains at unchanged literal cost. In eight paid challenges a 24-point admission advantage reversed to an 11-point loss by job eight. Cache validity and long-term value are separate questions.
* On expanded d10 the 54 individually useful rows in a retrospective menu gave 621.823 together. The other 76 gave 621.727 together. Combining both gave 622.024. An adversarial fit at the next integer produced a verified 623 directly. Exact deletion witnesses show why all 41 additions in a pruned hard fit are needed with those 143 parent rows held fixed. Twenty-three had no individual gain. Iterative singleton repricing also crossed 622 here. It stalled on d7 until jointly priced rows entered. The [eight-state comparison](bundles_cap.md#eight-saved-starting-states) includes both failures and cheaper full LP controls.

## B · How much is a second future worth?

[Locked forecasts and 30 exploratory decompositions](bundles_clock.md) · [Four openings, matched single-arm controls and proof retention](bundles_panel.md)

The fresh set used seed 7719321. Forecasts were trained on 306 earlier trajectories and locked before extending the new two-job prefixes. The four openings used no donor, compensation, independent labels or coordinated labels. We bought all four prefixes, then continued the leader and one challenger to job eight each. The 20 paid jobs include both discarded openings. The resulting comparison uses recorded publication checkpoints. It is an offline schedule on native executions. Donor planning and model fitting remain research code.

| Policy | Jobs per founder | Final total | At 256M native | At 256M with estimated planning |
|---|---:|---:|---:|---:|
| Compensation only | 20 | 18,701 | 18,828 | 18,843 |
| Shared only | 20 | 18,668 | 18,762 | 18,774 |
| Four starts, leader only | 14 | 18,603 | 18,764 | 19,291 |
| Leader and price | 20 | 18,543 | 18,719 | 19,250 |
| Leader and random | 20 | 18,542 | 18,717 | 19,248 |
| Leader and DMD | 20 | 18,544 | 18,719 | 19,250 |
| Leader and verified gain | 20 | 18,539 | 18,715 | 19,244 |
| Leader and spectral | 20 | **18,535** | **18,712** | 19,243 |

At completion the spectral choice saved 68 [33, 111] versus the leader alone and eight [−3, 21] versus price using paired founder resampling. At 256M it saved seven [0, 19] versus price on only two founders. Four founders losing their first publication explain 527 of the 531 points lost to estimated planning cost. Buying shared labels first in one retrospective order reduced 19,243 to 18,734. The conversion of Python time into native units is approximate. Both order and any learned policy need fresh confirmation.

An exact pair kernel improved challenger ordering over linear ridge on identical features (.722 versus .661), yet saved 52 versus 55 at 256M. A residual kernel reached .728 and saved 75 at unrestricted completion. Mean trajectories severely underpredicted the marginal value of a challenger. Sampling unrelated branches overpredicted it. We should preserve paired futures and ask whether the challenger beats the incumbent before the next affordable publication.

Across 1,536 continuation calls the audit checked 5,120 jobs, 4,480 publications and 2,031 proof records. Spectral and price each gained 22 lower-bound units on 60 initially covered founders. Three discarded spectral prefixes supplied otherwise missing proof owners. Keeping verified proof files independently of surviving search arms is consequential.

## C · How d10 reached 624

[Network screening](bundles_screen.md) · [Metric-guided growth](bundles_connect.md) · [Integer branching](bundles_integer.md)

1. Native `--screen-networks` tested co-occurrence of contacts and a four-component median condition. On the d10 development bank it recovered 598 of 610 exact upgrades in 704 probes. Network work fell from 11.296B to 1.355B including the screen. Low-slack direct prefixes bracketing that work found zero. These upgrades did not exclude the tested 623 assignments. Exact probes and independent recipe replay remain mandatory.
2. Pricing component distances *during growth* changed which supports survived. Refit against successive integer challengers gave a direct charge of 1,246,096,337,671 / 2,000,000,000 on 142 primitives, no rounded cuts. Its ceiling is 624. A later packing reached 623.4999997734 with one cut. The conventional kit uses the shorter route with no cuts. The [previous verifier](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/old.log) accepted it.
3. Version 6 checks an exhaustive binary partition of the excess variables. Every leaf combines established integer rows and charges the worst signed residual over its entire inherited box. The former 251,741-row bank already excluded cost 622 in six leaves. The 308,180-row W4 bank excluded 623 in six leaves. Both W4 and the larger Z bank admit a rigorously checked assignment at 624. That fixes their finite relaxation optima. These assignments carry no tree witness. The later Q1 bank excludes the Z assignment on four rows and remains unresolved at 624. A numerical value around 623.52 cannot certify 625.

## Next experiments

1. **Start from a payable witness.** Lock a shared-first order on new founders. Buy another opening only when its forecast improvement over the best affordable continuation justifies its full cost. Preserve all proof owners. Compare the native constructor, a single static schedule, price, linear ridge and a residual spectral model using the same inputs and publication limits.
2. **Control what survives a tie.** Fix the chosen tree, vary shared labels and maximize useful remaining choices under the same literal debt. Use the absence-mask DP to reprice only newly possible derivations. Measure future gains separately from cache hits and score ties.
3. **Target the 624 replacements.** Reuse dual support across Q1 branch nodes, generate metric projections against several distinct survivors and prioritize rows active in multiple difficult leaves. Compare next-integer minimax, singleton closure and full LP separation. Require either a complete exact exclusion or a checked replacement before declaring the 624 question settled.

## Recheck

The public and development builds use native revision `41a7345`. The [public tests](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/final-public.log) and [development certification tests](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/final-dev.log) include the paired CLI, network caps, signed residual arithmetic, malformed proof trees and interrupted verification. The linked studies contain individual generation recipes.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
R=$A/atg-bundles.I7Sm4FPE
F=$R/release
L=$F/install/bin/larch3
python -B -m unittest discover -s docs/atg -p 'bundles*test*.py'
python -B docs/atg/bundles_history.py "$L" "$A/atg-foundry.uqqJNBeF" "$R/history" --check
python -B docs/atg/bundles_ledger.py "$A" "$L" "$F/complete" --check
python -B docs/atg/bundles_kits.py "$R" "$L" "$F/kits" --check
(cd "$F" && sha256sum --quiet -c KIT.sha256)
~~~

For standalone verification, extract either kit in a new directory. Inside its extracted folder run `sha256sum --quiet -c SHA256SUMS` and `larch3 --script-mode submission --script verify.l3`. Require verified status with lower 624, upper 629 and UA zero. The split kit needs a verifier with v6 support.
