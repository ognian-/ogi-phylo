# Forecasting delayed improvements and excluding d10 assignments

17 December 2026 · [Evidence and executables](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/README.md) · [Historical register](reversals_intervals.tsv) · [Previous work](futures_results.md)

**A d10 tree costing 628 would have to add at least four mutations at some sites and save at least five elsewhere, relative to the verified 629 tree.** Shared topology rules out the last three assignments at distance three. Fourteen cost vectors remain at distance four. The all-topology interval stays at **628–629**.

On fresh synthetic founders the better position changed with search horizon in six of 32 paired tests. Reconsidering a commitment helped one short-horizon predictor but harmed it on the longer trial. The most consistent joint improvement came from shortening eligible certificates. The original verifier accepted all 1,200 terminal attempts at their existing limits, up from 962. The solver keeps both new options off by default.

## Evidence standard

We [rechecked 223 earlier receipts and one new challenger](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/register/grade/receipts.tsv), matching observations, reference and objective. Each endpoint can keep its own owner. The [final installation](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/final-replay.tsv) independently reproduced all 18 distinct historical endpoint owners and the new receipt. All UA charges are zero. The objective allows free internal assignment on all topologies. Six exact optima replayed again. **No d1–d10 endpoint improved.**

| Dataset | Verified lower | Best verified tree | Gap |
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

## The shared topology supplies the missing contradiction

Define \(E=\sum_s \max(0,c_s-c_s^{629})\) for site costs of a putative 628 tree. This counts added mutations, with multiplicity. Physical edit distance is a separate quantity.

* **Native premises.** The new [v6 package](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/larch3-d10-628-e4.tar.gz) verifies 628–629 and 4,960 rows. It costs 9,812,993,508 work units. The earlier 6,876,122,513-unit receipt retains the record. Additional rows support the offline deductions below. Native replay alone establishes the interval.
* **Exact coverage.** The [enumerator](reversals_branch.md) reduces 667 sites to 220 possible positive excess coordinates by the paid rows in every leaf of the 627 exclusion. It traversed 100,290,905 four-increase multisets and 587,842,464 decrement prefixes. A separate linear discovery bank reduced 213 E4 assignments to 124. Fifteen projections removed another 66. The new native premises alone reproduced zero at E ≤ 2, three at E3 and 58 at E4.
* **Paths.** A tight unit projection forces a constant path between equal projected terminal words. Otherwise identifying equal words and deleting a positive cycle edge beats the verified projection floor. Paths forced to carry different letters at the same site are disjoint. Chaining such separations across sites proves that each E3 assignment requires twelve changes at site 543 where it allows eleven. The [portable argument](reversals_dual.md) checked all 198 pairwise separations against the previous archive. A separate [explicit reconstruction](reversals_signal.md) agrees. The [expanded package](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/larch3-d10-paths.tar.gz) reconstructs the anchor, verifies the new receipt, repeats enumeration and checks all 47 packings, eliminating those three plus 44 of 58 E4 vectors. Its [fresh extraction log](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/paths.log) lists the 14 remaining indices.
* **Disjunctions.** The [hidden-word checker](reversals_growth.md) handles local profiles that survive convex averaging. Six certificates removed 18 of 124 assignments, all already covered by the final linear rows. Counting overlaps matters. An unrestricted split search timed out after 496 nodes. A separate bounded walk found 6,085 E5–E8 vectors, of which 3,576 survived the expanded linear bank. Recombining 29 paths flagged 1,184 and hidden-word tests flagged 70, with 13 overlapping. These are exploratory filters on a selected sample. No completeness claim extends beyond E4.

The [physical search](reversals_signal.md) admitted a second TBR move up to score 630. None of 1,119,357,706 such second transitions from first neighbors through 632 allowed a common third cut for E3. Agreement forests ruled out all 109 tested E3 and E4 assignments in four moves from the 629 anchor even with unrestricted intermediate scores. Testing the most constrained component first reduced E3 join comparisons from 261,131,322 to 3,754,018. Small exhaustive tests agree with explicit surgery on all 105 six-tip unrooted topologies from two starting trees.

A [cross-index](reversals_targets.py) maps **all 14 survivors** into the earlier four-move screen. Thus a 628 realization at E4 would also require at least five TBR moves from this binary anchor. [Thirteen need savings at both sites 543 and 612](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/targets.tsv). The exception, index 57, needs savings at 39, 156, 171, 384 and 385. Among the [2,335 higher sampled survivors](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/motifs.tsv), 1,795 need both, 457 only 543, 78 only 612 and five neither. The walk starts near earlier candidates, so its proportions are a search heuristic. The coverage argument must keep all four cases.

## Which early alternatives pay later?

The [paid panel](reversals_panel.md) used 64 unseen base founders and 16 matched controls with four extra independently shuffled balanced DNA columns. It bought all four schedules and a TBR-only control at 56M per route, then repeated at 88M on 16 matched pairs. The two physical positions start with two jobs apiece and contribute productions to one grammar. We compare committing, returning to the other cursor and continuing the incumbent alone. The following tree and verified-lower sums concern the **64 short base founders**. The brackets are unadjusted paired 95% resampling intervals for savings over TBR24. Equal caps allow different actual costs.

| Rule with ordinary proofs | Tree | Lower | Work, billions | Saving |
|---|---:|---:|---:|---:|
| TBR24 alone | 18,843 | 13,198 | 2.858 | 0 |
| Cheaper after probes | 18,829 | 13,197 | 2.893 | 14 [−31, 56] |
| Price and recent gains | 18,815 | 13,197 | 2.905 | 28 [−24, 80] |
| Full linear forecast with review | 18,812 | 13,197 | 2.959 | 31 [−19, 80] |
| Paired-site spectral correction | 18,808 | 13,198 | 2.926 | 35 [−15, 86] |
| Four greedy NNI steps | 18,805 | 13,197 | 2.914 | 38 [−7, 85] |
| Exploratory return above chart | 18,803 | 13,198 | 2.942 | 40 [−5, 88] |

**Admission and review are separate decisions.** The [opening experiment](reversals_steer.md) trained on 128 older pairs. A profit quota earned 11 [−20, 38] and the old survival quota 14 [−3, 34] over TBR24. Neither establishes selective buying. The native `--cursor-review` option rescored the latest paid two-job measurements. The primary price-and-gains model never changed its choice. The full model's nine changes saved ten [1, 22] over its own commitment on short base. On long base it lost one and on long four-state it lost 21. Across both horizons a switch never beat both fixed continuations on any one founder.

**Horizon explains real reversals.** All 32 paired cases had the same probes. Both commitments matched through job eight by witness and grammar hashes on 24. Three of the six strict reversals occurred even within those 24. On four-state test-004 a 357–347 short result became 340–347. At 88M, cheaper-then-stay earned 23 over TBR32 on base and 27 on four-state, spending 107M and 125M more. At matched actual spend the differences were +26 and −2. The long trial used 32 TBR jobs after a pre-dispatch amendment to respect the installed round limit.

**The temporal operator had useful components.** The [operator](reversals_race.md) transports incidence of introduced, displaced and reused joins through each physical history and the published chart. Its paired-site kernel counts co-charges at the same join before aggregation. Against current price the pair-only residual earned 21, direct counts 18, greedy 24 and the combined spectrum one. Reversed time earned six and a shuffled fit 16. The combined stress gain of 23 also trailed reversed time at 25. Directional advantage is unestablished. Long transfer used cached votes and a cold diagnostic exceeded the reserve. For 128 base commitments, keeping the already published price explained 61 of 63 points of chart advantage over final local prices. Predicting nonnegative improvement beyond that published incumbent gained only two [−4, 10] over greedy. This was designed after examining errors.

**Execution matters.** A long run exposed a [regional planner](../../src/larch3_plateau.cpp) using the chart winner's geometry for a different cursor. We fixed the basis, retained the failed dispatch, reran all 160 long controls and added a [regression](../../tests/topology_certify/cursor_cli.py). The short dual controls made no regional calls. On the final release, all 224 native local and full forecasts reproduced the selected forced histories and terminal source and witness bytes. The [CLI](../../README.public.md) and [replay helper](../../tools/larch3_joint_replay.py) describe and check the new options.

## Proof work in the joint budget

[Native compact emission](reversals_compact.md) omits dependent banks only under strict independent v2 support. Full evidence remains the fallback before verification. A failure earns no automatic retry. We reproduced the 64 previous reductions and ran a [new paired study](reversals_retry.md) on all 400 short trajectories. Of 1,200 terminal receipts, 359 were shortened and 841 retained. The old verifier accepted all 1,200, recovering 238. Verification work fell 36.2% and total work fell 1.1%. Total cost rose on 63 routes. There is no wall-time claim. Base lower sums increased by 272 on every plan, concentrated on nine founders. Four-state gained 66 on two. The gains across plans share subjects.

TBR24 with compact emission gave 18,843 over 13,470 at 2.820B. The exploratory greedy selection gave 18,805 over 13,469 at 2.879B. Live native full review with compact proofs gave 18,812 over 13,469 at 2.923B. No tree changed between the ordinary and compact versions of a forced policy. More usable evidence under a cap improved these retained lower bounds.

## Recommended next experiments

1. **Forecast remaining return.** Freeze a nonnegative estimate of improvement over the best published chart at several remaining work budgets. Separate the probability of any breakthrough from its size. Fit on repeated paid prefixes and test on new founder families with a fixed horizon grid. Use fixed greedy, price, price-and-gains and a no-purchase incumbent as controls. Audit matched actual spend as well as caps. Compare paying for another slice, switching and stopping.
2. **Follow complementary joins.** Predict which presently displaced joins reappear in a later improving derivation. Preserve cursor, time, site-pair and shared-chart identities. Evaluate directed residuals against reversed time, shuffle, direct counts and physical lookahead. Score new verified gains missed by greedy, harm, cold cost and memory separately. Permit additional geometry only when a failure analysis identifies an observable distinction.
3. **Turn packing into a reusable proof.** Emit the support IDs, equality chains, separating coordinates and endpoint pairs as a checkable witness. For d disjoint paths forced at site j by tight supports with integer slacks, the absolute cost at j plus \((d-f_j)\) times the sum of those slacks is at least d, where \(f_j\) is the singleton floor and \(d>f_j\). With zero slack the paths pay. Otherwise one integer slack plus the floor suffices. Minimize the supports and test conditional versions on 543 and 612 jointly. Branch separately on index 57. Use forced separation of like-letter components and shared hidden-word completions to strengthen the path test. Continue unrestricted search with independently replayable leaves.
4. **Reduce repeated proof work.** Share verified projection calculations by exact input identity, test mixed proof formats, ties, stale guides and failing allowances, and measure native conditional proof work against the existing strongest owner. Preserve full fallback and independent replay. Only a verified endpoint change updates the register.

## Verification

119 public tests passed including an isolated rerun of `TopologyCertify_Realize` after a timeout, along with 107 development certification tests and 595 Python tests across 14 suites. The two affected CLI tests passed in both final builds. The [joint audit](reversals_validate.py) reconciled [1,501 calls](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/ledgers.json). Use the archived paths for the full check. The package checks need only the checkout, indicated tarballs, matching executable and numerical environment with a C++20 compiler.

~~~sh
set -e
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
F=$A/atg-reversals.kWiz1OWq
K=$F/release
C=$K/final/bin/larch3
sha256sum --quiet -c "$K/CODE.sha256"
(cd "$F" && sha256sum --quiet -c release/EVIDENCE.sha256)
for s in reversals futures stitches repairs turns cursors alternatives preserve bundles foundry active memory reach violation
do
  python -B -m unittest discover -s docs/atg -p "$s*test*.py"
done
for s in validate replay signal_grade targets
do
  python -B "docs/atg/reversals_$s.py" "$F" --check
done
python -B docs/atg/reversals_ledger.py "$F" "$K/register" --check
cmp docs/atg/reversals_intervals.tsv "$K/register/grade/intervals.tsv"
M=$A/atg-memory.Vqv2L2c4
python -B docs/atg/memory_optima.py "$M" "$C" "$M/release/optima" --check
bash docs/atg/reversals_kit.sh "$F" | cmp - "$K/larch3-d10-paths.tar.gz"
tmp=$(mktemp -d)
tar xzf "$K/larch3-d10-628-e4.tar.gz" -C "$tmp"
(cd "$tmp/d10-628-e4" && sha256sum --quiet -c SHA256SUMS && "$C" --script-mode submission --script verify.l3)
tar xzf "$K/larch3-d10-paths.tar.gz" -C "$tmp"
(cd "$tmp/d10-paths" && sha256sum --quiet -c SHA256SUMS)
python -B docs/atg/reversals_layers.py "$tmp/d10-paths" "$C"
tar xzf "$A/atg-futures.nXwQj86H/release/larch3-d10-e3.tar.gz" -C "$tmp"
(cd "$tmp/d10-e3" && sha256sum --quiet -c SHA256SUMS)
python -B docs/atg/reversals_dual_verify.py "$tmp/d10-e3" "$C"
~~~
