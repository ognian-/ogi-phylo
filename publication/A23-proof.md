# A23 · Which clades are still expensive after the first proof?

[Campaign](A23-B23.md) · [A22 signed construction](A22-proof.md) · [Predeclared comparison](../tests/topology_family/a23_order_protocol.txt) · [Archive](../../ogi-phylo-results/larch3-A23-B23.7YViPMG3/proof/)

**Measure the cost of a candidate clade over the trees that survived the previous proof.** On the 96 heaviest d10 regions the new order left 2.92 times fewer candidates than the original marginal order at exactly 750 queries per policy. The advantage in total count survived omitting any one of the eleven boxes. All the upper bounds concern trees that could attain 628 on 297 named tips, with unordered children, a fixed reference and binary resolution. No result here establishes the existence of such a tree.

## Conditional clade counts

Start with the explicit A22 partition of 2,323 regions. The [previous conjunction](../tests/topology_family/a23_overlay.py) removes additional trees from five parent groups. Reattach those predicates to all 485 affected regions. Restricting them separately and summing agrees with each old aggregate. The 96 heaviest explicit regions happen to be outside those groups. Keep them as a common panel including closures. The [original relaxation](../tests/topology_family/a23_inputs.py) already rules out parent 84. The [all-pairs relaxation](A23-forecast.md) rules out seven. Lock both parent views and all forecast policies before obtaining the first children.

The [common pass](A23-B23/d10-wave.tsv) makes 1,709 queries, 812 strict, with 109,009 simplex pivots. It leaves 149 regions over 93 original parents. It covers every remaining tree with a disjoint list determined by its first displayed clade among the pivots proved necessary. If a disjunction cannot be proved, retain the input region. Include the bans on all earlier pivots. Denote the union on one parent $R$ by $S$ and write $D_x$ for the event that the tree displays clade $x$.

The original marginal order sorts by $|R\cap D_x|$. The new order sorts by $|S\cap D_x|$ and breaks ties by the original order. Use the same candidate set and hold out the first proof's displayed pivots. An omitted candidate is still legal in the tree. Each count is exact. With $[N,B]$ the predicate requiring $N$ and forbidding $B$, use the A22 telescoping identity to obtain $1_S=\sum_t c_t[N_t,B_t]$. Then

$$ |S\cap D_x|=\sum_t c_t\,\# [N_t\cup\{x\}, B_t]. $$

An empty intersection gives a particularly valuable pivot if its absence forces other choices. Of 9,148 candidates, 175 were held out. The [ranker](../tests/topology_family/a23_rank.py) used 12,225 additional term intersections and found 525 zeros, including those on already empty parents. [Work per parent](A23-B23/d10-order-work.tsv) includes positions changed and substitutions among the first eight. All-pair and triple price exclusions enter later, outside this comparison.

## Two ways to allocate proof queries

The [query generator](../tests/topology_family/a23_orders.py) has a hard limit of 24 trials per arm per original parent. [Replay](../tests/topology_family/a23_signed.py) reconstructs the most recent proved disjunction at each prefix. Each untested first member retains its full portion, including earlier bans. Tested members can contribute stronger requirements or explicit exclusions. The replay never infers an exclusion from a search failure.

For the matched study, take the **minimum realized trial count** of the four single searches at each parent. Give each single that many trials. Split the same number between two searches as evenly as possible, giving the first the odd query. Count both full queries even if identical. This is a retrospective prefix comparison. The stopping lengths would not be known before running the four searches. For the separate cap study, use up to 24 for each single or 12 per search in a pair. This second comparison can spend substantially more on the pairs because singles often stop early.

| Policy | Matched pivots | Matched upper | Queries under cap | Upper under cap |
|---|---:|---:|---:|---:|
| Marginal | 61,449 | 3.374257 × 10⁵³⁷ | 1,235 | 2.809283 × 10⁵³⁷ |
| Conditional | 60,253 | **1.157001 × 10⁵³⁷** | 1,294 | **6.147402 × 10⁵³⁶** |
| Reverse marginal | 22,424 | 8.813104 × 10⁵³⁹ | 756 | 8.813019 × 10⁵³⁹ |
| Shuffle | 48,868 | 1.759910 × 10⁵³⁹ | 1,058 | 5.885905 × 10⁵³⁸ |
| Marginal + conditional | 75,943 | 1.826301 × 10⁵³⁸ | 1,914 | 9.228099 × 10⁵³⁶ |
| Conditional + reverse | 41,149 | 1.428104 × 10⁵³⁸ | 1,719 | 3.661267 × 10⁵³⁶ |
| Conditional + shuffle | 65,618 | 7.151449 × 10⁵³⁷ | 1,883 | **2.578062 × 10⁵³⁶** |

[All policies and counting costs](A23-B23/d10-orders.tsv) · [By box and leave-one-out](A23-B23/d10-contrasts.tsv)

Conditional beat marginal on 34 parents, tied 44 and lost 18 at matched queries. Box 54 explains a large part of the difference. Only five boxes favor conditional in aggregate, and the total favors it after removing each box separately. At the 24-query cap the paired conditional and shuffled order beats conditional on 86, ties seven and loses three. At matched queries it wins only 37 and loses 56. This is evidence for spending the first queries on a conditional order and testing a second order when more budget becomes available. The comparison controls price queries. Pivot work, marginal construction, memory and elapsed time can differ.

## Why preserve an order that loses on its own?

[Combining all four longer proofs](A23-B23/d10-increments.tsv) on the common set, before applying forecast exclusions, gives the following sequence.

| Added order | Parents strictly reduced | Panel upper |
|---|---:|---:|
| Common pass | — | 2.683040 × 10⁵⁴⁰ |
| Marginal | 93 | 2.809283 × 10⁵³⁷ |
| Conditional | 15 | 6.137264 × 10⁵³⁶ |
| Reverse | 93 | 2.044068 × 10⁵³⁶ |
| Shuffle | 75 | 1.268032 × 10⁵³⁶ |

Reverse was weakest alone. It removed two thirds of the survivors of the two stronger orders. Its additional exclusion occurred on every nonempty parent. These increments depend on order. They are measured at full pooled cost.

The [filter implementation](../tests/topology_family/a23_filter.py) multiplies the signed sums, merges identical predicates, deletes zero-volume terms and compares the result with each standalone bound. Each expression is the indicator of an intersection of covers. A product with unchanged count can be dropped because its support is a subset of the previous finite set. Every final expression also agrees with summing its separate restrictions to the physical first-pass children.

## Counting and replay

Large disjunctions can induce difficult local inclusion-exclusion problems. The [standalone C++ counter](../tests/topology_family/a23_bans.cpp) computes the polynomial in lost arity on the immediate children of each required clade. Independent connected components multiply. For one choice of a maximal displayed forbidden set of size $w$, shift the degree by $w-1$, negate and multiply by the number of resolutions inside that set satisfying all internal bans. Evaluate the polynomial at the end by weighting degree $d$ with the number of binary resolutions of arity $n-d$.

One recurrence precomputes the interior multiplicities in increasing size and enumerates disjoint maximal sets. The other chooses an inclusion-maximal remaining event recursively and solves its internal constraints at that step. They must agree on every local count. Both use a shared containment representation. Separate [Python controls](../tests/topology_family/a23_bans.py) compare against the original counters on 512 random hierarchies and 512 local problems. The two paths reproduced identical effective counts across the 485 A22 regions. A [literal prefix audit](../tests/topology_family/a23_guards.py) checks 14,336 intersections. The research accelerator uses GMP and falls back to the original local recurrence for more than 128 bans. Setting A23_ENGINE=python selects the slower portable path for this stage.

## Global assembly and continuation

The [outside pass](../tests/topology_family/a23_outer.py) starts at the next 384 heaviest and 64 widest unused regions, 386 distinct. Split them in round-robin order over three independent queues. The [continuation](../tests/topology_family/a23_extend.py) then covers every non-panel region by three disjoint queues and expands the largest available region in each queue 160 times. An unchanged region remains on the ledger. It receives no further query in this round.

Attach each of the 96 filters and compute its surviving count in every associated child. Preserve each prior filter on all its descendants. The [priority pass](../tests/topology_family/a23_priority.py) gives each of three balanced queues 128 further steps. After every branch compute the intersection with the inherited filter before ranking new children. If that count equals the ordinary count the predicate is redundant throughout the child and can be dropped. A zero count removes the child. These are counts of a finite subset of a disjoint region, so neither conclusion relies on rounding.

| Stage | Regions | Boxes | Largest chart estimate | Candidate upper |
|---|---:|---:|---:|---:|
| A22 | 2,323 | 19 | 2.020 × 10⁶⁴ | 1.078695 × 10⁵⁴⁶ |
| Common wave | 2,376 | 19 | 1.515 × 10⁶⁴ | 2.366845 × 10⁵⁴⁴ |
| Outside pass | 2,716 | 19 | 7.576 × 10⁶³ | 3.509948 × 10⁵⁴⁰ |
| 480 further expansions | 3,078 | 19 | 3.788 × 10⁶³ | 2.683064 × 10⁵⁴⁰ |
| All four panel filters | 3,078 | 19 | 3.788 × 10⁶³ | 1.505574 × 10⁵³⁶ |
| 384 priority expansions | 3,343 | 19 | 1.776 × 10⁶³ | 2.377728 × 10⁵³³ |
| Apply all proved exclusions | **2,873** | **16** | **1.776 × 10⁶³** | **1.572348 × 10⁵³³** |

[Frontier](A23-B23/d10-frontier.tsv) · [Query costs](A23-B23/d10-branch-work.tsv) · [Exclusion attribution](A23-B23/d10-exclusions.tsv)

The [assembly](../tests/topology_family/a23_assemble.py) applies parent and child exclusions at their original addresses, including every later descendant, always taking a set union. Against the last branching pass they remove 470 regions and 33.87% of the remaining mass. The complete-join triple search alone removes eight regions worth 3.00958 × 10⁵³² candidates after earlier child exclusions. The outside pricing and integer reserve then remove 222 and 172 regions respectively. Boxes 55, 57 and 72 have no remaining candidate. Pricing earlier in the search might have saved work. The attribution table evaluates the same proofs at three checkpoints without claiming that the search would have chosen the same branches.

The result improves the A22 candidate upper by **6.86 trillion**. The largest chart estimate improves only 11.38-fold. The difference matters when choosing whether to target total count, peak chart size or a strict score proof.

### Files to carry forward

Use all three files in the [proof archive](../../ogi-phylo-results/larch3-A23-B23.7YViPMG3/proof/). Their hashes and all intermediate tables are in the [proof manifest](A23-B23/d10-proof.sha256).

* **leaves-15.tsv** is the disjoint explicit partition with ordinary counts. These alone give 1.138808 × 10⁵³⁹.
* **origins-15.tsv** records the original A22 address, the first-pass child if applicable, the applicable predicate and the effective count for each row. Join by box, piece and path. A dash in the filter column means no additional condition.
* **filters.tsv** gives 227 signed terms. Identify a predicate by the region's box and piece and the path in the filter column. On each new child intersect its own signs with every term of this predicate and sum with the stated coefficients. Never branch separately on the signed summands. The 230 affected regions use 56 distinct predicates. Ignoring these predicates would erase most of the count reduction.

The next 96 regions by effective count contain 76.48% of the upper. Start there, while keeping a separate queue for chart size. Boxes 43, 45, 46 and 53 account for most of the remaining mass. The [complete one-unit triple checks](A23-modes.md) apply to the particular earlier addresses tested. A new child can invalidate its parent's feasible point, which makes fresh checks useful on the child.
