# How much agreement does a production recover?

[Continuation and proposed experiments](continuation.md) · [DP and comparison](implicit_lift.py) · [Lifted rankings](lift_rank.py) · [Per-panel output](implicit-lift.txt) · [Historical protocol](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/REPORT.md)

**A common path through the grammar recovers most of the extra triple price in this sample.** Six triple instances look like the proposed empty intersection at a single role. In all six, an exact pair already establishes a conflict elsewhere. Across 2,420 triple instances there were **zero** with all three exact pair gaps zero and positive exact triple gap. There were **165** whose exact value beats the integer bound from all their pairs. The distinction between support and the price of disagreement matters.

## Three quantities with the same units

Choose distinct original sites $S$. Let $D$ be a complete legal derivation in a pinned Source with the fixed reference edge. Let $m_i$ be the singleton minimum, $e_i(D)=c_i(D)-m_i$ and $\Delta(S)=\min_D\sum_{i\in S}e_i(D)$. All rows here have weight one. For each branching physical group $g$, a derivation chooses exactly one child or bypasses its parent. Let $\delta_{ia}$ be the minimum of $e_i$ over complete derivations realizing action $a$ at this group. Omit an impossible bypass. Keep the physical parent and slot in the action ID.

$$
B_1(S)=\max_g\min_{a\in g}\sum_{i\in S}\delta_{ia},
\qquad
B_{\rm common}(S)=\min_D\sum_{i\in S}\max_{a\in D}\delta_{ia}.
$$

Take an empty maximum as zero. In the second expression use just visited actions. **$B_1\le B_{\rm common}\le\Delta$.** For the upper inequality, each visited excess is at most the actual excess on this derivation. For the lower inequality, each visited action is covered by the maximum. If a parent was bypassed, a visited choice must have lost access to it. Its event implies bypass, so its excess dominates the bypass excess at every original. Sum over sites, then minimize over derivations. This also explains why adding the costs of successive roles would be unsafe. One extra mutation can satisfy many of them.

### Bypass prices from a single outside pass

A reachable physical node $v$ covers a nonempty named set. At any ancestor where it is still reachable, only one of the disjoint child slots can contain it. Follow the selected child of that slot. Every bypass has a first edge at which the group could still reach $v$ but the selected child cannot. Conversely selecting any such edge prevents the visit, since its sibling slots have disjoint covers. Thus the bypass event is a union of these edge events. Minimize their full through-prices independently at each original. No deletion and rerun per parent is needed on this grammar.

Store reachable branching parents as bitsets in a bottom-up pass. When computing outside prices, subtract the child's reach set from the union for its slot and update precisely the missing parents. This saves repeated repairs but can still incur many bitset updates. The lemma needs valid disjoint covers and single visits. It would need modification for general shared subgraphs with simultaneous paths.

### Two frontier calculations

* To compute $B_{\rm common}$, keep vectors of maximum excess so far. At a branching slot take the componentwise maximum of the chosen edge vector and a child row. Union the alternatives. Combine sibling slots by componentwise maximum, then discard dominated vectors. These operations are monotone. No state labels are required.
* To get $\Delta$, retain rows for **one** common physical derivation with coordinates $(b_i,M_i)$, the subtree minimum and root mask of minimizing states. At a parent state $x$ the child contributes $b_i+[x\notin M_i]$. Sum these replies for each of the four possible parent states, take minima and masks, then charge the fixed reference at the unary ancestor. Row $u$ dominates row $v$ for these numerical queries if at every coordinate its baseline is lower, or equal with a superset mask. The rule follows from the one-unit cap. At the root retain the nondominated complete cost vectors.

A single root frontier answers all 4,095 nonempty subsets of the twelve sites by summing just the selected coordinates and taking the minimum. The largest observed internal width for the exact calculation was 159, the largest root had 136 vectors. The common-max relaxation had at most 26 root vectors. These are sample sizes. Both frontiers can grow exponentially. The script aborts on oversized exact products. Dropping rows arbitrarily could overstate a lower bound. Neither dominance rule preserves all ties, historical multiplicities or future physical extension rights.

## Pinned Sources and diagnostics

These are whole-Source owners. The [74 explicit menus](explicit-lift.md) have different anchors. Each owner has the original twelve-site selection and a second selection by highest mutation-record count in its saved witness. A third selection uses the number of child slots whose alternative edge records differ at an original. Ties use original ID. A redundant record can count, so this is a label-related sampling rule, not evidence of predictive power. Early Startmat lacks twelve such varying positions. Panels overlap, and each includes all 220 triples. The code checks named observations, incoming paths, all 48 prior singleton prices, 35 archived pairs, four four-site and four six-site quotes, and 168 archived physical conditional records including absence. It cross-checks additional triples with the prior state-word solver.

For a triple let $p,q,r$ denote its three exact pair excesses. The integer lower bound from those inequalities is $C=\max(p,q,r,\lceil(p+q+r)/2\rceil)$. Every site participates twice in their sum. The table shows the 12-site baseline and three gaps, then how often triples beat $C$ and by how much in total. The last two columns give $\sum(B_1-C)_+$ and $\sum(B_{\rm common}-C)_+$ across the triples.

| Owner | Selection | Base | One | Common | Exact | Triples over C | Extra | One recovers | Common recovers |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d4 14,507 | Historical | 369 | 1 | 2 | 2 | 2 | 2 | 0 | 2 |
| | Witness | 877 | 3 | 7 | 7 | 19 | 19 | 6 | 10 |
| | Label | 566 | 7 | 9 | 11 | 20 | 22 | 7 | 13 |
| d4 14,244 | Historical | 337 | 6 | 7 | 8 | 3 | 4 | 0 | 2 |
| | Witness | 823 | 9 | 16 | 18 | 67 | 77 | 32 | 66 |
| | Label | 457 | 4 | 5 | 5 | 10 | 10 | 9 | 10 |
| Startmat 59,922 | Historical | 1,514 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| | Witness | 3,371 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Startmat 59,447 | Historical | 1,471 | 6 | 6 | 6 | 3 | 6 | 6 | 6 |
| | Witness | 3,300 | 12 | 13 | 16 | 41 | 49 | 30 | 35 |
| | Label | 380 | 3 | 3 | 4 | 0 | 0 | 0 | 0 |
| **Diagnostic sums** | | | | | | **165** | **189** | **90** | **144** |

These diagnostic sums reuse sites and cases. **They cannot be added to any score.** In late d4 the first four historical sites have singleton total 325, archived disjoint pairs 330, one role 331, common maxima 332 and exact coherence 333. For originals 1,764, 287 and 2,129, the exact pair excesses are 3, 5 and 0. Both relaxations and the integer pair bound give 5. The triple costs 6 extra. This is a useful positive control for a stronger structural index.

## Can the lifted matrix choose the next exact block?

Assume the exact pair table and common bound are available. The reward of buying a triple is $\Delta-\max(C,B_{\rm common})$. Across panels 45 diagnostic units remain. Order all 220 triples within each panel, take 10, 30 or 60, and average uniformly at ties. The target uses exact triples only for grading. It measures the extra information about that triple even if another purchased inequality would cover some of the same cost.

At each physical group set $F=t^\delta$, using zero-excess indicators at $t=0$. Include a feasible bypass once. Test two statistics, taking the maximum over groups.

* Overlap deficit is one minus the contraction of the three rows after normalizing each to unit $\ell_3$ norm.
* Center each row across actions and take the negative mean product of three centered rows. Expanding it subtracts singleton and pair terms in the third central moment. This is a simple control for lower-order variation. It does not remove all degree effects or model residuals relative to signed prices.

For both, compare the direct contraction with an SVD of $HF^\top$ after the respective row transform, using $i<j$. Retain two nonzero modes or fewer, including ties at the cutoff. Average the three assignments of the singleton axis after reconstruction. Use distinct indices for ranking. Also test each statistic to break ties in the **sum** of the exact pair gaps. That sum is a scheduling heuristic and can double count changes.

| Selector | 10 | 30 | 60 |
|---|---:|---:|---:|
| Uniform | 2.05 | 6.14 | 12.27 |
| Common bound | 8.73 | 22.22 | 26.10 |
| Pair sum | 15.08 | 27.85 | 31.68 |
| Pair sum minus largest pair | 15.30 | 23.61 | 34.40 |
| Pair sum minus already covered excess | **16.64** | 25.71 | **36.36** |
| Pair sum, ties by less covered excess | 16.33 | 28.33 | 32.04 |
| Overlap deficit at 0.5 | 8.00 | 20.00 | 22.00 |
| Overlap deficit at 0.5, rank two | 7.00 | 20.00 | 22.00 |
| Centered at 0.5, full or rank two | 13.00 | 20.08 | 27.13 |
| Pair sum, ties by centered at 0.5, full or rank two | 15.50 | 29.00 | 33.00 |
| Pair sum, ties by centered at zero, full or rank two | 14.80 | **29.27** | 33.00 |

Here covered excess is the larger of the integer pair bound and the common bound. Two of the three quotas favor a direct arithmetic control. At 30 the small advantage of using the centered tie-break survives without a decomposition. At zero temperature rank two improves some standalone overlap results, still trailing direct pair sum. There is no consistent reason here to pay for SVD. The scores are exploratory, including direct controls added after the initial ranking. They are expected rewards under ties, with equal numbers of triple requests, unequal preparation and no wall-clock comparison. The panels were chosen with knowledge of the archive and are too correlated to claim generalization. Candidate generation is a separate, open experiment.

Run from the repository root with the trusted sibling archive, Python 3.11+ and NumPy for ranking. Omit the flag for standard-library DP checks. Optional arguments such as `d4-late` select owners.

```sh
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/implicit_lift.py --rank
```

In each `rank` line the final four fields are total available reward and expected captures at the three quotas. Sum by selector over panels. The `over_exact_pairs` lines give the last four diagnostic columns followed by a concrete example when present. Small differences in truncated SVD ties can depend on the numerical library.

## A stronger control discovered in follow-up

**Enforce the pairs before minimizing over the vectors.** Once a common maximum vector $x$ is fixed, each actual cost has excess $e_i\ge x_i$. Write $e_i=x_i+y_i$. For a triple with exact pair gaps $p,q,r$, the remainders must satisfy the three pair inequalities with right sides

$$
p'=(p-x_1-x_2)_+,\quad q'=(q-x_1-x_3)_+,\quad r'=(r-x_2-x_3)_+.
$$

Use the integer triangle cover $C$ above on these three residuals. Define

$$
J=\min_{x\ {\rm on\ frontier}}\left[x_1+x_2+x_3+C(p',q',r')\right].
$$

For each feasible derivation some retained $x$ is no larger coordinatewise than its maximum vector, so the same remainder argument bounds that derivation. For each $x$ the expression dominates the singleton vector sum and the original $C$. Thus $\max(B_{\rm common},C)\le J\le\Delta$. Equivalently the inner value is the maximum of the original $C$, the sum of the three $x$ and $p+x_3,q+x_2,r+x_1$. This last expression makes monotonicity immediate.

The follow-up strengthened ten triple instances, gaining one unit on early d4 witness, six units on early d4 label and four on late Startmat witness. The total recovered beyond the exact pair bound is **155/189**. The remaining reward falls from 45 to 34. All inequalities were checked on every triple. See `conditional_cover` and `joint` in the saved output.

| Ranking after charging J | 10 | 30 | 60 |
|---|---:|---:|---:|
| Uniform | 1.55 | 4.64 | 9.27 |
| Pair sum | 8.07 | 16.85 | 20.68 |
| Pair sum minus J | **10.38** | 17.12 | **25.39** |
| Centered at 0.5, full or rank two | 10.00 | 13.42 | 20.13 |
| Pair sum, ties by centered at 0.5, full or rank two | 8.00 | 18.00 | 22.00 |
| Pair sum, ties by centered at zero, full or rank two | 8.00 | **18.27** | 22.00 |

The experiment suggests retaining the small frontier as long as other constraints can still use it. It does not show that either bound is cheaper than an exact block. With these small widths it may be better to go directly to the exact calculation. For more sites, combine lower vectors with an integer cover on the relevant connected component, or verify a feasible dual with exact arithmetic. Neither the finite grammar nor its excesses cover missing topologies.
