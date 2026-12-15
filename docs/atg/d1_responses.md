# D1. Which conditional pairs are worth computing?

[Driver](d1_responses.py) · [D1 design](spectral-discovery.md#d1-retain-the-actual-construction) · [Previous pair test](paired.md) · [Native conditional records](native-condition.md) · [Archived grades](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/responses/grade.json)

**At 24 of 66 pair requests per panel, ordering by the unconditional pair gap and breaking ties by shared losses from fixing stored bases recovered all 32 incremental diagnostic units.** Gap alone recovered 28.20 in expectation over ties. The rank-two truncations matched their full lift controls at the measured budgets. This is retrospective calibration on overlapping projections of four frozen Sources. Only five panels supplied any reward. The result gives a candidate ordering for sparse pair work. No whole-tree gain, global lower bound or speedup follows.

## What was measured

I replayed 11 panels of twelve original sites each, with early and late d4 and Startmat under historical, witness and label selection. Early Startmat lacks twelve varying label positions. Each Source passed the named-leaf and reference checks against its archived observations. The physical key is the decoded parent and slot. The action is one selected child or feasible bypass. The archive retains all 4,816 roles and 14,840 actions, including 4,725 bypasses.

The [product-state inside and outside pass](paired.py) computes every unconditional and through-edge pair price. All 726 unconditional prices matched the exact coherent root frontiers. For the edge and pair with largest excess over prior controls on each panel, deleting bypasses and forcing the edge in the independent archived word solver gave the same price. Applying the pair constraints to each compatible vector before minimizing matched all 11 exact twelve-site totals.

Over 2,420 overlapping triples the true excess over the unconditional pair relaxation sums to 189. Single-site conditional vectors with unconditional pairs recover 155. Allowing all conditional pair prices recovers 187. The score below is the gain over 155, so the maximum is 32. The two unresolved cases still require a stronger relaxation such as the [separate branch split](paired.md#held-grammar-checks). Grading projects the complete frontier onto each purchased subset. Expected capture uses uniform cutoff ties, integrating the three relevant pair choices for each triple. Every method has the same quota. Extraction and discovery time are outside this comparison.

| Pair priority | 3 | 6 | 12 | 24 |
|---|---:|---:|---:|---:|
| Uniform | 2.20 | 4.34 | 8.41 | 15.72 |
| Gap | 13 | 15.31 | 19.41 | 28.20 |
| Prior recurrence forecast | 9.20 | 10.52 | 18.93 | 28.42 |
| Degree at zero / half | 8 / 9 | 12 / 11 | 16 / 15 | 20 / 20 |
| Two-site overlap deficit at zero / half | 8 / 10 | 11 / 11 | 12 / 13 | 19 / 19 |
| Raw lift at zero / half | 7 / 10 | 11 / 11 | 12 / 15 | 19 / 19 |
| Centered lift energy at zero / half | 7 / 9 | 9 / 13 | 17 / 17 | 23 / 22 |
| Stored loss sum | 2.38 | 2.78 | 12.20 | 23.40 |
| Stored loss product | 7.12 | 16.70 | 20.43 | 27.43 |
| Gap, then stored loss sum | 13 | 16 | 19.33 | 31 |
| Gap, then stored loss product | 13 | 17.11 | 19.46 | 32 |
| Gap, then partition-matched expected product | 13 | 17.11 | 19.46 | 32 |
| Gap, then product of marginal burdens | 13 | 16.33 | 20 | 32 |

## What survives the controls

**Stored losses.** For every non-bypass branching edge, optimize the complete projected site with that edge required. Let $r_{ia}$ be the additional cost of forcing the historical child base, computed by evaluating the sum of the outside message through that specific edge and the child's inside row at the stored state, subtracting its minimum over states. Every such free minimum matched the original forced-action price. Rank by $\sum_a r_{ia}r_{ja}$ or $\sum_a(r_{ia}+r_{ja})$. The former preserves physical identity. At quota 24 its gap tiebreak recovers 8, 1, 2, 11 and 10 units on early d4 witness, early d4 label, late d4 historical, late d4 witness and late Startmat witness.

Only 847 of 121,380 site-action losses were positive. Their sum was 3,594. Uniformly permuting whole projected labels among children of the same role with the same exact named child partition gives expected sum 3,603. Only 183 of 10,115 physical actions can receive a different projected label under this permutation. Historical labels here are immutable features of the supplied Source. The pre-merge donor identity remains unknown.

**Two controls limit the interpretation.** Ranking by the expected product under that permutation matches all four aggregate tiebreak results. This ranks the mean score, without averaging ranks of random permutations. Even the product of marginal burdens $(\sum_a r_{ia})(\sum_a r_{ja})$ matches the top score at 24 and does slightly better at 12. It is proportional to the expected dot product after independently shuffling each site's action order. Start with that cheaper control on new owners. It needs one accumulated number per site. The data do not establish that precise historical labels or matching action identities add predictive value.

**Lift and degree.** Within each role take $F=t^\delta$ at zero and half with $0^0=1$, and $H_{ij,a}=F_{ia}F_{ja}$ for $i<j$. Keep all singleton indices, including $k=i,j$. The driver checks $2H^\top H=(F^\top F)^{\circ 2}-(F^{\circ 2})^\top F^{\circ 2}$ and the Gram of $HF^\top$ using integer numerators. It compares all entries against a streamed sum of individual contributions and at zero against bit intersections. Centering subtracts each site's mean across feasible actions.

Sum priorities over roles. Degree uses $1-E(F_i)E(F_j)$, pair deficit uses $1-E(F_iF_j)$, raw uses $1-\mathrm{mean}_k E(F_iF_jF_k)$ and centered energy sums squared centered third moments over $k$. Here $E$ averages physical actions. Truncation uses floating SVD per role retaining modes tied at second place. Direct and truncated variants gave identical aggregate captures, including as gap tiebreaks. For example, on early d4 label, role (415,0), the centered half-temperature cell for originals (1484,1390,774) decomposes into contributions $(-1152,-1280,36480,-1280)/1048576$ for children 417, 742, 743 and bypass. The signs describe a moment. A physical completion still has to be scored.

**Aliases.** Deduplicating singleton gap vectors inside roles discards 5,296 action copies. Raw half-temperature capture at quota 12 drops from 15 to 13. Among 5,428 within-role pairs of physical children with identical singleton vectors, 103 had different projected child bases and none differed on any conditional pair price. This coincidence cannot authorize merging. In the fixed-UA four-tip oracle, one branch lets either of two disjoint requested cherries form individually. A second branch permits both together or neither. Both branches have singleton optima (1,1) and their coherent pair optima are 3 and 2. The [matched-degree and fourth-order controls](lift-controls.md) also pass.

## Reprice after each action

For each panel choose the two strongest roles by minimum summed one-site gap, skipping repeated sets of response vectors where possible. A separate Sankoff pass carries both physical choices and all feasible bypass combinations. Its marginal at every individual action ID matches the original price. Apply the [zero-sum update](continuation.md#4-two-additional-algorithms-worth-developing) alternately three times on each role with exact integer scaling. Check cancellation and the predicted change after every update. Pricing the joint action directly gives the same final excess on all eleven panels. Only early and late d4 historical rise beyond the first role, from 1 to 2 and from 6 to 7 respectively.

On early d4 label the isolated gains are 7 and 6. Adding these stale numbers would exceed the exact excess of 11. Repricing gives just 7. On late d4 witness the two quotes 9 and 8 give 9 after repricing, against exact 18. The two-switch oracle stalls at total 6 with single roles and reaches the exact 7 with the joint action. More informative role selection or stronger coherent blocks still matter.

## Replay

From the repository root with the trusted sibling archive, NumPy and assertions enabled, use an empty output directory. Owner JSON records include all prices and a per-panel forced-edge oracle check. The label files retain each action's penalty vector. The grade includes input hashes, named contractions, exact update histories and all rankings. The grade rechecks the physical production gaps and absence penalties against all 168 archived conditional records. The earlier G2 native run remains a separate cross-check.

```sh
export OPENBLAS_NUM_THREADS=1
out=$(mktemp -d)
python3 -B docs/atg/d1_responses.py "$out"
python3 -B docs/atg/d1_responses.py "$out" labels
python3 -B docs/atg/d1_responses.py "$out" grade
```
