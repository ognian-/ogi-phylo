# d10 at the 628 barrier

The verified interval remains **628–629**. We tested the 1,226 distinct site assignments that survived [the previous study](turns_branch.md). Of these, 1,038 come from 24 origins with the same 45 possible one-site repairs. On the combined bank every assignment from that family failed. **Twelve** other old assignments survived. Enumerating all one-transfer neighbors of those twelve yielded **48 more** distinct site assignments at cost 628. All 60 are in `branch/last.points`. They are obstructions to certifying 629 with this finite system alone. Realizability as trees is unknown.

## Cumulative pricing

Every stage keeps all earlier inequalities and original coordinates. We canonicalize duplicate offers by unordered operands and debit for ordinary pairs and triples. For center rows only the two partners are interchangeable. Shared sites count at full multiplicity. Coverage uses exact integer slacks checked against the parent matrix and each added batch. The LP column is a numerical diagnostic. Menus are adaptive and batch sizes differ.

| Bank | Rows | Fitted LP | Survive | From 24 × 45 |
|---|---:|---:|---:|---:|
| Previous pass6 | 1,054,484 | 626.456772 | 1,226 | 1,038 |
| pair | 1,055,361 | 626.463318 | 285 | 178 |
| mixed | 1,064,521 | 626.463318 | 278 | 178 |
| core | 1,077,571 | 626.471181 | 164 | 68 |
| second | 1,190,743 | 626.471181 | 164 | 68 |
| edit | 1,191,364 | 626.471181 | 164 | 68 |
| revisit | 1,210,340 | 626.485027 | 113 | 44 |
| beam | 1,210,350 | 626.490432 | 62 | 0 |
| cross | 1,210,600 | 626.490590 | 12 | 0 |

Global integer searches on pass6 and core found two further assignments at minimum transfer distances eight and six from the old panel. They were five transfers apart. The fresh and alternate square searches eliminated them. A third branch search on edit was stopped after 111 nodes with no conclusion. The local search on cross uses a bitmap per possible decrement. Each inequality removes increments with coefficient below its remaining deficit. We reassign occurrences after search via the two-rectangle projection and check each lift on all original rows.

Additional checks against the 110 beams pairs, 37 beam centers, empty cross center menu, and beam rounds four and five left the same 60 assignments. In one-based coordinates, all 60 have excess four or five at site 372 and four at 411. The earlier fresh branch proposals had excesses (4,2) and (4,3) respectively. The 629 tree has (3,2), so an increase at 411 was absent from the first proposal. Every one of the last 60 vectors increases sites 69, 372, 411, 495 and 588 and decreases 318, 385, 612, 621 and 624 compared with that tree. These observations describe the sampled assignments only. A further exact scan of 28 beam-six and 701 other triple offers excluded zero of the 60.

## Reusing the split certificate

We preserved the 467-leaf split tree and chose 32 leaves evenly spaced by their original exact margin. We refitted the same pool of 2,772 projected constraints from the archived proof on every selected box, then admitted the 156,116 new rows by iterative LP separation. The comparison fixes the old pool at the rows supporting the old proof. The first longer experiment hit a solver time limit during CPU throttling. A subsequent arithmetic comparison used inconsistent box caps of 252 and 253 and was discarded. This study uses 252 throughout, the correct excess cap for excluding 627.

All 32 selected leaf prices improved, by a mean **0.098616** and median **0.088016**. Individual gains ranged from 0.001721 to 0.261358. None crossed 628. We used rounded integer masses with denominator 100 billion and checked the exact box correction on the original rows. The new menus provided 280 distinct paid rows. Untouched leaves kept their original masses. This exercise measures local improvements under fixed branching. A proof excluding 628 would require the larger 253 budget on every branch.

The version 6 receipt in `branch/issued` verified **628–629** on the center-capable binary. Python independently reconstructed the arithmetic of all 467 leaves. The receipt contains 3,078 normal proof rows including 35 center rows, with 7,728,899,893 native work units and 31,126,563 peak bytes. Its SHA-256 is `d980f9dc6c89557177915de8f5d9ba5b389ac4752c29a313b1cf7b413caada89`. The previous 628 owner still wins the tie and takes less verification work.

## Conditional projections

If a unit projection attains its unconditional lower bound then each observed genotype occupies a connected region. Otherwise identify two copies of one observed word in the contracted tree and remove a positive-length cycle edge, obtaining a cheaper feasible projected solution. Thus we can price disjoint restricted subtrees for the groups of tips with equal pinned words. Sites shared with the pin are constant on each group. The stronger experiment charged only the other sites. For a conditional gain of k above the independent baseline, adding k times the excess of the pin over its floor gives a valid unconditional inequality. When the pin has positive slack, integrality alone pays the entire conditional gain.

The one-site screen tested 51 patterns against 2,405 supports on pair. The two projection screens each examined 2,594 squared ordered pairs on core. Neither the simple price nor the private-site variant found an additional violation against the surviving panel or the fitted root. We kept these as exploratory screens without proof credit.

## Replay

The archive is `../ogi-phylo-results/atg-repairs.F9LZ0XcE`. The branch directory holds all fitted matrices, snapshots, rosters, exact prices, logs and reissuance inputs. Run the study in a new sibling phase directory with links to the original proposal folders. The main script includes the long conditional scans and requires several GB of temporary space.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
D=$(realpath ../ogi-phylo-results/atg-turns.jvVVmx1v)
R=$(realpath ../ogi-phylo-results/atg-repairs.F9LZ0XcE)
X=$(mktemp -d ../ogi-phylo-results/atg-replicate.XXXXXXXX)
ln -s "$R"/{growth,dual,triples,release,signal} "$X/"
python -B docs/atg/repairs_branch_test.py
bash docs/atg/repairs_branch.sh "$D" "$X"
```
