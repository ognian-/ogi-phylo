# A33 · Growing tight d10 projections

[A32 baseline](A32-proof.md) · [Global upper by stage](A33-B33/d10-stages.tsv) · [Ten parent histories](A33-B33/d10-targets.tsv) · [Next priorities](A33-B33/d10-priorities.tsv)

**The upper bound on the number of d10 topologies scoring at most 628 fell 66.87%, from $4.7718634\times10^{503}$ to $1.5808096\times10^{503}$.** All ten targeted bounds improved. Six parents closed by integer search and the other four lost most of their remaining weight after splitting on priced clades. The ledger now has 1,440 positive parents and 1,767 signed child addresses. The score interval remains **628–629**.

| Stage | Upper on the ten targets | Upper on all parents |
| --- | ---: | ---: |
| Incoming A32 | 3.1910621e503 | 4.7718634e503 |
| Five requested integer searches | 2.6084896e503 | 4.1892910e503 |
| Five additional integer searches | 1.8938504e503 | 3.4746518e503 |
| Refit surviving groups | 1.6930207e503 | 3.2738221e503 |
| 48 signed decisions | 8.1885830e497 | 1.5808096e503 |
| Finer intersections and integer tests | 8.1874189e497 | 1.5808096e503 |

The candidate population consists of unordered rooted binary topologies on all 297 named observations with a charged reference edge, at score at most 628. Equal sequences keep distinct names. A positive upper bound permits an empty family. We have a construction at 629.

## From the six-site obstruction to a propagator

For a set $S$ of columns let $N(S)$ count the distinct observed tuples **including the reference**. Let $f_i$ equal the number of states in column $i$ minus one, and $e_i$ its excess. Choose an optimal extension for each character on one tree. Cutting all edges where any projected character changes leaves at least $N(S)$ components. Thus

$$\sum_{i\in S}e_i\ge N(S)-1-\sum_{i\in S}f_i.$$

At 374 the previous terminal paid six excesses on $(471,489,570,585,600,653)$. The 17 charged tuples and nine individual changes require seven. We [verified](../tests/topology_family/a32_terminal.py) that all 62 nonempty proper subsets pass the same test. We installed the six-site row on every target before searching and repriced the affected branch. We also retained both projected inequalities from A31 and the single-triple inequality from A32 wherever the archived clade signs license them.

When $S$ attains equality, let $c$ range over its cells. Adding column $k$ creates $\Delta_k=\sum_c (|k(c)|-1)$ extra cells, where $k(c)$ is the set of observed states in that cell. If $\Delta_k>f_k+e_k$, the enlarged set rejects the allocation. If equal, grow again.

The [search](../tests/topology_family/a33_grow.py) stores one 12-bit field per replicated pattern representative. For any cell, take the bitwise union of its rows for each of the four possible states. Summing these presence fields and subtracting one gives every column's contribution to $\Delta$. The tested field is $1024+f_k+e_k-\Delta_k$. At most 297 splits and at most 628 paid changes preclude carry or borrow between fields. The 1024 bit vanishes on a strict violation. Recheck every retained row on the original columns, including the reference, after deleting unnecessary sites.

Begin with tight triples having positive excess at each site and a pair with positive grid excess. Try every pair of seeds as one union. Separately add each zero-excess site preserving tightness, then each pair preserving tightness both singly and together. Try every unused site from the seed and both extension levels. Retain up to 16 distinct reduced rows per allocation. This is a limited search. The inequalities it finds apply on all d10 addresses.

On the same allocations run the [direct joins](../tests/topology_family/a32_join.py). At a tight triple, contracting unchanged edges leaves a spanning tree on its observed Hamming graph. Join supports from pairs of triples sharing two columns, matching the common excesses and checking all clade requirements, prohibitions and crossings. As in A32, allow up to 5,000 trees per triple and 350,000 products per pair. A failed trial with the current vector gives no row until the complete signed join certifies an inequality.

| On the same 22 allocations | Main five | Exploratory five |
| --- | ---: | ---: |
| Tight triples | 1,194 | 193 |
| [Direct support joins](A33-B33/d10-probes.tsv) completed / proposed | 4,346 / 5,267 | 681 / 843 |
| Incompatible joins among those completed | 0 | 0 |
| [Seed unions](A33-B33/d10-growth.tsv) checked | 37,479 | 6,128 |
| Single-column marginal tests | 251,796,762 | 39,501,190 |
| Separating sets / new rows | 2 / 1 | 0 / 0 |

All 1,387 seed occurrences admitted enumeration under the per-triple limit. Of the proposed joins 1,083 exceeded the product limit. The union tests found no violation. Both [growth witnesses](A33-B33/d10-rows.tsv) at 374 used two tight zero-excess additions followed by a third site. The first reproduced the six-site obstruction. The second started from $(489,575,600)$ before visit six. Deleting 575 left 14 charged cells with floor eight, so

$$ e_{171}+e_{426}+e_{468}+e_{489}+e_{600} \ge 5.$$

The point paid four. Growth took 81.29 CPU seconds and direct joins took 4.49. They search different obstructions. A direct support incompatibility can persist when the joined set pays its cell bound. The [small A32 example](A32-proof.md#verification-and-replay) illustrates the support test.

## Integer returns and their cost

[Restore the old covers](../tests/topology_family/a33_frontier.py) by replaying the recorded prices with each prior inequality installed at its original time. The 12, 12 and 15 boxes at 374, 499 and 952 carry forward 2,077, 815 and 1,099 previous node prices. Start 353 and 1205 at their whole parents. These five targets accounted for 49.40% of the A32 bound.

A box bounds integer site excesses, physical display indicators and choices of projected event alternatives. Scale prices by $10^{10}$. Subtract each nonnegative dual combination from the site cost and minimize each residual coefficient on its interval. Only a value strictly above 628 excludes a box. Otherwise keep a complete binary split or return an admissible integer allocation for separation. Returning an allocation keeps its box pending. Only closing every box removes the parent.

Each visit to the main panel can use 383 prices. Allow 1,535 prices and 16 visits at 374, 1,023 prices and 12 visits each at 499 and 952, and 767 prices and 12 visits each at 353 and 1205. Stop on exhaustion, a surviving allocation or either limit. Submit each pending terminal at the beginning of a visit to both projection methods and the existing support and quartet separators. Keep the union of the proved rows, removing duplicates.

The exploratory extension took the next five parents in decreasing A32 order, a further 17.47% of the incoming bound. Each had up to 191 prices over six visits of at most 127 prices.

| Rank | Incoming bound | Visits | New prices | Strict exclusions | Open boxes |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 374 | 7.3748e502 | 8 | 1,535 | 767 | 7 |
| 499 | 5.6669e502 | 5 | 1,023 | 512 | 9 |
| 952 | 4.7054e502 | 12 | 766 | 379 | 12 |
| 353 | 3.2121e502 | 1 | 27 | 14 | 0 |
| 1205 | 2.6136e502 | 1 | 17 | 9 | 0 |
| 944 | 2.4605e502 | 2 | 108 | 54 | 0 |
| 241 | 2.0474e502 | 1 | 3 | 2 | 0 |
| 1312 | 1.5428e502 | 1 | 11 | 6 | 0 |
| 1527 | 1.1914e502 | 3 | 191 | 87 | 16 |
| 1075 | 1.0957e502 | 1 | 27 | 14 | 0 |

The [integer visits](A33-B33/d10-integer.tsv) spent 808,277 solver pivots for 3,708 prices, 1,842 splits, 1,844 strict exclusions and 22 allocation returns. Solving and checking the search visits took 1,396.73 CPU seconds in acquisition. Restoring and configuring the ten models took another 30.95. The existing separators took 40.11 CPU seconds and installed 28 support and 18 quartet inequalities. The main panel retired 12.21% of the incoming bound, then the five-parent extension retired another 14.98%.

The [dependence check](../tests/topology_family/a33_meter.py) removes each class of new rows from each recorded dual, keeping all other multipliers fixed on the same box. The counts measure how many particular prices lose strictness. Different row classes can affect the same price. A newly fitted dual could recover that loss.

| [Removed from the saved dual](A33-B33/d10-payments.tsv) | Prices using the rows | Strict among them | Ceased to be strict |
| --- | ---: | ---: | ---: |
| Six-site inequality | 267 | 137 | 116 |
| New five-site inequality | 14 | 4 | 3 |
| Both | 274 | 140 | 118 |
| A32 single triple | 163 | 89 | 47 |
| Transferred A31 joins newly installed | 7 | 4 | 1 |
| New support cuts | 1,048 | 511 | 450 |
| New quartet cuts | 331 | 171 | 85 |
| All rows added in A33 | 1,588 | 789 | 633 |

Removing the six-site inequality lost 86 exclusions at 374, 26 at 499, one at 1205, two at 241 and one at 1527. The two at 241 account for the entire three-price proof after its first split.

## Signed groups and immediate moments

All ten targets enter the initial signed comparison before applying the integer results. Reconstruct the [signed indicator](../tests/topology_family/a33_groups.py) of each child from its authenticated A27 terms. Group by identical required clades and partition by decisions on forbidden clades. At 353 three groups cancel completely. Each has zero net mass and no positive region. Keep these records in the ledger. Verify disjointness and positive unit weights on the remaining regions.

A certified predicate has the form $w(T)\ge h$ with nonnegative integer display fees. Bound the total downward rounding loss over mutually compatible marks before using the threshold. Compare a scalar count capped at 75,000 products, 400,000 scans and 40,000 slots with integer moments at scales 2, 4, 8, 12, 16, 24 and 32. Each hit contributes at least $2^h$ to the sum of $2^{w(T)}$. Divide the sum by $2^h$ and round down. Apply the smallest available upper immediately.

The ordinary moments relax all prohibitions after the price is fit. At scale eight also compute the [signed weighted sum](../tests/topology_family/a33_signed.py). In the expansion over compatible clade selections, a payable mark contributes $2^w-1$, a forbidden mark contributes $-1$, and the latter coefficient takes precedence if both apply. Contract the selected maximal clades and multiply by the internal counts. Apply the input signs to the exact sums **before** dividing by $2^h$. Require agreement in two traversal orders. Each has limits of 500,000 products and 200,000 coefficient entries. The work table sums both traversals for successful requests and includes time spent on refusals. A refusal leaves the earlier cap unchanged.

The 295 terms in 64 groups gave 5,612 disjoint positive regions. Of 45 groups entering the [common price comparison](A33-B33/d10-common.tsv), scalar tails reduced 36 group bounds and set 31 to zero. Immediate relaxed moments reduced five more. The [exact signed sum](A33-B33/d10-signed.tsv) finished on 38 groups and reduced two bounds further in 12.37 CPU seconds including seven refusals. Before crediting the integer work, only 241 and 1312 beat their incoming parent bounds, to 2.3992e498 and 1.0158e502 respectively. Both improvements came from scalar tails and both parents closed in the integer search.

[Screen](../tests/topology_family/a33_screen.py) each eligible region by the new price and the two earlier parent prices. For each nonempty subset of those predicates, use maximum compatible fees to test whether a required total is attainable. A mark becomes mandatory if omitting it fails a test. Keep earlier mandatory marks. Recompute the common signs of the surviving regions and refit with all earned rows, transferring the unconditional growth rows across addresses. Retire completed parents before selecting any follow-up. Of 2,180 [regions checked](A33-B33/d10-pieces.tsv), 1,977 survived. This took 1,089,026 slots in 29.48 CPU seconds, with no refusals.

The [priority queue](../tests/topology_family/a33_refine.py) uses the largest remaining bound capped by the parent and ancestors. Split on the highest-priced display, separating absence and presence. If no display is priced, bisect the list of disjoint regions. Rejoin using the lesser of the existing cap and the children's sum. Allow 48 decisions and a depth of twelve.

[Every decision](A33-B33/d10-actions.tsv) was a display split. Of 48, 35 reduced the selected node's own bound at the split. [Keeping the same decisions](A33-B33/d10-pricing.tsv), we recomputed each parent cap with only scalar tails, only moments, then with both. This measures the effect of reading the same [prices](A33-B33/d10-refined.tsv) in different ways. A queue using only one test might choose different displays.

| Rank | Decisions | Fits | Scalar tails | Moments | Both |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 374 | 4 | 9 | 7.3748e502 | 2.7012e496 | 2.7012e496 |
| 499 | 13 | 28 | 5.6669e502 | 3.0153e499 | 4.1581e496 |
| 952 | 22 | 45 | 4.3690e497 | 1.2725e499 | 4.3690e497 |
| 1527 | 9 | 19 | 1.1914e502 | 3.6338e498 | 3.1337e497 |
| **Total** | **48** | **101** | **1.4233e503** | **4.6539e499** | **8.1886e497** |

The hierarchy and incoming caps alone gave 1.8938504e503. At 499 the two methods helped on different subtrees. In group two the scalar query refused route `r10`, where moments gave 4.333e479. On `r11111100` the scalar cap was 4.113e496 against 2.970e499 from moments. Using both cut the moments-only upper for 499 by a factor of about 725. At 952 the scalar tests alone matched the combined result. The [cost ledger](A33-B33/d10-work.tsv) gives 76.48 CPU seconds for 45 common fits, followed by 0.90 for scalar reads and 2.50 for moments. The 101 later fits spent 108,243 solver pivots and 197.15 CPU seconds. Scalar reads took 7.05 seconds including 34 refusals. All seven moments together took 7.00 seconds.

### What the integer returns revealed

A [separate check](../tests/topology_family/a33_terminal.py) intersected every [returned allocation](A33-B33/d10-returns.tsv), including the carried 374 allocation, with each surviving region of its own parent. Of 9,637 possible pairs, 39 respected the assigned clade indicators and crossings. Site floors on the combined hierarchy left 31. These are necessary tests. They do not prove that the allocation is realizable.

Two of the 23 allocations failed on the assigned displays alone. At 952 the first return paid three excesses at site 69. Three displays together force at least four. The first return at 1527 underpaid sites 69, 171 and 603. Each [display set](A33-B33/d10-display.tsv) was reduced until removing any one mark lost the violation. If the parent's floor is $l$, the raised floor is $h$ and the displays are $y_j$ for $j\in D$, the following inequality is valid on that parent.

$$ e_i \ge l+(h-l)\left(1-\sum_{j\in D}(1-y_j)\right). $$

The last allocation at 952 reached the visit limit before another branch could use it. A separate 11,728,606 marginal tests and 206 direct joins yielded no violation. Three [quartet cuts](A33-B33/d10-terminal.tsv) each beat it by one. These and the four display conditions earned no credit in the current bounds.

## One topology, one assigned box

For each actual tree take the optimal excess at every site and set each represented display indicator to its actual truth value. Choose one legal assignment of any auxiliary grants. This puts the tree in one pending box. Its signed row and all display decisions are unique. This gives a nonnegative table of assigned counts for every such choice.

[Condition each box](../tests/topology_family/a33_condition.py) by its fixed displays, the row signs, obligatory zero-excess projections and site floors on a mandatory hierarchy. Iterate forced clades until stable or contradictory. A fixed indicator pays its exact signed coefficient in the branch dual. On free marks keep positive fees. For each cell try the branch predicate, the signed row predicate and their sum before rounding. Take the smallest moment at scales 4, 8, 16 and 24. At each root intersection [fit another price](../tests/topology_family/a33_tight.py) with newly licensed inequalities and conditional floors under the signed hierarchy.

The [flow graph](../tests/topology_family/a33_flow.py) splits the candidate mass down the row tree respecting every ancestor cap. Give each column its own reversed copy of that tree. Send each leaf's assigned counts up the corresponding copies subject to all intersection caps. At the top each column also pays its standalone box bound. Every actual assignment induces a feasible integral flow. Any cut therefore upper-bounds the number of topologies. Verify the computed cut against a flow of the same value and check every capacity and conservation equation.

Compare root rows with the first two levels of signed refinements. Finally [partition](../tests/topology_family/a33_reduce.py) the positive root intersections with up to 15 new score prices each. Remove a cell only if its entire partition is excluded. Its parent box remains available to other groups.

The [44 open boxes](A33-B33/d10-box-work.tsv) needed 13,622 pivots and 12.26 CPU seconds to fit. The 229 intersections and standalone evaluations took 21.83 CPU seconds for 2,712 moment calculations. The extra 53 conditional fits took 17.37 seconds and 17,827 pivots. None of their prices used any extra row. They did not improve a [parent cut](A33-B33/d10-boxes.tsv).

Neither the standalone box sums nor root or first-level intersections beat the signed queue on their own. At 374 the second level cut 2.7011977e496 to 2.6895590e496. The [inner searches](A33-B33/d10-inner.tsv) spent another 113.02 CPU seconds and 119,602 pivots for 563 prices and 200 strict exclusions. They closed 17 of 53 root intersections. This included all nine boxes for the first group at 499, retiring 2.3748802e490 from its parent cap. The other eight closures did not change a parent bound.

## Replay

[The ledger](../tests/topology_family/a33_report.py) preserves the full denominator of 2,092 parents. A parent's bound can improve without reducing any individual signed child volume. The [limits](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/proof/limits.tsv) carry the new parent bounds and the [domains](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/proof/domains.tsv) retain the original arithmetic of every surviving address.

[The literal controls](../tests/topology_family/a33_literal.py) tested 23,040 packed marginal changes and 1,748 reduced inequality witnesses. All 128 signed weighted sums agreed with explicit enumeration on 945 rooted six-tip topologies. The conditional prices held on all 352 feasible points in the small integer cases. Another 158 joint display conditions passed 113,010 literal inequalities. All 192 nested tables matched direct enumeration and 26 improved strictly upon the coarser cut.

From the research checkout use Bash, Python with NumPy and the sibling results archives.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A33-B33.E0k2xWC6/proof"
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/a33_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a33_proof.sh --check "$out" "$data"
~~~

On the published archive the [driver](../tests/topology_family/a33_proof.sh) authenticates all 88 [receipts](A33-B33/d10-proof.sha256). The ledger uses the archived prices, partitions and moment records. Its 13 deliberate corruptions of addresses, visits and price sequences were all rejected. Deep replay also reconstructs each paid price, signed join, growth test, conditional restriction and count. Omit the mode and choose a fresh directory to reuse the saved proposals and remeasure the signed group queries. For new proposals set `A33_REFIT=1` and `A33_FIT_PYTHON` to an interpreter with highspy, SciPy and NumPy. Solver versions may change the search. CPU times include intermittent clock throttling on a shared machine.

The ledger passed in 13.85 seconds of wall time and full replay passed in 328.93 seconds. A separate fresh-directory run took 204.91 seconds. Of the 88 tables, 79 matched byte for byte. The other nine differed only in timing fields. All parent bounds, signed addresses and work counters matched exactly.

## Next priorities

Start with [1466, 586, 1546, 1440 and 936](A33-B33/d10-priorities.tsv), together 27.35% of the remaining upper. Carry the [A29 results](A29-proof.md) at 586 and 1546. In particular only the third group at 1546 retained positive weight. A second panel of 1327, 372, 2106, 497 and 828 brings the combined share to 46.33%. Parent 372 has two signed children. Preserve both before recombining.

Try short integer passes first. Price the remaining signed groups using scalar tails and moments together before purchasing long integer searches. Retain the five-site and six-site inequalities at all addresses. Test joint display floors where returned allocations survive the unary tests. Charge further intersection fits only where a small conditional exclusion can alter the current cut. At 952 recheck the three quartet cuts if its stack is resumed.

For independent physical trials, [site 652](A33-B33/d10-pressures.tsv) occurred in new rows at all five parents that generated them. Site 448 appeared in 28 rows, site 600 in 24, and site 489 in 22. These frequencies suggest an ordering for an equal-work test. They carry no proof weight.
