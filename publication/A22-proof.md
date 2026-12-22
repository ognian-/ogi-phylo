# A22 · Which second proof excludes different trees?

[Campaign](A22-B22.md) · [A21 starting cover](A21-proof.md) · [Experiment fixed before branching](../tests/topology_family/a22_order_protocol.txt) · [Evidence](../../ogi-phylo-results/larch3-A22-B22.UlN4aieW/proof/)

On d10 the best single follow-up **returned to the parent and excluded the first proof's pivots from its candidate list**. Ordering the remaining clades by their marginal tree counts left 6,046 times fewer candidates on this panel than recursing on the largest surviving child. The original proof remains in force in both cases. Cheap, different orders can complement each other. The shuffled control won the two-order comparison, so the results do not establish that the singular vectors predict complementarity.

The unrestricted score interval stays **[628, 629]**. We bound how many named, rooted, unordered binary trees on 297 tips could attain 628. A count of survivors is an upper bound. Even a nonempty signed region can contain zero trees at the target price.

## From the previous record to a reusable cover

| Step | Explicit regions | Largest estimated chart | Candidate upper |
|---|---:|---:|---:|
| A21 | 1,126 | 6.927 × 10⁶⁴ | 2.851742 × 10⁵⁵⁰ |
| First pass on the heaviest 96 | 1,182 | 6.927 × 10⁶⁴ | 3.787869 × 10⁵⁴⁸ |
| Apply ancestor and child price exclusions | 1,132 | 6.927 × 10⁶⁴ | 3.787473 × 10⁵⁴⁸ |
| Intersect the five longer orders where affordable | 2,181 | 6.927 × 10⁶⁴ | 3.786800 × 10⁵⁴⁸ |
| Also branch on 162 other parents | 2,323 | 2.020 × 10⁶⁴ | 1.078697 × 10⁵⁴⁶ |
| Also enforce all orders implicitly | 2,323 available for branching | same explicit cover | **1.078695 × 10⁵⁴⁶** |

[Explicit totals](A22-B22/d10-frontier.tsv) · [Choices by root](A22-B22/d10-assembly.tsv) · [Implicit totals](A22-B22/d10-joint-count.tsv) · [Matched population comparison](A22-B22/d10-margins.tsv)

The two ordinary branching passes alone leave **1.185574 × 10⁵⁴⁶** trees. All pricing and extra orders together remove another 9.015% of that total. The overall reduction against A21 is **26,437-fold**. Nineteen boxes remain in the explicit cover. The 868 untouched regions account for 99.888% of the final upper. This is the main reason to move on to fresh parents. The peak estimate fell only 3.43-fold.

## A common first pass

Start at the [pinned 1,126 A21 regions](../tests/topology_family/a22_inputs.py). The heaviest 96 hold 98.67% of the previous bound. Acquire the original relaxation point for each. Seal the [triple forecasts](A22-modes.md) and the qualitative order protocol before [wave 12](../tests/topology_family/a22_wave.py). The order protocol names the policies and caps. The precise rank, scaling and shuffling choices for clades are exploratory. Only the 96 parent decisions in the separate forecast test were frozen numerically.

For a proposed list of clades, price the possibility of omitting all of them. A replayed strict lower bound above 628 proves that one must occur. Shrink the list by the same test. Distinguish the first present clade by requiring it and forbidding all earlier clades. The [standard queue](../tests/topology_family/a19_repack_branch.py) propagates the signs and stores the numerical proposals. Integer arithmetic checks the certificate or feasible point on the actual signs. The [first pass](A22-B22/d10-wave.tsv) made 1,600 tests, 755 strict, with 103,343 simplex pivots. It left 152 pieces on 94 parents. Keep the two empty parents throughout.

The [separate pass](../tests/topology_family/a22_outer.py) chose the next 160 heaviest and 16 widest unvisited regions, 162 distinct. Its [3,068 tests](A22-B22/d10-outer.tsv) gave 1,384 strict results and 304 surviving pieces, using 198,207 pivots. Both panels were selected from A21. The extra pass and the [50 exclusions](A22-forecast.md) enter only the combined result.

## Alternative orders on the same 96 parents

The [bounded queue](../tests/topology_family/a22_search.py) has at most 24 new price queries per parent. It saves the proof available after 12 and 24. Without a successful disjunction the whole source survives. Unpriced first members survive under their exact signs. An intersection takes both unions of required and forbidden masks. Since any tree belongs to at most one cell of each disjoint cover, summing the resulting products never duplicates a tree. The [explicit implementation](../tests/topology_family/a22_join.py) independently checks the tree count of each live product.

* **Follow** runs the queue on the largest surviving child and keeps the remaining children.
* **Marginal** returns to the original parent. Hold out the first proof's displayed pivots, then order by increasing number of trees displaying the clade within the parent. Intersect the answer with the first proof.
* **Direct, modes and shuffle** change that marginal order using the same historical data. No held-out pivot is forbidden on the resulting trees merely because it was excluded from the list of proposals.

The [ranking program](../tests/topology_family/a22_rank.py) takes 384 previously paid structural templates and 176 prior feasible points from A21. At point $p$ let $s_j(p)$ be the slack of base event $j$. For a template with event multiset $J_r$ and debit $d_r$, form

$$ V_{rp}=\max(0,d_r-\sum_{j\in J_r}s_j(p)). $$

Keep multiplicities, including repeated hub events. There are 18,162 positive entries. A debit valid on an old signed region may fail on a new one. The matrix can suggest clades but cannot license a row. Each new exclusion requires a fresh proof.

Let $g_{xr}$ sum, over the events in a template, the fraction of surviving options containing clade $x$. Let $v$ give the deficits at this parent. For direct use these coordinates as is. For modes project $g_x$ and $v$ into the leading eight left singular directions, which retain 93.68% of squared matrix energy. For shuffle permute the template rows of the basis with seed 22801. In each representation take the positive part of the dot product, discount by one minus the positive cosine with the summed exposures of the held-out clades, then normalize by the parent maximum. With resulting weight $w_x$, rank by increasing

$$ \log_{10}\!\left(\frac{\#\{\text{parent trees containing }x\}}{\#\{\text{parent trees}\}}\right)-3\sqrt{w_x}. $$

Round to ten decimal places and break ties by count and mask. Across the 96 parents there were 8,922 possible pivots, 172 held out, 8,750 left. The alternatives changed thousands of ranks but replaced just 6, 9 and 19 members of the respective first-eight sets. Prefix trimming still exposes differences farther down each list.

[Templates](A22-B22/d10-templates.tsv) · [Spectrum](A22-B22/d10-spectrum.tsv) · [Rank changes](A22-B22/d10-order-work.tsv) · [All sixteen outcomes](A22-B22/d10-orders.tsv) · [Paired results](A22-B22/d10-order-pairs.tsv)

| Policy after common pass | Tests | Pivots | Explicit product visits | Largest chart | Candidate upper on panel |
|---|---:|---:|---:|---:|---:|
| No further work | 0 | 0 | 0 | 1.212 × 10⁶⁴ | 1.068793 × 10⁵⁴⁵ |
| Follow | 1,104 | 73,823 | 790 | 3.030 × 10⁶³ | 1.216628 × 10⁵⁴⁴ |
| Marginal | 1,114 | 76,879 | 843 | 3.030 × 10⁶³ | **2.012163 × 10⁵⁴⁰** |
| Direct | 1,131 | 92,157 | 958 | 4.735 × 10⁶³ | 8.512592 × 10⁵⁴¹ |
| Modes | 1,112 | 86,515 | 755 | 2.368 × 10⁶³ | 2.679186 × 10⁵⁴¹ |
| Shuffle | 1,136 | 89,102 | 775 | 2.368 × 10⁶³ | 2.677297 × 10⁵⁴¹ |
| Marginal + direct | 1,881 | 153,518 | 37,819 | 2.245 × 10⁶³ | 9.594529 × 10⁵³⁹ |
| Marginal + modes | 1,873 | 149,693 | 38,741 | 2.245 × 10⁶³ | 1.336623 × 10⁵⁴⁰ |
| Follow + shuffle | 1,876 | 147,880 | 12,587 | 1.776 × 10⁶³ | **8.356551 × 10⁵³⁹** |

Marginal beat follow on 30 parents, tied 63 and lost three. The two shorter searches each have a 12-query cap. Early stopping makes their total realized work higher than one long search. Follow plus shuffle beat marginal on 45, tied 44 and lost seven. Modes beat direct on eleven, tied 79 and lost six. Shuffle beat modes by the same breakdown. These observations concern related regions of one dataset. The best pair is selected retrospectively from ten. No equal-time superiority follows.

## Enforcing more than two orders

For further branching we retain a fully explicit partition. Apply both lists of price exclusions once by set union. Try each 24-query cover in follow, marginal, direct, modes and shuffle order. Skip any step with more than 1,024 proposed products at that parent. Keep a replacement if it improves the tuple of count, largest chart and number of regions in lexicographic order. The independent recount of every region agrees with the resulting ledger. A skip can leave more survivors than a different order would have left on its own.

There is a useful exact shortcut for **counting**. Write $[N,B]$ for the indicator of trees displaying all required clades $N$ and none of $B$. Each unstrengthened run of consecutive first-present cells telescopes as follows.

$$
\sum_{i=1}^{k} [N\cup\{x_i\},B\cup\{x_1,\ldots,x_{i-1}\}]
= [N,B]-[N,B\cup\{x_1,\ldots,x_k\}].
$$

Indeed the left side chooses the first present member if any exists. The right side subtracts the all-absent case. The [compressor](../tests/topology_family/a22_signed.py) checks the literal masks, can restart after gaps and keeps other terms intact. Multiply by taking unions of both sets of signs. Cancel matching terms before counting. Coefficients can be negative, even though the entire expression is a zero-one indicator. This recovers the count without having to represent the surviving trees as separate positive pieces.

For all **1,536** parent-policy combinations the independently counted expression agreed exactly with enumeration of signed cells. Across the 15 follow-up policies, explicit intersections visited 290,387 products. Compression visited 4,742 and left 2,518 terms. These [operation counts](A22-B22/d10-telescope.tsv) exclude the cost of counting the individual terms. Compressed terms can have many bans. They alone give no new chart size estimate.

As an exploratory extension, [conjoin](../tests/topology_family/a22_conjunction.py) the common cover after price exclusions with **all five orders at both caps**. This includes every cover retained in the explicit assembly, even on parents where the product cap stopped further work. The direct Cartesian product would have 114,686,360,120,786,850 entries before pruning. We used 2,322 product visits and 165 final terms. Two counters using different clade containment routines agreed on every term. The [panel upper](A22-B22/d10-joint-roots.tsv) falls from 2.438185 × 10⁵⁴⁰ to 5.325010 × 10⁵³⁹, a further 4.58-fold reduction across five improved parents. The effect on the overall count is under 0.0002%.

## Reproduction and continuation

Run the [campaign driver](benchmark-a22-b22.sh) or its [proof stages](../tests/topology_family/a22_proof.sh) in the same order with the forecast files in place. The [manifest](A22-B22/d10-proof.sha256) covers the proposals, partitions and tables. The [small test](../tests/topology_family/a22_guards.py) checks 10,240 signed intersections, including incomplete pricing, and exercises interrupted runs. The [archive](../../ogi-phylo-results/larch3-A22-B22.UlN4aieW/proof/) holds the full per-root comparison and signed expansions.

Use the explicit file **leaves-13.tsv** to start new searches. Preserve **conjunction.tsv** separately. The signed expansion replaces only the 96 original parents identified by the assembly ledger. Require both the old implicit predicate and the new child signs when taking credit for both bounds. A signed summand cannot be treated as a physical region. The top 96 explicit regions now contain 97.81% of that ledger's mass. Target them before investigating another very small residual on the current panel.
