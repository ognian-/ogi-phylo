# B24 · Pricing crossed offers at active and missing clades

22 December 2026 · [B23 baseline](B23-enrichment.md) · [Research archive](../../ogi-phylo-results/larch3-A24-B24.zSsgzIxi/enrichment/)

**The enlarged d10 menu has 6.0464548766 × 10¹²⁷ distinct trees at score 629, 2.23267 times B23.** These are rooted binary trees on 297 named tips with a fixed reference and unordered children. The synchronized product retained every B23 winner and found 3.3382796721 × 10¹²⁷ additional trees. This counts a constructed family. The unrestricted 628 question remains open.

* Combining fresh draws from the earlier and later B23 grammars mattered more than the change of partner. Alternating the histories gave 66.8% more growth than using only the later grammar at 750,000 fresh splits.
* Reserving 16,384 of those slots for new partners at active clades improved the marginal return on those slots by 60.2%. The gain across the whole portfolio was 0.277%. Choosing partners without checking the price retained much of the benefit.
* The site-57 shortcut from B23 predicted every sampled cross here. A domain check found another site, 372, and exhibited legal alternative responses that the shortcut would miss.

## Separating prices on fresh donors

The [protocol](../tests/topology_family/b24_enrich_protocol.txt) and [digest](A24-B24/b24-lock.sha256) preceded the draws. [S](A24-B24/b24-stale-prices.tsv) draws eight million fresh rotations from the first stage of B23. [V](A24-B24/b24-fresh-prices.tsv) draws another eight million from the final B23 grammar. Both use a common fresh seed and their own chart's state and product lists. At an eligible state we sample two adjacent binary productions. Their old tree joins $((x,y),z)$ beneath parent $p$. Their intact offer replaces them by $((x,z),y)$. For all unchanged interiors use the first stored child product recursively. Above $p$ use the first incoming product encountered in descending parent order. The [generator](../tests/topology_family/b24_enrich_draw.cpp) checks the source tree at 629 and prices the changed tree with the reference attached.

All proposals, including those from S, pay against every B23 permission. We [recoded](../tests/topology_family/b24_enrich_census.hpp) those seven inputs as the accepting B23 grammar with 11,316,480 named splits plus 143,635 dormant splits. The [inventory](A24-B24/b24-inventory.tsv) checks all source products and the original total of 11,460,115 distinct splits. An inactive old alternative remains free in all arms.

Of the [9,298,929 draws](A24-B24/b24-workspace.tsv) requiring a purchase, 7,372,634 whole rotations had price 629. At each proposed middle clade $m=x\cup z$, index each unowned lower rule $m\to x,z$ and each unowned upper rule $p\to m,y$ separately. A physical endpoint includes the donor history and the actual states of the two operands. For the upper endpoint these are the sibling $y$ and parent $p$ carrying its chosen exterior. Keep the first origin for each physical endpoint, including those from uphill proposals. Record every intact pair at the named level before deduplication. Never offer a cross if either source history drew those two named rules together, even once and at any price.

### Exact compressed calculation

Let the physical response $L_i$ join the two lower operands of row $i$. Let $U_j$ join the exterior and sibling of column $j$. Their leaf sets partition the reference and the named leaves. Let $d_s(i,j)$ be one when the two Fitch masks at site $s$ are disjoint, zero otherwise. The total price is the sum of the two accumulated costs and the $d_s$. For anchor endpoints $a,b$ chosen first in donor order,

$$
P_{ij}=P_{ib}+P_{aj}-P_{ab}+
\sum_s[d_s(i,j)-d_s(i,b)-d_s(a,j)+d_s(a,b)].
$$

Before computing the price blocks, propagate [single-site attainable masks](../tests/topology_family/b24_cross_domains.hpp) through the B23 accepting grammar. Union the masks produced by all child products. Traverse the chart in reverse for attainable exterior masks starting at the reference. Then widen each domain over all states with the same named span. The projection is exact for an individual site by substitution into accepting products. A dormant or missing middle can still be priced because the endpoints $x,z,y,p$ occur in the accepting grammar. The old S trees are covered by V from the B23 inclusion check.

For each candidate middle, combine those domains on the lower and upper sides separately and test the bracket on the product of the two attainable mask sets. A zero rectangle difference everywhere means that site's entire contribution is already included in the anchor prices. This test is invariant to the chosen anchors. If a site can have nonzero difference, retain it. No combination of projected masks across sites is presumed to exist in a tree.

The [operator](../tests/topology_family/b24_cross_price.hpp) groups the **actual** endpoints by anchored price and masks at all retained sites. Each block has exactly one price. Within it, discount the observed named pairs using their physical multiplicities. For every nonempty block we check the reconstructed price against an ordinary complete Fitch join. We additionally check every physical product of that block on small matrices with at most 256 products, and whenever the anchor price changed. Those direct prices only test the operator.

Within each block, order upper endpoints by decreasing donor volume. For a lower endpoint let $l=I(x)I(z)$ and for an upper endpoint $u=I(y)O(p)$ using inside and outside counts from the respective donor histories. For the crossed two-rule purchase rank by

$$
R_{\rm cross}=lu+lO_V(m)+uI_V(m).
$$

The receiving counts sum over all accepting states at the middle in the current V grammar, with zero used when absent. The score is $(l+I_V(m))(u+O_V(m))-I_V(m)O_V(m)$. At fixed lower endpoint it increases strictly in $u$. Thus the first admissible upper in a block suffices after skipping observed partners. Compare the resulting offers by exact integer exposure within a middle. Rank across middles by the leading binary mantissa with a deterministic tie break. Exposure is a heuristic for volume because compact states may contain other physical responses.

### The one-site test

| Middle relative to B23 | Matrices | Undrawn physical pairs | Pairs priced 629 | Matrices needing a correction site |
|---|---:|---:|---:|---:|
| Active | 285,876 | 15,720,237 | 15,147,399 | 158 |
| Dormant only | 107 | 4,421 | 4,352 | 0 |
| Missing | 16,803 | 225,619 | 215,896 | 1 |

The [matrix ledger](A24-B24/b24-pricing.tsv) uses scope codes 0, 1 and 2 in this table's order. It includes only matrices containing an undrawn pair. There were 15,950,277 undrawn physical pairs and 359,892 nonempty price blocks. The calculation used 442 residual site terms. This reduction in arithmetic leaves additional work to construct domains and classes and test named exclusions.

The [exact domain test](A24-B24/b24-mixing.tsv) certifies 302,627 of 302,786 matrices with no retained site. Each of the remaining 159 needs just one. [Coordinate 57](A24-B24/b24-coordinates.tsv) accounts for 133, including the sole mixed group at missing clades. The other 26 matrices, all at active clades, require **coordinate 372**. At the latter coordinate the 297 tips and reference contain 226 A, 6 C, 65 G and 1 T. Coordinates here are one-based in the 667-site input. The zero-based indices among the 312 variable sites are 26 and 134.

This distinction matters. The [observed residuals](A24-B24/b24-residual.tsv) changed **zero** prices on the sampled undrawn physical pairs. The domain test protects against other realizations at the same endpoint spans. A positive flag means that dropping that term is unsafe across the entire widened rectangular domain. It does not show that an undrawn pair in this stream changed price. Keep the domain test as the guarantee and choose the residual coordinates locally.

We checked this distinction with a [post hoc search at site 372](../tests/topology_family/b24_cross_witness.cpp). In all [26 exceptional active clades](A24-B24/b24-exceptions.tsv), the same named lower rule can produce A or {A,G} when its physical components are changed. Two different upper offers admit G and {A,G}. Neither named pair appeared intact in either draw stream. Their site disagreement matrix is

$$
\begin{pmatrix}1&0\\0&0\end{pmatrix}.
$$

Its alternating sum is +1. The other sites have zero alternating sums for all choices at these endpoints. Hence some attainable physical price matrices at these exact named offers require a correction, even though the observed representatives did not. The proof uses an existential mask witness at one coordinate for each component. It does not need to prescribe masks simultaneously across multiple sites. The exception ledger names source history and probe separated by a slash, with history 0 for S and 1 for V. The masks 1, 4 and 5 encode A, G and their union.

## One work budget

Every comparison shares the [same precomputation](../tests/topology_family/b24_enrich_select.cpp), including both proposal streams, full domain propagation, exact and blind crossing, all rankings and direct price checks. The two source histories each get the same number of draw attempts. We export all policy permissions in one deduplicated list, build one native chart and reprice each arm using one scan over exactly the same states and products. Even an unlicensed product receives a multiply-add with a zero operand. Equal work here means the common preprocessing plus an identical number of chart product visits and issued arithmetic operations. Integer sizes, zero operands and memory locality can affect elapsed time. This test compares the choices available to a joint controller. A standalone direct controller could omit the crossing and domain work, so we make no speed claim against that implementation.

The [seven policies](A24-B24/b24-selection.tsv) buy 450,000 one-rule and 150,000 two-rule rotations or grafts apiece. Distinct slots are enforced within a portfolio. S and V use whole neutral offers in decreasing historical receiving-span order from their own donor histories. For a one-rule purchase that score includes $lu$ and only the receiving term for the purchased rule. L uses pooled whole offers ordered by $lu$ alone.

For the other four arms alternate V and S in rank order, skipping repeated purchases. Hold the first 450,000 single and 141,808 double purchases fixed as G. This leaves 16,384 slots for 8,192 two-rule purchases. The [holdout manifest](A24-B24/b24-holdout.sha256) covers the selected menus and their physical origin and scoring ledgers.

* P continues the direct alternation.
* C selects the highest exposure admissible 629 cross at previously active middles, one per middle.
* F selects the highest exposure cross ignoring price on **the same middles as C**. The C and F purchases must both be disjoint from G and from prior purchases in their respective arms. This controls the choice of partner conditional on the clade selection.
* M selects admissible 629 crosses at missing middles.

Of C's 8,192 grafts, 3,141 combined the two histories and 362 used a donor whose intact offer was uphill. In F, 743 literal proposals cost more than 629. M used both histories 3,547 times and an uphill donor 1,380 times.


### Matched results

The [policy counts](A24-B24/b24-counts.tsv) use the B23 total as origin. G is the shared reference for P through M and buys fewer slots. The last two columns, in units of **10¹²⁵ trees**, compare the 16,384 final slots [with and without G](A24-B24/b24-marginal.tsv).

| Arm | Added splits | Growth over B23 in 10¹²⁷ trees | Tail over G in 10¹²⁵ | Tail alone in 10¹²⁵ |
|---|---:|---:|---:|---:|
| S earlier | 750,000 | 1.281751 | | |
| V later | 750,000 | 1.424795 | | |
| L pooled local | 750,000 | 1.894840 | | |
| G common | 733,616 | 2.365779 | | |
| P alternating intact | 750,000 | 2.376724 | 1.09447 | 0.52623 |
| C active crossed | 750,000 | 2.383314 | 1.75344 | 0.86871 |
| F same active clades, price ignored | 750,000 | 2.382356 | 1.65770 | 0.81917 |
| M missing crossed | 750,000 | 2.366097 | 0.03176 | 0.01578 |

Refreshed ranks V gained 11.16% more than S, but S still added 1.41166 × 10¹²⁷ winners on top of V. Of this, 4.01549 × 10¹²⁶ required both policies. The [intersection tests](A24-B24/b24-bins.tsv) show why it helps to retain the earlier donors. L also benefits from access to both sets of donors. It was weaker than the alternating P. This experiment does not isolate alternation from the rank formula in that comparison.

C gained 1.602 times as much as P on the last slots and 1.058 times as much as F. Of the 1.75344 × 10¹²⁵ additional winners for C over G, slightly over half required at least one G purchase. Adding C on top of P yielded 1.67933 × 10¹²⁵ additional winners, and adding P on top of C yielded 1.02036 × 10¹²⁵. The F arm still had 749,252 active purchases in the full chart despite allowing uphill pairs. A literal failure need not preclude profitable reuse of either permission. This single paired draw estimates neither an average treatment effect nor a confidence interval across seeds.

### Enlarging the constructed family

We also kept the union of purchases to measure total coverage. The [ownership table](A24-B24/b24-ownership.tsv) uses successive bits for S, V, L, G, P-tail, C-tail, F-tail, M-tail, X and E. Every control also permits all B23 productions.

* The direct portfolio combines S, V, L, G and P-tail, paying for 1,487,834 distinct splits.
* X greedily selects from all 294,665 neutral best crosses in exposure order, skipping collisions within X. It buys 280,132 pairs of fresh permissions. With direct purchases in hand, X contributes 275,111 further splits. The panels together comprise all purchases through X.
* E adds 3,200,000 fresh permissions from intact neutral offers, alternating the V, S and pooled local ranks. It skips any overlap with any earlier purchase. We use this same E for the expanded direct baseline, so that its ranking and selected permissions stay fixed when X is removed. This comparison measures a conditional contribution with unequal total capacities.

X added 3.34424 × 10¹²⁵ winners to direct. On top of expanded direct the same X added 4.27948 × 10¹²⁵, of which 2.06785 × 10¹²⁵ were available from X alone and 2.21163 × 10¹²⁵ required both. The additional C, F and M permissions outside this combination contributed 8.23939 × 10¹²² more. E alone added 1.95740 × 10¹²⁶, but another 2.45015 × 10¹²⁶ required E and the preceding panels together.

In all, 4,963,773 distinct fresh permissions brought the paid menu to 16,423,888. Of the fresh ones 4,963,025 occur in a winner. Native construction examined 19,525,658 joins and emitted 398,766 active states and 16,577,531 products. It charged 34,172,339,840 work units with a peak of 1,479,787,902 bytes. Native replay confirmed the result in 34,432,633,188 work units with a peak of 1,554,289,676 bytes.

The next control should hold both the receiving clade and history pair fixed and vary the physical responses, including newly drawn realizations at the 26 site-372 exceptions. It should also compare alternating histories with a pooled receiving-span order. A candidate for steering is to rank by the estimated *increment* in compatible receiver volume after earlier purchases, then check the next batch's realized joint contribution. The results here suggest that the choice of incumbent grammar can change that contribution substantially.

## Verification and replay

The previous and final paid menus both optimize to 629. Every control retains all of B23 and is contained in the union. Monotonicity then fixes its own optimum at 629. Its winners are exactly the accepted trees whose productions have a license in that control or were already paid in B23. This holds even when some permitted productions do not occur in any winner.

The [independent language audit](../tests/topology_family/b24_enrich_audit.cpp) attaches a bit per offering policy to each named split. It multiplies child counts for permitted products and sums alternatives in the deterministic accepting grammar. A split licensed by any surviving policy is allowed. To count the intersection of two policies, require permission on both sides for every production. Subtract the intersection to get each exclusive contribution. For two portfolios with counts $n_A,n_B$, the number of winners requiring their combination is $n_{A\cup B}-n_A-n_B+n_{A\cap B}$. The [synchronized language product](A24-B24/b24-product.tsv) measures old intersection, loss and gain in columns 16–18. That test is independent of permission filtering.

The [physical audit](../tests/topology_family/b24_enrich_physical.py) matched 32,792 origin rows to their probe IDs. It checked the selected tail crosses against intact pairs in both streams. For [38 examples](A24-B24/b24-literal.tsv) it independently rebuilt both source trees, the original offers and reciprocal grafts from the accepted grammars. This included [142 distinct Sankoff checks](A24-B24/b24-checks.tsv) and literal tree exports. History code 0 denotes S and 1 denotes V.

The [work ledger](A24-B24/b24-work.tsv) records operations rather than combining heterogeneous units into a time estimate. Domain cells count one site update for each of one inside and two outside traversals of every B23 product. The [native receipts](A24-B24/b24-meters.tsv) cover the pooled chart build and its independent native replay. Research pricing, physical checks and policy recounts are additional costs. The host was thermally throttled, so the timings should not be used to compare methods.

The [driver](../tests/topology_family/b24_enrich.sh) expects the unchanged A23 native executable, a fresh output directory and the results root. The research programs use C++20 with GMP and Python with assertions. They add no dependency to Larch3. The acquisition ran the stages separately, with physical checks and native pricing overlapping. The [portable manifest](A24-B24/b24-pins.tsv) omits times, path lists and the temporary machine-local binary cache of per-site domains. No second full acquisition has been run.

~~~bash
results="$HOME/github/ogi-phylo-results"
tests/topology_family/b24_enrich.sh "$results/larch3-A23-B23.7YViPMG3/integration/larch3" NEW_DIR "$results"
cmp NEW_DIR/pins.tsv publication/A24-B24/b24-pins.tsv
~~~
