# D2. Exact contact derivatives on one shared parse

[Implementation](d2_circuit.py) · [Enumeration tests](d2_circuit_tests.py) · [Archived runs](../../../ogi-phylo-results/atg-d2.oLQh8lMS/circuit/README.md) · [Direct opening control](d1_results.md) · [Research question](spectral-discovery.md)

**A multiplicity-weighted win can hide a better triple.** On Startmat site 28,007 the exact minimum improves from 178 to 175 with three new contacts. Direct weighted degree and a rank-two sketch both selected the same 177 proposal. A proper subset already attains 177. Restricting the same circuit to the lowest occupied cost class recovers 175, with every proper subset at least 176. Neither enabled triple improves the 59,416 full named-partition minimum.

## What the index counts

For each parse $D$ keep its exact set of new contacts $A(D)$ and the weighted cost $C(D)$ after minimizing interior states. Let $B$ be the best parse with no new contact. The pilot has finitely many original sites, the reference is fixed and one topology serves all sites. The circuit computes

$$
Z(x) = \sum_D (B-C(D))_+ \prod_{i \in A(D)}x_i .
$$

The [D1 catalog](d1_results.md) identifies 18,377 missing parent-partition, slot, child-partition adjacencies. A strict split and disjoint sibling covers imply that the parent of a marker occurs at most once. The polynomial is multilinear. The coefficient of a triple counts only parses using exactly those three markers. An enabled price minimizes over all usable subsets, including the empty one.

* The named arm chooses a named partition at each node, pooling its installed alternative children over all stored labels.
* The physical arm chooses an actual node at each occurrence and follows its actual unmarked edges. Each opened missing named adjacency permits every pair of physical aliases at its ends. Equal named partitions with distinct stored genomes can thus give distinct parses. Assignment on the chosen topology is free. The marked action still has a single catalog ID.

Both use the deduplicated donor union. Duplicate files contribute no extra copies. Legal parses can include combinations never historically observed. Counting physical parses does not count ancestral assignments or recover the number of times a tree was constructed.

### Arithmetic and feasibility

[Compile the panel](d2_circuit.py) with zero-based original site indices, optional allowed contact IDs and anchor ranks in the sorted named-tip list. The chart merges identical observed columns with their multiplicities. It retains all degrees through the requested budget, default three. In a slot, sum choices with equal degree, mask vector, cost and induced anchor shape. Multiply across slots, carrying per-site vote counts until all children have contributed. Finalize the parent mask from **all** maximum-vote bases and add the weighted least number of changes. Suppress empty and unary projections when forming the induced shape. Add the transition from the fixed reference only at the root.

The sum and product gates retain backpointers even for numerically tied responses. No minimum-only dominance is used. Each retained gate has a known marker degree and integer parse count. To price exact use of $S$, set other variables to zero and the variables in $S$ to one, then inspect degree $|S|$. Multilinearity ensures that no member is missing. Return the number of feasible and improving parses, weighted savings, minimum cost and an optimal node preorder. Infeasibility has count zero and no price. A cap raises an unresolved error. The default limits are three million gates, two million cumulative insertions into state tables and four million attempted prefix joins. These are work limits, with process memory capped separately in the archive.

### Directional derivatives

At $x=\epsilon u+\eta v$, with $\epsilon^2=\eta^2=0$, a homogeneous degree-one value needs two integers and a degree-two value only the mixed coefficient. Degree-zero gates reuse exact counts. Cubics vanish on the forward pass. Seed their adjoints with the desired root weights and reverse through the live gates. The derivative at a variable is the mixed coefficient

$$
r_k=\sum_{i<j} W_{ijk}(u_i v_j+u_j v_i).
$$

For independent signs this gives $\mathbb E[rr^\top]=2M^\top M$ with $M_{(i,j),k}=W_{ijk}$. Unit directions recover a slice of named thirds. The small-scope Gram product sums two such contractions for each fixed contact and divides the accumulated vector by two. Signed shape contrasts are applied at the root while keeping $B$ fixed. The same graph can also return counts, improving counts and the indicator of the lowest occupied cost at that exact degree. These outputs permit controlled comparisons with raw savings.

[Tests](d2_circuit_tests.py) independently enumerate 12 named and 16 physical parses. Two triples win with weights 1 and 1, changing to 2 and 1 under physical multiplicity. For each grammar all 256 pairs of sign vectors reproduce the exact Gram expectation. The tests also compare explicit coefficients, signed shape projections, decoded parse legality and all costs against fixed-UA four-state Sankoff on 48 random panels. They exercise excluded markers, unavailable installed aliases, repeated input files and resource stops.

## Startmat calibration

Select the twelve most expensive original positions on the assigned founder F, tie-breaking by position. Eleven single-site charts fit. Site 7,328 and the joint panels of the first two, four and eight positions exhausted the state limit. Among the completed charts site 28,007 had the largest improvement through three. **The following probe is retrospective.** Use all F + H + B contacts and the lexicographically first three-tip cover with distinct partitions. Its anchor ranks are 9, 12 and 177. The cost minima through zero, one, two and three contacts are 178, 177, 176 and 175 in both languages.

| Measure | Named | Physical |
|---|---:|---:|
| Gates with shapes | 840,573 | 841,418 |
| Attempted joins with shapes | 680,796 | 681,335 |
| Active cubic contacts | 13,880 | 13,880 |
| Three-way polytomy's share of savings | 92.24% | 92.24% |
| Rank-two retained sketch energy | 83.29% | 83.02% |
| Twelve signs and decomposition, CPU seconds | 7.99 | 7.57 |
| Whole probe after loading, CPU seconds | 36.54 | 35.14 |

Both shape slices sum exactly to the unconditioned all-ones contraction. Opposite signed shape weights reproduce their difference. The sketch converts to floating point only after dividing all twelve columns by the same power of two. Use the leading two singular directions, retaining any tied boundary subspace, and select the largest projected row norm. The even and odd half-sketches select different leaders, 12987 and 2971. Partner selection uses exact unit-vector contractions with the all-ones direction and then with a second chosen contact. All traced subsets were checked against their actual slots and independently scored on the pilot by Sankoff.

| Root weight used to decode | Triple | Cost | Best proper | Named savings bit length | Mean savings per feasible parse |
|---|---|---:|---:|---:|---:|
| Raw savings, direct degree or sketch | 2971, 2981, 12987 | 177 | 177 | 2,143 | 0.00424 |
| Count at the degree-three minimum | 6732, 18188, 18302 | 175 | 176 | 1,763 | 1.30263 |

The raw winner benefits from vastly more completions. Only about 0.424% of its feasible parses improve the pilot, compared with every feasible parse for the second triple. The optimal-cost restriction uses the exact pilot optimum already available from the chart. For a single minimum, direct DP remains the appropriate control. Future tests should compare the cost distribution conditional on feasibility with direct minimum and signed ranking before investing in larger sketches.

### Check all originals

The [replay](../../../ogi-phylo-results/atg-d2.oLQh8lMS/circuit/grade.json) reconstructs each selected pilot preorder, validates every slot and sums sparse Fitch responses over all originals. The raw proposal scores 59,433 on the named trace and 59,432 on the physical trace. The pilot-optimal proposal scores 59,436 on both traces. Each includes UA 1. The separate [D1 frontier](d1_results.md) gives 59,416 when either triple is merely enabled and the named grammar is fully reoptimized. Tied pilot traces can differ on unpaid sites. This check supplied no improving candidate or all-topology lower bound.
