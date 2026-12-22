# T17 · A blinded test of the d10 five-tip intervention

[Seed assignment](../tests/topology_family/t17_founder_seeds.txt) · [Frozen protocol](../tests/topology_family/t17_founder_protocol.txt) · [Forecast lock](A17-B17/t17-founders-lock.sha256) · [Research archive](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/founder/) · [Replay](../tests/topology_family/t17_founders.sh)

**The guarded hybrid captured 33 of 33 strict gains in the targeted intervention. Direct captured three.** On 144 unedited starts, price and direct already captured all 94 available points. The strongest new clue comes from a control. When the same five-tip clade had a different split, the historical triple beat every available three-edit route by two points on 33 of 33 starts. Two necessary moves were absent from the menu.

The unrestricted d10 interval remains **628–629**. These experiments test acquisition and steering in finite menus. They do not change a certificate.

## Acquisition

Start [18 de novo lineages](A17-B17/t17-founders-acquisition.tsv) by exact average linkage on named tip distances, with independent tie-breaking seeds 33101–33118. Take [18 warm draws](A17-B17/t17-founders-warm-acquisition.tsv), seeds 33119–33136, from the R21 witness. These share a historical source. All lineages use the same d10 alignment. Hold out the numeric seeds and complete named starting trees. The receiving clade and the historical triple are intentionally reused.

Run the pinned A15 single founder and the archived TBR donor until the first flat scan. De novo work was 403,505,028 single-founder units, 61,286,957 audit units and 582,826,975 TBR units over 520 complete scans. Ten lineages each selected one [two-ended change](A17-B17/t17-founders-two-ended.tsv). Lineage 33110 reached 629. The rest stopped at 630–632. All warm draws reached 629, using 22,493,846 single-founder, 7,197,031 audit and 20,637,923 TBR units over 18 scans. The archive retains all 988 parent observations, including repeated endpoints. Independent Sankoff replay covered all 880 distinct named topologies. The de novo history is also the input to a separate donor scheduling experiment.

## Three different questions

1. **Unedited starts.** Does a new choice improve the best paid score on actual optimization paths? Retain the entry, direct result, first successful TBR, middle successful TBR, trees five and one gains before the terminal, and the terminal for each de novo lineage. Add the warm terminal draws. This gives 144 unmodified starts.
2. **Blinded intervention.** Does the [T16 diagnostic](T16-founders.md) repeat on fresh backgrounds? Impose box 22 by the A15 procedure. The warm insertion is primary. Repeat on the de novo terminals as a separate transfer test. Retain the unmodified box-22 control, one insertion and two placebos when available. Regraft KC443520 above the four-tip clade KC443652, KX655516, OK349188 and OK349199 in the insertion arm. For the local placebo, choose a different target with minimum symmetric difference from those four tips. For the remote placebo, use a disjoint target matching displacement as closely as possible. Require unchanged score, box, priority count and exact inverse for all three changes.
3. **Fixed edits.** Independently of which actions each menu retained, what changes when the original A, B and C are available? After the lock, reprice all legal orders including shorter prefixes, even when omitted by the menu. A moves JF304925, JF304936 and JQ715677 above KC443586. B moves OK349188 above KC443520. C moves OK349199 above OK349188.

[Background generation](A17-B17/t17-founders-backgrounds.tsv) yielded all four arms for 18 de novo and 15 warm lineages. Keep the [three unmatched warm bases](A17-B17/t17-founders-ineligible.tsv) in the record. Their price would have remained 643, but the original 259- or 292-tip sister disappears on insertion. The named inverse required by the protocol is therefore unavailable. The background file groups these failures under `no-neutral-insertion`, which here means no qualifying reversible move. The local placebo is especially informative. It puts the same fifth tip above a three-tip child of the original four. This also forms the five-tip clade, with a different split immediately below it. The comparison separates presence of a clade from its specific production.

[Randomize the arm-to-slot mapping](../tests/topology_family/t17_founder_starts.py) within each lineage. Use one opaque identifier across the four anonymous slots to give them identical random menu seeds. Mask the assignment and all outcomes from the forecaster. The topology itself can reveal treatment. This is algorithmic blinding. The complete [assignment digest](A17-B17/t17-founders-assignment.sha256) precedes forecasting. Reuse the A15-only fit and the 17 T16 policies unchanged. Lock all five forecast files before any fresh third scan. SHA-256 of the outer lock is `4534e9c712df413134fea2f8e5b314cf2ea52f38b1e92caa225684b3171e8a93`.

The [paid prefix](../tests/topology_family/t16_founder_paid.py) buys 590 NNIs, six dormant checks and 414 pair attempts. Each policy then spends 22 probes on one chosen order and retains the best result including stop. The guarded hybrid uses the T16 ordered inclusion–exclusion estimate and requires a legal third action, pair cost within one point of the paid floor and a strictly improving estimate. Otherwise it delegates to direct ranking. Compare against exhaustive tails. For 279 menus the equal probe budget is 287,928 per policy, with different arithmetic costs. Cases from a common seed are correlated.

## Ordinary optimization paths

[All policy results](A17-B17/t17-founders-policies.tsv) · [Paired cases](A17-B17/t17-founders-cases.tsv) · [Forecast diagnostics](A17-B17/t17-founders-work.tsv)

The unedited menus contained **22 strict opportunities worth 94 points**. All 18 de novo entries offered gains, contributing 90 points. Two post-founder menus and two first TBR endpoints offered one more point each. From the middle through termination no third edit improved the paid floor. This is a limited 24-action test. TBR itself continued to find gains.

Price, direct, all four unshuffled A15 operators and both hybrids captured the full 94 points. The cycle correction found a gain in every informative menu but captured only 80 points. Shuffled incidence captured 84 points. Against direct, the guarded hybrid changed 71 prefixes, 57 intermediate trees and 13 recorded continuation witnesses with no retained score change. It predicted 80 strict improvements, with 58 false alarms including 12 proposals at 628 or better. The extrapolation is unsuitable as a score bound.

Each arm paid for 148,608 probes in the unedited panel. The guarded extrapolation additionally tested 318,507 legal third-action addresses across 42,163 legal ordered prefixes. The arithmetic work differs from direct even in a score tie.

## Blinded intervention results

The [complete order audit](A17-B17/t17-founders-motif.tsv) reveals **two distinct kinds of missed gain**. In the insertion arm all three historical actions survived the local menu. The guarded hybrid selected a successful prefix on all 33 starts. In the local placebo, the same five-tip clade carried a different split. The retained menu lost B and C in every case. The same three named SPRs remained legal, and their fixed order ABC beat the best available menu score by **two points in each of 33 cases**.

| Stratum and arm | Starts | Strict menu opportunities | Price or direct hits | Unguarded hybrid hits | Guarded hybrid hits | ABC beats menu optimum |
|---|---:|---:|---:|---:|---:|---:|
| Warm insertion, primary | 15 | 15 | 2 | 11 | 15 | 0 |
| De novo insertion | 18 | 18 | 1 | 10 | 18 | 0 |
| Base, including unmatched | 36 | 0 | 0 | 0 | 0 | 1 |
| Local placebo | 33 | 0 | 0 | 0 | 0 | 33 |
| Remote placebo | 33 | 0 | 0 | 0 | 0 | 1 |

Every strict menu opportunity in these five rows was worth one point. The 13 policies without extrapolation, including the spectral controls, matched direct on these cases. Guarded extrapolation and its hybrid both captured all 33. In the insertion arm AC already matches the paid floor. Going through AB costs one point above that floor, but ABC finishes one below it. ACB finishes two points worse than ABC. All 15 eligible warm insertions finish at 632 with ABC. The 18 de novo insertions finish at 632–635. These are deliberately perturbed starts.

In the local placebo the named AC beats the entire retained menu by one point, and ABC by two. The guarded estimator issued 22 false strict forecasts across those 33 menus. Missing actions make the estimator's job harder. For the bases and remote placebos, B was always absent, while A and C were present. In both of those arms the one exception was 33112, where a further point was available through the omitted B. The off-menu checks are retrospective uses of a fixed historical motif and receive no credit in the prospective policy comparison.

The [exhaustive replay](A17-B17/t17-founders-audit.tsv) used 2,097,846 probes, including 605,454 illegal attempts, 23,571,229 joins and 1,492,950 reference evaluations. Independent Sankoff checks covered 3,932 first-action outcomes and 809 additional selected or example outcomes after grouping by topology and price within each audit. All 837 persistence transitions still had zero rank. Neither that null result nor the score comparison tests a method that can add missing actions.

## A different event on actual search paths

A post-lock check found that **all ten** native two-ended moves in the first cohort had an identical named description. [Replay both orders](A17-B17/t17-founders-two-ended-paths.tsv), including the score at every prefix.

| Action | Description | Change in score |
|---|---|---:|
| X | Place KF938752 above KY634854 | 0 |
| Y | Place the three-tip clade KF938752, KY634854 and KC443366 above the clade AB796463, AB975983 and LC465295 | −1 |
| XY or YX | Both moves, same named endpoint | −2 |

X is neutral at the original address. Once Y is taken, X is worth one point. Both orders produce the identical native TBR witness. The same two-point opportunity was already available at the direct endpoint in all ten event lineages, before TBR began. The eight other lineages lacked that three-tip clade and had the KF938752 and KY634854 cherry already.

### Held transfer of the natural event

Freeze a [supplementary protocol](../tests/topology_family/t17_founder_transfer.txt) after examining cohort one and before accessing the separate 33201–33218 histories. Those histories had already been collected for a donor retention study. This is a held-label replication using existing trajectories. Use only the direct named clades. Predict the two-point response and a two-ended native selection of the same bundle within five TBR scans if both X and Y are legal. Otherwise predict no two-ended move. This prediction uses no score calculation or scan of alternative edits.

The [sealed predictions](A17-B17/t17-founders-transfer-predictions.tsv) selected 33212 and 33213. Both reproduced the exact four response values at their direct roots and the [later native selection](A17-B17/t17-founders-transfer-events.tsv) at zero-based steps 3 and 2. None of the other 16 selected this named bundle. Predicting **any** two-ended event was correct on [17 of 18](A17-B17/t17-founders-transfer.tsv). Lineage 33211 moved a 68-tip component at step 2, changing its sister from 84 to 10 tips and its singleton child from KU248426 to KJ753522. Only two positives support this result. The incidence fell from 10/18 to 2/18. A future acquisition policy could test one memorized joint move when its clades appear, while retaining general TBR scans for other events. The experiment did not measure saved scans or a better terminal price.

For this independent supplement, the [locked predictions](A17-B17/t17-founders-transfer.sha256) and execution use the separately acquired memory cohort.

```bash
tmp=$(mktemp -d)
bash tests/topology_family/t17_founder_transfer.sh ../ogi-phylo-results \
  ../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/memory "$tmp/run" "$tmp/report"
for file in "$tmp"/report/t17-founders-transfer*; do
  cmp "$file" "publication/A17-B17/${file##*/}"
done
```

## Searching for 628 with missing donor clades

A separate [search on the same 36 terminal trees](A17-B17/t17-founders-variation.tsv) treats a clade as observed when it occurs in any donor. That includes all singleton tips and the full root. A named split is determined by its two disjoint child spans.

- Pool all literal splits.
- Permit every split for which parent and both children were observed. They may have come from three different donors.
- As a separate control, add all individual rooted NNI proposals to the literal menus.
- Allow a missing span to connect two observations. Generate each union $T=A\cup B$ of disjoint observed spans and each difference $T=P\setminus C$ with $C$ observed strictly inside observed $P$. Intersect the tables on the **same named $T$**. For every match add both splits $T\to(A,B)$ and $P\to(T,C)$, and retain every observed split. This covers all single NNIs. It also permits previously unseen subtrees assembled from different donors. Several missing spans can occur on one path if observed spans separate them.

| Menu | Named splits | Chart joins | Best score | Distinct named trees at that score |
|---|---:|---:|---:|---:|
| Literal only | 2,871 | 6,563 | 629 | 1.099096 × 10⁵⁵ |
| All splits on observed clades | 5,643 | 22,267 | 629 | 1.063949 × 10⁷⁹ |
| Literal plus NNIs | 15,262 | 1,109,371 | 629 | 4.076791 × 10⁸⁵ |
| Including the missing spans | 67,380 | 13,622,171 | 629 | 4.548182 × 10⁹⁸ |

Use the [A15 response DP](../tests/topology_family/a15_founder_expand.py), keeping every tie at each clade and full Fitch profile, then the best roots with the reference edge. Joins omit construction of the span tables. The exploratory four-million-join cap stopped before the last chart completed. Repeating with 25 million allowed all four charts to finish. Replaying all 198,931 live productions across 19,852 states recovers the count and profiles. A serialized witness uses 91 splits absent from the NNI menu. Independent Sankoff replay verifies its 629 score.

How much of this count is attainable by pooling the second and third menus alone? The [intersection audit](A17-B17/t17-founders-overlap.tsv) recovers both complete counts from the expanded chart. Because all three prices agree and the raw split sets are nested in the expanded menu, restricting its minimizers to the union also gives the union menu optimum count. It gains 4.175052 × 10⁸⁸ trees by mixing the two menus beyond the 4.076792 × 10⁸⁵ already in either. Together those trees make up only **9.19 × 10⁻¹¹** of the expanded count.

The [independent polynomial recount](../tests/topology_family/t17_founder_inventory.py) multiplies the child polynomials and inserts one power of a variable for every split outside that union. Summing over alternatives is disjoint because each named binary tree determines its child split and responses. The [distribution](A17-B17/t17-founders-inventory.tsv) peaks at 23 such splits per tree, with mean 23.32 and maximum 87 under the uniform distribution on this finite family. This suggests experimenting with donor retention driven by newly completable span pairs. It does not show a better score. The comparison uses the same terminal donors in all arms and does not establish novelty relative to older campaigns' larger grammars.

## Next test

Try a small reserve of named SPRs suggested by another founder when a local clade persists but its split changes. Test legality and price the reserve against the original menu at matched probe and arithmetic costs. Hold out entire triples and receiving clades. The local placebo gives an explicit example where even a perfect ranker restricted to the original menu would miss a two-point improvement. The natural TBR example supplies a separate test of whether a remembered bundle can save scans before selection.

## Replay

The [driver](../tests/topology_family/t17_founders.sh) reads the sibling archive root and uses standard-library Python with the pinned A15 and historical TBR binaries. From the checkout, a short verification authenticates the assignment, all prediction inputs and decisions, all parent witnesses and the deterministic output [manifest](A17-B17/t17-founders.sha256).

```bash
f=../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/founder
manifest=$PWD/publication/A17-B17/t17-founders.sha256
python3 -B tests/topology_family/t17_founder_seal.py "$f" --check
(cd "$f" && sha256sum --quiet -c "$manifest")
```

To regenerate the panels, run

```bash
dest=$(mktemp -d)
bash tests/topology_family/t17_founders.sh ../ogi-phylo-results "$dest/run" "$dest/report" 3
for file in "$dest"/report/t17-founders*; do
  cmp "$file" "publication/A17-B17/${file##*/}"
done
```

Setting `T17_PARENTS="$f"` on the driver reuses the recorded parent paths after checking their pins. The published stages ran individually, with independent audits and overlapping work on a shared host. The complete shell wrapper was syntax-checked. A second full run from an empty directory has not been performed.
