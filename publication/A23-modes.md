# A23 · Forecasting residual triple conflicts on d10

**The first purchase changes what is worth forecasting.** A projected spectral score retrieved 344 violations after a common 16-slot purchase, ahead of the direct residual score at 306 and the best of 15 within-band shuffles at 318. The same methods found 2,396 and 2,402 violations before that purchase. The gain concentrated on the heaviest children of the selected parents. On their siblings the spectral score found 204 versus 208.

The strongest certification result comes from a second question. Can three pairwise-compatible events have *overlapping projections at all three vertices* and still lack a joint realization? They can. Both exact oracles below found 12,166 such violations across 66 of 88 addresses after the previous disjoint-support test reached a fixed point.

## What was locked

The [protocol](../tests/topology_family/a23_modes_protocol.txt) and [input manifest](A23-B23/d10-modes-seal.sha256) were frozen at 18:53:26 UTC before wave 14 exposed descendants. The inputs were the 96 heaviest explicit addresses on the wave-13 ledger, the 6,007-row feasible points, and the same parent relaxations with every indexed pair conflict enforced. The base relaxation excluded parent 84 and the pair relaxation excluded seven parents, including 84. Each of these seven retained an explicit empty order for every method. A surviving parent, 39, had no violated matched candidate and used a zero-length prefix.

The shared index is a single option of a tight event. For each event, restrict its possible projected trees by the signed address. If two neighboring events project to disjoint nonempty subsets of the same center's options, and each binary pair is realizable, at least one of the three event costs must exceed its floor. A valid inequality adds one to the sum of those floors, retaining repeated site coefficients. The exact verifier independently checks the three binary projections and the absence of a full join on each paid row. The ranking influences which verified inequalities are offered.

The two parent views required 7,058,244 and 6,034,581 directed support scans respectively. Across the 89 pair-open parents, 50,265 violated original candidates and 26,351 violated matched candidates made 57,156 distinct address/triple pairs. The [archive](../../ogi-phylo-results/larch3-A23-B23.7YViPMG3/modes/) contains both orders and per-view costs. There are eight primary methods and 17 additional controls. Each has 32 slots or fewer if candidates run out. The original direct, primal, shuffle and spectral methods reproduce [A21's operator](A21-modes.md) on the original point. Matched direct uses the same direct rule on the pair point.

For the other three primary methods, take the first 16 matched direct rows, then fill the remaining slots from the union of both banks excluding duplicates. Normalize each triple's site coefficients to unit Euclidean norm. Let \(p,q\) be positive parts of its two deficits, \(c\) its maximum single-row capacity and \(L\) the A21 normalized loss of common support. Set

\[
 b=c(1+L)\big[0.20p+0.65q+0.15(q-p)_+\big]/2.
\]

The direct residual policy greedily maximizes \(b(1-0.8\rho)\), where \(\rho\) is the highest cosine with any already selected load. This includes the common prefix. For the spectral correction let \(F\) stack those prefix loads and \(X\) stack the remaining rows. Compute

\[
 Z=X-XF^\top(FF^\top)^+F,\qquad
 C=Z^\top\operatorname{diag}\big(c(0.1+p+q+|p-q|)\big)Z.
\]

Each score is the squared projection of its row of \(Z\) onto the first four positive eigendirections of \(C\), extending a tie at the cutoff. Regress the energy on the direct features, prefix overlap and remaining squared norm within a parent. Scale the residual by its standard deviation floored at 0.05, clip to ±2 and multiply \(b\) by one plus a quarter of that result. The shuffled policy permutes this correction in roughly 64-row bands of the initial direct order. Fourteen additional permutations, an unprojected operator, a policy omitting the historical deficit, and a policy ignoring prefix overlap were also sealed. The two views of a parent are different relaxations. The temporal holdout comes from the later branch and price decisions.

## Held residual response

The [independent price study](A23-forecast.md) preserved one heaviest surviving wave-14 child per represented parent plus all other children separately. All-pair controls excluded 11 of 93 representatives and 11 of 56 siblings. The matched prefix excluded a further 25 and 5. For the 57 and 40 remaining addresses the table measures suffix hits at the newly feasible point, counting dead and redundant offers against the slot budget. Deficit is summed over selected violated rows on the scale of a single one-unit charge.

| Suffix | Representative hits | Deficit | Sibling hits | Deficit |
|---|---:|---:|---:|---:|
| Matched static | 96 | 48.16 | 73 | 21.88 |
| Ignore prefix overlap | 224 | 107.60 | 134 | 53.92 |
| Omit historical deficit | 297 | 142.35 | 217 | 74.30 |
| Direct residual | 306 | 147.29 | 208 | 75.88 |
| Unprojected spectrum | 293 | 137.36 | 182 | 61.11 |
| Projected spectrum | **344** | **171.14** | 204 | **78.43** |
| Primary shuffle | 304 | 148.52 | 206 | 77.95 |

The projected correction captured 256 representative hits beyond both direct top-32 menus, versus 220 for residual direct. Distinct addresses hit were 42 and 43 respectively. The hit difference favored projection on 21 addresses, opposed it on nine, and tied on 27. The descriptive two-sided sign test gives 0.043 by address but 0.453 after clustering the same differences in ten boxes. Sibling and representative addresses share ancestors. The evidence supports testing the conditional representation again and leaves generalization unresolved.

[All effects](A23-B23/d10-modes-impact.tsv) · [Paired contrasts and nulls](A23-B23/d10-modes-contrasts.tsv) · [Individual transitions](A23-B23/d10-modes-changes.tsv)

## Did the spectral decisions prove anything additional?

On the 82 pair-feasible representatives the direct menus excluded 24 and 26 separately, 27 jointly. Residual direct excluded 30, residual spectral 31 and the primary shuffle 31. Three of the 15 shuffles reached 31. All three ablations reached 30. The full two-view parent bank stopped at 31 too. On the 45 pair-feasible siblings each residual policy excluded seven and the full bank excluded eight. This includes an extra sibling of 78 beyond even the pool of all 25 methods. A policy seeing the new prefix point and reranking surviving inherited rows by updated deficit, capacity and support also reached 31 on representatives. That comparison has later information.

Five residual spectral wins beyond both direct policies have a two-row inclusion-minimal certificate apiece. Removing each row separately and looking for a new price determines whether it is also necessary within the entire offered menu. Only two rows were individually necessary in those full lists.

* At representative 75, the key row was \((3774,5972,5987)\), ranked 28 by spectral and 17 by shuffle. The residual direct feasible point satisfies all other 31 spectral offers and violates this one by exactly 363,240,341 billionths. Its signed spectral adjustment saturated at +2. This suggests that the successful correction opened a place for a persistent constraint. The same slot was reachable by several random corrections.
* At the sibling of 74, \((3764,5710,5972)\) was ranked 17 by both residual methods. A fresh exact point with this one row dropped violates it by 557,930,116 billionths.

A different set of three paid rows sufficed at the additional sibling of 78. None was individually necessary among all 1,689 live offers. Inclusion-minimality only means that every proper subset of the displayed proof fails on the same pair relaxation. It does not characterize all alternatives.

[Exact policy results](A23-B23/d10-modes-exact.tsv) · [Exceptional addresses](A23-B23/d10-modes-exceptional.tsv) · [Small certificates](A23-B23/d10-modes-sparse.tsv) · [Removal witnesses](A23-B23/d10-modes-necessity.tsv)

## Satisfied rows can become valuable

Across representatives surviving the prefix, 5,710 violations persisted, 9,366 disappeared and 1,539 appeared in the inherited bank. The two residual policies reached **zero** of those newly activated rows. Their hits all came from persistence. A static ranking strongly weighted by initial deficit can entirely miss the other mechanism.

In roughly 64-row bands of the initial direct ranking, the pooled AUC for newly activated rows among child-pair-satisfied candidates was 0.645 for projected energy and 0.511 for direct. Among siblings the values were 0.617 and 0.530. A secondary [dormant screen](../tests/topology_family/a23_modes_dormant.txt) was specified after the representative diagnostics, while sibling prices were being computed and before inspecting those outcomes. Conditioning on the observed child pair point, it reserved 16 offers entirely for satisfied rows. At the 38 eligible siblings energy found 65 activations versus 47 for direct and 60 for closest-to-violation. Random selections ranged from 49 to 67. The combined rank reached 63 and its ablation without energy reached 73. The wider bank is worth studying, but these results give no stable reason to prefer that combination.

[Rank diagnostics](A23-B23/d10-modes-auc.tsv) · [Dormant screen](A23-B23/d10-modes-dormant.tsv) · [Controls](A23-B23/d10-modes-dormant-tests.tsv)

## Exhausting the available triple inequalities

The following searches were exploratory. They used child witnesses and larger budgets after grading the precommitted 32-slot policies. Start from the 149 signed descendants in this cohort. Pair separation removes 22. Pooling every primary method removes another 38, and taking every available inherited candidate removes one more. That leaves 88 feasible addresses.

1. Reopen each of these 88 addresses at its last witness. Repeatedly price every new disjoint-hub violation while retaining the entire previous menu and separating all pairs. Eleven addresses needed a new model and 1,043 charges were added. All 88 reached a feasible fixed point. [Hub audit](A23-B23/d10-modes-fresh.tsv)
2. At these fixed points consider a graph whose vertices are currently low-slack events. Join two vertices when at least one pair of their options conflicts. If two vertices have **no edge**, every combination of their options is usable. An empty triple join containing that pair would require disjoint projections at the third vertex. That would already have been found. Every remaining violated triple must therefore be a triangle of the graph with sum of slacks below one.
3. The [Python graph oracle](../tests/topology_family/a23_modes_cycles.py) counted 10,379,359 such triangles, immediately resolved those with a compatible trio of first options, and checked the remaining 9,138,916 by exact joins. It found 12,166 violations in 66 addresses. A [standalone C++20 oracle](../tests/topology_family/a23_modes_triangles.cpp) independently swept all 875,247,059 slack-eligible triples at the same points with integer arithmetic and option incompatibility masks. Its sorted violations agreed byte for byte. The two paths share the event catalog and signed filtering. [Compatibility graphs](A23-B23/d10-modes-cycles.tsv)
4. Reprice with the newly found triples and repeat the complete sweep. **Eight additional addresses were excluded at 628**, five representatives and three siblings. All eight were excluded at the first new price. Among the 80 surviving witnesses, 22 required no new model, 53 required one and five required two. No address reached the six-query cap. Across all passes there were 1,519,241,990 candidate triples, 12,948 new rows, 71 models and 38,579 pivots. [Exact separation](A23-B23/d10-modes-hidden.tsv) · [Acquisition and price work](A23-B23/d10-modes-work.tsv)

Together the full parent bank and the complete join search add [nine signed exclusions](A23-B23/d10-modes-new-excluded.tsv) beyond the eight-policy study. [Explicit masses](A23-B23/d10-modes-frontier.tsv) precede other interventions and may overlap them. Use set union on signed addresses during global assembly.

The 80 surviving points are an exact limit of this relaxation. Each satisfies every indexed pair row and every one-unit empty-join triple over these 2,578 events. A dead event or incompatible pair already implies its corresponding triple inequality. All other candidates with slack at least one already satisfy the inequality. A point satisfying the whole row family at cost at most 628 precludes any linear combination of those rows proving a strict bound there. This does not imply a realizable tree or a global lower bound of 629.

The natural follow-up is to keep the third edge relation in the representation itself. For pair compatibility matrices \(R_{ij}\), a simultaneous choice corresponds to a nonzero diagonal entry of \(R_{ij}R_{jk}R_{ki}\) under Boolean multiplication. The shared-index test can overlook a cycle of incompatible **choices** even when every projected support overlaps. A future holdout can factor these relations, forecast which obstructed cycles will still matter after repricing, and compare with the exact triangle separator above. At the 80 feasible points, look instead for a larger joint debit, a new projected event, an integer restriction or a branching decision.

## Replay

The [driver](../tests/topology_family/a23_modes.sh) is a research harness. The native application is unchanged. Use Python with NumPy 2.5.5 to match the acquisition, a C++20 compiler and the archived inputs. Let \(W\) contain the A23 proof and forecast directories and the calibrated modes receipts. To repeat the acquisition prospectively, run the seal before generating wave 14. For a retrospective replay the seal reads only the two parent inputs, historical catalogs, signed ledger and selected code.

```bash
data=$(realpath ../ogi-phylo-results)
W=$data/larch3-A23-B23.7YViPMG3
out=$(mktemp -d)
driver=tests/topology_family/a23_modes.sh
for stage in seal check aux siblings grade dormant fresh cycles hidden need report; do
    "$driver" "$stage" "$data" "$W" "$out" || exit 1
done
cmp "$W/modes/seal.sha256" "$out/seal.sha256"
cmp "$W/modes/report.sha256" "$out/report.sha256"
pins=$(realpath publication/A23-B23/d10-modes-report.sha256)
(cd "$W" && sha256sum --check "$pins")
```

The [primary prices](A23-forecast.md) and their replay are prerequisites. By default the supplemental stages read archived proposed prices, recheck all new fits, classify exact transferred decisions and rebuild summaries. Set `A23_REFIT=1` for fresh proposals using the same SciPy environment as the primary study. A different solver can change a feasible point and therefore the next query. The [seal](A23-B23/d10-modes-seal.sha256) covers the original two-view inputs and orders. The [result manifest](A23-B23/d10-modes-report.sha256) covers derived evidence. Fresh generation verified the proposed prices as it ran. Reranking from the two extracted parent views reproduced the seal exactly. The standalone tests passed 384 signed support comparisons, 102 exhaustive small joins including the parity example, and controls for tied eigenspaces, repeated site coefficients, empty menus and short prefixes. A second full campaign was not run.
