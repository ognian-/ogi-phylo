# Using a single change to price both sides of a connector

**Run the integer filter before ranking triplets.** On the historical early evaluation deck it leaves 42 of 169 possible projected-optimal constructions, including all 17 that improved their paid witness. The retained set needs at most 27 of the 87 distinct numerical keys for those constructions. Computing the filter itself requires projected prices. These counts measure remaining backtrace and grading opportunities. They do not measure saved runtime.

This is a retrospective reanalysis of archived numerical masks and prices. Each result concerns a fixed set of intact operands and one actual exterior. It says nothing about alternative exteriors, eligibility after rebuilding the grammar, or the unrestricted minimum on Startmat. The synthetic example below has no such scope restriction.

## A finite inequality

Let $c_i=1+e_i$ be the number of changes on binary original $i$, with both states obligatory and $e_i$ a nonnegative integer. Include the exterior as another operand. Each operand on a block $X$ permits a face of the binary cube, possibly a single vertex. Write $P_X(D)$ for the least edge count of a connected cube subset hitting all faces in operand set $D$, counting edges in a spanning tree. Then

$$
 c_X=\sum_{i\in X}c_i\ \ge P_X(D).
$$

Subdivide changes into single-coordinate steps and contract zero steps. An unused state can be relabeled to an observed state without increasing costs. The projected walk visits a connected set hitting every operand. Conversely, for a freely refinable connector a spanning tree of such a set realizes its price by attaching each operand at a permitted vertex. This uses unit attachment costs. For arbitrary boundary cost vectors the face model needs separate justification.

Take a marker $y\notin X$ and let $D_b$ contain operands forced to marker value $b$. Omit operands ambiguous at the marker from both sides. One marker change separates a connected tree into two connected pieces. Each piece must pay its own projected price, so

$$
 e_y\ge 1 \quad\text{or}\quad c_X\ge P_X(D_0)+P_X(D_1).
$$

The two pieces have disjoint edges. Ignoring the attachment cost between them can only weaken the inequality. Keep **all** such disjunctions against one vector of original costs, including ordinary pair and triplet inequalities. Adding their right sides across markers would double count. If no vector fits strictly below the paid score, the whole family closes. If vectors survive but none have $c_X=P_X(D)$, only the constructions required to attain that projected price lose eligibility for a strict improvement. A tied backtrace can still matter for another exterior or a later generation.

[OpenAI's planar shared-index cost](https://github.com/openai/math/blob/main/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex#L125-L177) motivated three tests of what each side requires. First project the three bits along three unit directions separated by 120°, take the half-perimeter of the hull of fully specified corners, and maximize over coordinate flips. A doubled spanning-tree walk gives a tour of length at most twice the projected price. Second count the axes forced to take both values on that side. The latter dominates the first because the hull lies in a sum of unit segments along the varying axes, whose half-perimeter equals their count. Third solve the connected subset problem on eight vertices. This also sees gaps between obligatory corners. These comparisons use finite elementary inequalities. The arithmetic tensor theorem supplies no direct score guarantee.

## Archived results

The [original triplet comparison](../../../ogi-phylo-results/spectral-triplet-acquisition/REPORT.md) used disjoint packing of certified blocks and a signed graph to buy more exact replies. Below, every method enumerates all integer surplus vectors below the paid upper endpoint. The direct baseline uses all active pairs and the registered triples. The three tests add their respective marker implications to that baseline. The last two controls instead use all active projections up through three or four coordinates. All methods use the same physical family per row.

| Panel | Open after original common work | All pairs | Direct | + perimeter | + axes | + connected sides | All triples | All quads |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Early development | 8 | 1 | 3 | 3 | 3 | 3 | 3 | 3 |
| Early evaluation | 21 | 2 | 9 | 9 | 9 | **13** | 10 | 13 |
| Late evaluation | 5 | 0 | 5 | 5 | 5 | 5 | 5 | 5 |

Entries after the first numeric column count families newly closed. Four extra early closures come from scopes beginning `073f9d908a`, `be3869a750`, `2af9b6d178` and `69bb456729`. All five late cases already close under the direct integer model, including the 13-tip case left open by the historical schedules. A [later subset DP](../../../ogi-phylo-results/spectral-raised-cap-late/exact/METHOD.md) had also settled that case.

| Panel | Physical requests / keys | Remaining after direct | Remaining after connected sides | Strict actions retained by both |
|---|---:|---:|---:|---:|
| Early development | 47 / 31 | 34 / 18 | 34 / 18 | 7 of 7 |
| Early evaluation | 169 / 87 | 58 / 36 | 42 / 27 | 17 of 17 |
| Late evaluation | 144 / 73 | 0 / 0 | 0 / 0 | 0 observed |

All 360 recomputed projected prices match the complete grades, including requests skipped during live acquisition. Numerical aliases still require separate physical and exterior checks. The archived evaluation split is historical. The design benefited from knowing the earlier published results.

A second check uses all active triples as the direct baseline and the old owner score as cutoff. The [quotient study](../../../ogi-phylo-results/late-arity-and-bundles/quotient/REPORT.md) and [plateau study](../../../ogi-phylo-results/spectral-raised-cap-late/exact/METHOD.md) independently supply the comparison cases.

| Fixed scopes | Count | Direct | + connected sides | All quads |
|---|---:|---:|---:|---:|
| First 59,442 | 12 | 8 | 11 | 11 |
| Early 59,930 | 2 | 2 | 2 | 2 |
| Early wide 59,930 | 3 | 1 | 1 | 1 |
| Late 59,440 | 3 | 2 | 3 | 3 |
| Plateau 59,434 | 3 | 2 | 3 | 3 |

The three remaining cases have strict witnesses. One late reference hit the quotient cap and a separate targeted quad had certified it. The perimeter and axis tests match direct throughout. All quads match the connected-side closure counts here. Three axes have 167 connected nonempty subsets versus 37,293 for four axes. This suggests a small lookup table. A measured comparison must also charge marker enumeration, integer search, alias bookkeeping and the cost of constructing a legal witness.

## A strict separation from unconditional prices

Take seven binary words encoded by integers $2,11,18,23,25,29,30$ with site 1 the least significant bit. Any word can serve as the fixed reference by attaching a zero edge. At total at most eight, enforcing every unconditional pair, triple and quartet price leaves just $c=(2,1,2,2,1)$. Site 5 changes once. On $X=(1,2,4)$, the two sides require projected corners $\{2,7\}$ and $\{2,3,5,6\}$, respectively. The first costs two. The second costs four because corner 5 is isolated among the required vertices and one added corner suffices. Their sum contradicts $c_X=5$. In fact pairs, triples and the marker implications alone eliminate every vector through eight. Adding vertices $3,7,31$ connects the seven words in a ten-vertex cube subgraph. A spanning tree attains **nine**. This compares specific finite relaxations. The native solver has additional proof mechanisms.

## Reproduce and integrate

Run from the repository root with Python 3.10+ and assertions enabled.

```sh
python3 docs/atg/spectral_probe.py --synthetic
python3 docs/atg/spectral_probe.py ../ogi-phylo-results
```

[Script](spectral_probe.py) · [Archived scheduler](../../../ogi-phylo-results/spectral-triplet-acquisition/schedule_triplets.py) · [Current marker pricing](../../src/topology_certify_weighted.cpp#L447-L550)

The script checks deck hashes, reads old terms and the common paid threshold, computes the filters, then joins triplet grades. It trusts archived physical offsets, intact operands, binary mask semantics and unit floors. Coordinates whose flat price equals their individual floor are omitted after charging that floor. The floating perimeter control is separate from integer exclusions. The script emits no native certificate.

For steering, compute the cheap feasibility checks before fitting, then rebuild the graph over still-live physical recipients and charge each purchased key once. Test against direct warm refinement, one-hop prediction and direct triplet construction at matched work. Track future utility of tied layouts separately. For unrestricted bounds, rederive the faces from all named observations and the fixed reference. Reuse existing split pricing, but retain the **conditional** inequality across overlapping anchor triples in the same integer bank. Collapsing each marker branch to a single scalar can lose the five-bit separation. Require independent replay of each forced side and the complete surplus exclusion. An interrupted enumeration leaves the unresolved vectors live.
