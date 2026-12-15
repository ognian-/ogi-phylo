# Choosing between wide expansion and exchange

[Public commands](../../README.public.md#compare-widening-and-exchange-with-a-conditional-rank-probe) · [Held decisions](rank_results.md) · [Exhaustive check](rank_oracle.md) · [Historical donors](rank_frozen.md) · [Previous routing study](route_results.md)

The [earlier hindsight comparison](route_results.md#where-the-remaining-opportunity-lies) put two producers within two points of the six-producer optimum over 36 founders. This phase tests whether the first grammar can tell us when to choose each. A third choice, abstention, pays for the probe but leaves the remaining allowance for named requests. The schedules run alongside ordinary search, writer commits and proof attempts.

## What a decision observes

1. Read the current checked literal, committed grammar and eligible donors on their common named observations. The same 12 site-demand features as [ordinary routing](NATIVE-ROUTE.md#online-and-fitted-policies) are available.
2. Build the ordinary degree-two root chart. Count the surviving root responses at or below three thresholds and within one additional point of each. The thresholds are the unmarked minimum, the current literal and the best degree-two reply. These counts measure competitive replies after pruning. Different replies can represent very different numbers of derivations.
3. [Project structural workload](../../src/larch3_root_rank_cost.cpp) by assigning each terminal the polynomial 1. At a partition multiply over required slots, summing over alternative children inside each slot. A marked adjacency multiplies its term by t. Degrees count missing contacts. Truncations at zero, two and four and evaluation at one bound candidate counts before profile pruning. Exchange groups alternatives by named cover. The wide projection includes any four marks even though the actual wide chart restricts them to a pivot and at most three others. Product, width and root bit counts capture different sources of cost. The projections ignore dominance and stabilization. Counts saturate at the unsigned 64-bit limit. Root bit lengths use the leading 64 bits beyond saturation.
4. Choose one common partner and price a small conditional matrix. [Compute the spectrum](../../src/larch3_root_rank_math.cpp), direct summaries and the integer decision once. These observations refer to the current grammar. They establish no exclusion of any outside topology.
5. On a wide decision, continue from the same degree-two chart. On exchange, release the chart and use the unrestricted union solver. On abstention, skip the strict producer. Later search slices follow the original schedule. Repeated strict attempts at the same owner and generation still observe the original skip rule.

## A bounded signed operator

Let C(S) be the minimum cost of a **single coherent derivation** when the marked adjacencies in S are optional and all others are closed. Include every original site and the reference edge. Write B = C(∅). For a partner h and a distinct contact i, set

~~~
g(i | h) = C(h) − C(hi)
lift(i,h) = max(0, C(h) + C(i) − C(hi) − B)
~~~

The vote rule maximizes the number of positive g, then their sum, then prefers a smaller mark ID. The interaction rule first maximizes total lift, using the vote rule to break ties. This distinction matters because a profitable singleton can vote for an unrelated partner. [The sparse pass](../../src/larch3_root_rank.cpp) computes both rules from strict singles and better-than-either pairs. A sorted prefix of stronger singletons supplies implicit votes. A strict pair updates only its two endpoints. All unmentioned marks have the same default price and no strict pair, so retaining their least ID is enough. No dense square over the whole contact catalog is needed.

Keep up to K positive voters ordered by g, breaking ties by local ID. An incremental chart with optional pivot h and up to two other enabled marks gives the following **symmetric** matrix.

~~~
R(i,i) = g(i | h)
R(i,j) = C(hij) − C(hi) − C(hj) + C(h)     for i ≠ j
~~~

Positive off-diagonal entries indicate overlapping savings and negative ones indicate complementarity. The chart reuses clean unmarked reply spans. Temporary rows, masks and child indices are released before ordinary repair resumes. A [three-voter forecast](rank_oracle.md#choosing-a-third-voter) greedily adds the largest positive remaining singleton gain less pairwise redundancy with previous picks. Its first two increments are exact in this optional context. The third may miss a four-contact effect. The forecast never directly publishes a tree.

R can be indefinite. A cyclic Jacobi eigensolver operates on the signed matrix after common scaling. It counts positive and negative eigenvalues exceeding 10⁻¹⁰ of the maximum absolute eigenvalue in magnitude. The matrix has at most 12 rows and the solver has a 48-sweep cap. With eigenvalues λ and E = Σλ², the recorded summaries are

| Recorded field | Value before scaling by one million |
|---|---|
| `participation_ppm` | E² / Σλ⁴ |
| `stable_ppm` | E / max λ² |
| `largest_ppm` | max λ² / E |

The participation calculation uses integer traces for small entries. For an empty matrix all summaries are zero. A valid one-voter panel has rank one. The diagnostic distinguishes `no_hub`, `degenerate` and `complete` from a resource stop.

**Exact rank is a separate calculation.** Divide by the common gain unit. Elimination modulo distinct primes gives lower bounds on rational rank. If the largest rank seen so far is r, every minor of size r+1 vanishes modulo every prime tried. A nonzero such minor has absolute value at least their product. Hadamard bounds its magnitude above by (4M) to the power r+1 for maximum entry magnitude M and width at most 12. Stop on full rank or when the product must exceed that bound. At most 53 primes larger than 2¹⁵ suffice. `modular` records this exact rank, while `rank` records the numerical one. A matrix rank statement has no authority over a parsimony proof.

## Decision contract

The [native controller](../../src/larch3_joint_rank.cpp) accepts `--route rank --route-model r1,...`. After the version supply one unsigned margin, then three blocks in order **wide, exchange, abstain**. Each block contains an estimated remaining cost, signed intercept and 48 signed slopes. Costs are below UINT64_MAX. Abstention has zero required cost. Margin and coefficient magnitudes are at most one billion. Features are nonnegative and clipped at ten million. The same scale applies to every utility and the margin.

| Positions | Feature order |
|---|---|
| 0–11 | Original site-demand and incumbent features |
| 12–21 | Marks, partitions, roots, root replies, maximum root width, replies at incumbent, near incumbent, near cheapest, best degree-two gain, best singleton gain |
| 22–31 | Branching slots, maximum fan, local products, observed products, degree-two products, wide products, exchange products, exchange width, exchange bit length, exchange products exceeding the stabilization threshold by count |
| 32–41 | Profitable singletons, strict pairs, joint-only pairs, votes, vote gain, lift, panel size, diagonal sum, distinct rows, positive greedy picks |
| 42–47 | Exact rank, numerical positive and negative counts, participation, stable rank, largest fraction |

Filter the two producers by remaining lifetime work **after** ordinary routing and the pilot. Take the larger utility, preferring wide on equality. Require a strict improvement over the abstention utility plus the margin. The model never sees results of the two downstream searches. Without a fitted model, the heuristic abstains when the best reply cannot beat the incumbent or available work is below one quarter of the measured prefix. It favors wide if the unmarked chart alone wins, there are at least two independent modes, or exchange's bit length exceeds the wide estimate by more than two. Otherwise it chooses exchange.

## Work and replay

`--rank-work` bounds one first-fork probe within `--route-work`. A completed pilot charges input loading, grammar construction and the base chart as `prefix_work`, plus six metered stages as `probe_work`, plus 256 + 3 × 48 + 2K² for feature assembly, inference and recording. All paid controls use the same reserve. The first wide call pays only continuation work. Per-chart row and product limits apply to the base plus each individual extension. The common work meter covers both. Exchange pays for its own chart. A capped pilot leaves no usable matrix or learned scores. The rank policy abstains, while a forced control can spend the remaining allowance on its requested method.

`RESULT.rank_work` is part of `decision_work`, which is part of `route_work`. Ordinary profile intake, search, admission, recovery and certification have separate budgets. Only the normal witness and proof verifiers can move certified endpoints. A standalone diagnostic has no publication path.

The [lineage exporter](temporal_lineage.py) validates the accounting, restrictions, signed matrix, exact rank, participation, feature order, utility scores, schedule and prefix reuse from the saved ledger and replay receipt. It cannot infer unrecorded derivations. The [small-grammar checker](rank_oracle.py) separately reconstructs the named grammar and enumerates its trees to check the operator itself.
