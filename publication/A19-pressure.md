# A19 · Joint projections and conditional prices on d10

22 December 2026 · [Campaign](A19-B19.md) · [Derivation](A19-projections.md) · [Reference calculations](A19-repacking.md) · [Native implementation](../src/topology_family_pressure.cpp)

## What is proved

The score interval on d10 remains **628–629**. The target throughout this calculation is the lower endpoint. An upper cover counts every named rooted binary refinement still consistent with necessary tests. It can contain trees whose scores exceed the endpoint. All intervals and counts include the original reference edge.

The [native command](../tests/topology_family/a19_pressure.sh) replays the score certificate against the witness and reconstructs the prices. In census mode it reports implications assuming a tree at the verified lower endpoint. In signed mode it recounts each supplied domain, checks its initial profile, computes new necessities or an exclusion and publishes the resulting domains as deltas. The verifier derives the complete output again and compares the bytes. A signed domain file alone makes no claim to disjointness or global coverage. The d10 experiment uses the [A18 assembly](A18-transfer.md) including its carried exterior, pinned by SHA-256. The [independent calculation](../tests/topology_family/a19_repack.py) checks this pin, all 134 parent totals and the exact site balance of the underlying dual.

| Dataset | Endpoint | Remaining numerator units at scale 100,000,000 | Eligible paid supports | Minimum tight | Individually forced |
|---|---:|---:|---:|---:|---:|
| d2 | 493 | 92,039,285 | 123 | 83 | 0 |
| d6 | 853 | 92,734,374 | 246 | 189 | 2 |
| d10 | 628 | 99,996,638 | 57 | 23 | 0 |

For d10 the raw objective is 62,700,003,362. An eligible support has distinct unit-weight coordinates whose baseline plus paid right-hand side equals its observed joint vertex count minus one. Identical supports share a weight. Every non-tight support costs at least that weight. Spending the remaining numerator on the cheapest possible such failures gives the cardinality guarantee. Forcing a specific support requires its weight to exceed the remaining budget strictly.

## What each signed step checks

1. Form the observed projected graph including the reference. If the count lower bound is tight, every unit change joins observed labels, and these changes form a spanning tree. Root at the reference component. Each proper descendant union gives a required named clade. Enumerate the complete single-site state trees. For a block, use graph bridges alone or a complete list of at most 5,000 spanning trees. The native enumerator partitions the remaining completions by the first missing free edge of a known spanning tree. It makes a counting pass before writing any alternatives. If the cap is exceeded, only graph bridges can be used. No truncated intersection can force a cut.
2. Remove an alternative when a cut crosses a required clade or equals a banned clade. If no single-site alternative survives, that site pays at least one excess. Charge its residual capacity and any positive row slack forced by the excesses. Within a paid row, a missing joint realization adds one unit of slack only if the previous calculation charged none. Each round recomputes from the original objective.
3. Reject strictly negative remaining budget. A surviving uncharged support heavier than the remainder must be tight. Promote cuts common to **every** live alternative of each such support. Crossing implications give a contradiction. Otherwise require all new clades together. Iteration terminates because each productive round adds a new proper clade. The first-pass test and iteration use the same pricing logic.
4. Count admissible named refinements and estimate the largest remaining chart. Every output is conditional on the supplied premises. The fixed-point screen makes no assertion about the existence of a tree realizing all surviving projections simultaneously.

The graph encoding handles up to 32 coordinates per support. Larger rows still participate in the ordinary slack calculation. The native bounds are 128 joint vertices and 512 edges. Exceeding representation or work limits stops the command without publishing a result. The subset-count control uses the smaller binomial index. A development run stopped as soon as an intermediate coefficient exceeded 5,000, omitting four feasible d10 families. The corrected replay uses the final coefficient, including the case $\binom{16}{11}=4368$.

## Native results

[Exact counts, work and memory](A19-B19/d10-pressure.tsv) · [Reconstruction checker](../tests/topology_family/a19_pressure.py)

| Arm | Fully listed | Budget failures | Crossings | Narrower survivors | Retained fraction of A18 |
|---|---:|---:|---:|---:|---:|
| Bridge only | 0 | 0 | 0 | 1 | ≈1 |
| Subset cap, once | 42 | 115 | 64 | 618 | 0.694298862381 |
| Subset cap, stable | 42 | 285 | 64 | 448 | 0.694298847689 |
| Tree cap, once | 47 | 115 | 64 | 645 | 0.650329502216 |
| Tree cap, stable | 47 | 285 | 64 | 475 | 0.650329487524 |

All 11,155 piece outcomes and 12,420 pricing rounds matched the independent enumeration. The closest strict rejection in the 42-family first pass misses by 716,419 at box 96, piece 52. The [four-tip regression](../tests/topology_family/a19_pressure.cmake) checks that equality survives, corruptions are rejected and a stopped computation publishes nothing. Stable closure takes at most three rounds. The five further complete families matter much more for total count than the 170 extra budget rejections. Neither reduces the largest chart here. The fixed 47-family arm leaves $4.79373514\times10^{591}$ candidates and requires 8,789,313,612 producer work units, including the score proof.

## Intersecting two search histories

The [repacking study](A19-repacking.md) closes 1,826 of the 1,882 surviving domains. Use the same remaining 56 as common parents. One search uses the disjoint first-present disjunctions described there. The second follows the fractional prices on binary sites. A split comes from a legal unfixed binary character. For a fractional site excess $v$ rank the two-sided test by the smaller of $1-v$ and $v+\sum_j (1-v_j)_+$ over currently crossing binary sites. Visit presence then absence, with at most 16 splits per original parent. This is a proposal rule. Replay checks the parent budget, legal split, complete branching and integer price on every claimed exclusion. The optimizer's floating-point ranking and pivot counts are diagnostics.

| Step | Open domains | Candidate upper |
|---|---:|---:|
| [Binary search](A19-B19/d10-binary.tsv), 788 splits | 462 | $6.56877327\times10^{590}$ |
| [Three disjunction waves](A19-B19/d10-repack-branches.tsv) | 199 | $4.81204533\times10^{569}$ |
| [Intersect at common parents](A19-B19/d10-products.tsv) | 1,393 | $4.81202067\times10^{569}$ |
| [Reprice the intersections](A19-B19/d10-intersection.tsv) | 1,031 | $3.80990140\times10^{569}$ |

Of 2,528 same-parent pairs, 1,393 were compatible. Because both covers are disjoint, every surviving tree has exactly one address in each and at most one product address. For each product take the union of its required clades and the union of its bans. Recount each domain, and check its marginal totals against both parents. Merely intersecting eliminates about five parts per million. Recomputing the prices with both ancestries excludes 362 additional cells and eliminates another **20.8%**. The largest estimated chart stays unchanged at $1.02595\times10^{68}$.

The [next comparison](A19-B19/d10-follow.tsv) visits the heaviest 16 domains of each cover. The direct continuation leaves $1.88273\times10^{566}$ and the product continuation $3.24673\times10^{566}$. Matching visits does not match cost. The two histories split different regions, so a fixed number of visits covers different proportions of the search space. The product computation also paid for the binary search and 1,393 extra price solves.

For each **original** parent we may choose whichever complete cover is smaller, breaking ties by chart size and number of pieces. This operation is safe because the original parents are disjoint. Never splice selected children without their siblings. [Parent choices](A19-B19/d10-choice.tsv) leave $8.70546\times10^{565}$ candidates. The [continuation](A19-B19/d10-preserve.tsv) revisits 48 heaviest domains per round for three more rounds. The [final ledger](A19-B19/d10-frontier.tsv) lists only nonempty boxes.

The seventh wave leaves **1,077 domains across 20 boxes**, with $1.65041794\times10^{558}$ candidate refinements and a largest estimated chart of $3.32483\times10^{66}$ cells. This is a $4.46629\times10^{33}$ reduction in the cover and a 20,480-fold reduction in the largest chart relative to A18. Boxes 43, 53, 45, 46 and 44 contain 77.51% of the remaining count. Box 55 has the largest chart. A schedule for reducing total count and a schedule for bringing the most costly chart within reach will therefore prioritize different branches.

## Replay

Run the [campaign script](benchmark-a19-b19.sh) or the pressure, repacking and binary scripts in that order. The latter two are independent research calculations. They use earlier verified inputs and arbitrary-precision integer arithmetic. Replaying the supplied prices needs no LP solver. Optional refitting uses the SciPy environment in the [repacking instructions](A19-repacking.md). The [binary replay](../tests/topology_family/a19_binary.py) also recounts through a separate immediate-child decomposition using the older inclusion-exclusion polynomial and rejects five mutations. The [continuation driver](../tests/topology_family/a19_binary.sh) pins all predecessor tables. Altering a ranking, seed or solver can produce a different valid search and requires a new audit.
