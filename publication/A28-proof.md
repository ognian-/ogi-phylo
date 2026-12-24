# A28 · Two clade prices on one d10 tree

[Starting proof](A27-proof.md) · [Planned comparison](strassen-A28.md) · [Price stages](A28-B28/d10-price-stages.tsv) · [Matched prefixes](A28-B28/d10-price-match.tsv) · [Bills](A28-B28/d10-price-cost.tsv)

The target is a **named rooted binary topology scoring at most 628**, with unordered children, the reference edge charged and all 297 tips distinct. The known construction scores 629. The upper bounds below measure how many trees might still score 628. They allow the possibility that no tree does.

## What changed with pricing alone

**The two-price calculation leaves at most $1.868819\times10^{508}$ trees**, rounded up, a 14.03-fold reduction from A27. It improves 2,065 of 2,092 parent caps and closes 559 parents. The separate integer branch rules out the two large parents at ranks 1,896 and 1,844. See [A28 cuts and combined accounting](A28-cuts.md) for the integrated bound.

| Caps retained | First 73 | All 2,092 | Closed in all |
|---|---:|---:|---:|
| A27 effective | $1.829618\times10^{509}$ | $2.621137\times10^{509}$ | 0 |
| Tight blocks | $2.849404\times10^{505}$ | $3.854308\times10^{508}$ | 462 |
| Also conditional floors | $6.408762\times10^{504}$ | $2.368930\times10^{508}$ | 559 |
| Also one extra single | $6.039427\times10^{504}$ | $2.348534\times10^{508}$ | 559 |
| Singles plus equal sum | $5.901769\times10^{504}$ | $2.332128\times10^{508}$ | 559 |
| Singles plus cover | $5.901294\times10^{504}$ | $2.202693\times10^{508}$ | 559 |
| Singles plus direct joint | $5.495286\times10^{504}$ | $1.879762\times10^{508}$ | 559 |
| Best by address | $5.494851\times10^{504}$ | $1.868819\times10^{508}$ | 559 |

The displayed stages are approximate. [Exact integers](A28-B28/d10-price-stages.tsv) give every sum. All 73 first addresses improve, 12 close and 21 gain again beyond the single prices. Across the full panel, [the two banks](A28-B28/d10-price-screen.tsv) use 1,146,568 tight-block events, 45,445 raised site floors and 1,577,301 conditional rows.

The combined mixed readings lower the single-price total by 20.43% and help 293 addresses. **One parent accounts for 95.37% of that reduction.** In box 43 rank 1,844 the prior cap was about $6.129\times10^{507}$. The equal sum gives no improvement, the cover cuts it to $4.849\times10^{507}$ and direct counting to $1.554\times10^{507}$. This single case supplies 97.59% of direct joint's gain over singles and also falls to the integer branch. A price comparison before those exclusions cannot establish the same return afterwards.

## What the mixed calculations cost

The common baseline settles 559 zeros. Containment skips seven more addresses, leaving 1,526 comparisons. Direct counting finishes on 157, refuses 1,346 by work and 23 by storage. It improves the cover on 134 addresses, including 45 where the cover did not improve the singles. Conversely the cover improves on the direct arm's fallback at 159 addresses. A poor scalar sum is insufficient evidence to skip direct counting.

| Extra reading | Attempts in matched prefix | Complete | Strict gains | CPU seconds | Allocated slots | Reduction |
|---|---:|---:|---:|---:|---:|---:|
| One extra single | 1,411 | 505 | 359 | 218.75 | 40,890,329 | 0.082% |
| Equal sum | 1,461 | 363 | 256 | 209.75 | 45,397,760 | 0.773% |
| Cover | 1,452 | 342 | 265 | 215.15 | 45,375,059 | 6.283% |
| Direct joint | 729 | 99 | 92 | 151.19 | 45,253,710 | 20.007% |

The [matched prefixes](A28-B28/d10-price-match.tsv) compare each extra reading to the same two-bank baseline on eligible addresses. Keeping all successful readings gives the distinct first table. A completed sum can still improve a fallback when a cover search fails. The [full bills](A28-B28/d10-price-cost.tsv) count every attempt. The paired pass took 1,105 elapsed seconds using two workers on a shared machine. Fitting the 4,184 proposals took 1,540 seconds on five workers, overlapping the paired run.

## Scope of a parent price

Start from the 2,092 positive entries of [A27's parent ledger](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/proof/limits.tsv). Sort by decreasing effective upper, breaking ties by box, piece and path. Move the 73 addresses in the leading 96 absent from all three A27 follow-up panels to the front, preserving order in each part. Fit both price banks at all 73 before continuing to the other 2,019.

The [proposal pass](../tests/topology_family/a28_reprice.py) inherits the signed history at the original wave-19 address. Each bank charges clades displayed by the same tree. Both use the [tight-block events](../tests/topology_family/a27_events.py) and the second also uses [conditional site floors](../tests/topology_family/a27_soft.py). A projected row at equality must have a surviving option. Each group of options with identical effects on priced clades shares a grant. Granting it forces its required clades and excludes the clades they cross. At a site, raising the excess floor from $l$ to $u$ on display of $x$ gives $e\ge l+(u-l)z_x$. These implications keep their original signed scope throughout.

The solver proposes nonnegative row multipliers. Rebuild the inequalities, multiply by the recorded integers, eliminate non-display coordinates using their bounds and release negative display fees. Round the remaining fees and debit every downward error, including clipping, as in [A27's integer certificate](A27-proof.md#a-price-every-feasible-topology-must-pay). The [separate replay](../tests/topology_family/a28_tight.py) reconstructs crossings from tip incidences. A crossing clade meets the proposed clade, misses at least one of its tips and contains a tip outside it. Replay transposes grant implications by affected column and recovers the fee vector and threshold for each bank.

During counting only, relax the forbidden clades and signed filters. The result counts a superset of every feasible tree at the address. Preserve A27's effective cap, including all earlier arithmetic restrictions, and take minima. Each scalar applies **once to the sum over surviving descendants**. The scalar carries no identity that would permit subtracting individual trees.

## Exact tails from compatible maxima

The [counting engine](../tests/topology_family/a28_tail.py) keeps only the high-price rectangle needed by a query. Let a marked clade have a vector price $w_x=(A_x,B_x)$, with zero in one coordinate allowed. Project marks onto the children of each required node. For a set $M$ of local marks, compute the two **separate** maximum compatible prices $U_M$. Disconnected overlap components add. In a connected component choose a largest mark $x$, let $I$ be the proper marks inside it, $D$ the disjoint marks and $S=M\setminus\{x\}$. Then

$$
U_M=\max(U_S,w_x+U_I+U_D)
$$

coordinatewise. Every mark crossing $x$ drops out of the second choice. Compatibility is laminarity, so each compatible family extends to a binary resolution. The maxima need no common maximizing tree.

Write $P_M$ for the A27 inclusion-exclusion polynomial in a contraction variable $q$ and two price variables. Reverse the price degrees around $U_M$ to get $R_M(t)=t^{U_M}P_M(t^{-1})$. For $x$ spanning $k$ children the recursion becomes

$$
R_M=t^{U_M-U_S}R_S+
q^{k-1} t^{U_M-w_x-U_I-U_D}(1-t^{w_x})\,E_k(R_I)\,R_D.
$$

Here $t^{(u,v)}=t_1^u t_2^v$. The evaluation $E_k$ replaces each $q^d$ by $(2(k-d)-3)!!$, the number of exterior resolutions after contracting $d$ positions. Disconnected components multiply before evaluation. Resolve each mandatory node and multiply those results, including the unmarked nodes. Each resulting exponent is the deficit from the corresponding coordinate maximum.

All shifts are nonnegative, including both terms of the signed difference. To count simultaneous hits at thresholds $(a,b)$, discard exponents exceeding $\sum U_M-(a,b)$ in either coordinate, summing over the complete local mark sets at the mandatory nodes. A negative allowance gives zero. Later operations cannot return a discarded term to the requested rectangle. Packed multiplication reserves enough space for two retained exponents before trimming. Only evaluated, nonnegative coefficients enter the tail. The one-coordinate case uses a zero second vector.

## Comparing the extra readings

Each address starts with both banks' exponential bounds at scales 4 through 8 and both scalar tails at scale 8. The lower of these and A27's cap is the common baseline. The scalar control tries one further scale-16 histogram for the bank giving the smaller new bound, breaking ties toward the conditional bank.

Write $X=A\cdot z$ and $Y=B\cdot z$ for the scale-8 prices. If $\sum_x\max(A_x-B_x,0)\le a-b$, then $X\ge a$ implies $Y\ge b$. Check both directions. Zero baselines and proven containment skip the mixed readings. All other addresses receive the same three trials.

* The equal sum requires $X+Y\ge a+b$.
* The cover uses the two scalar tails and the sum. Every simultaneous hit has $a\le X<a+i$, has $b\le Y<b+j$, or satisfies $X+Y\ge a+b+i+j$. Sum those counts and minimize with the single tails and equal sum. Between attained prices advance an offset for free up to the next attained price. This makes the finite offset search exhaustive. If either marginal is unavailable or the strip search exceeds its allowance, retain the completed sum.
* The joint calculation counts the simultaneous hits directly, even where the sum and cover fail. For completed marginal or diagonal queries, every projected bin of the joint result must fit the corresponding bin. Completed joint totals must respect any completed cover.

[Raw upper bounds](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/proof/d10-price-limits.tsv) keep the direct joint alternative separate from the cover. The last column takes the better result after preserving all previous single bounds.

## Work and replay

Each extra attempt allows 500,000 coefficient products and 300,000 cumulative polynomial and auxiliary slots. Every candidate strip pair consumes one of the product units. The slot bill adds cached subproblem records, dictionary sizes before zero removal and cover arrays. The reported peak is the largest individual charged allocation. These reproducible measures of work and storage use coefficient entries as a proxy for memory. A product refusal occurs before the multiply. A storage refusal may discard a transient dictionary after multiplication, without admitting it to the slot bill. Completed products in a failed trial still count. The process high-water mark includes earlier trials in that worker and reached 105,620 KiB here. CPU and elapsed nanoseconds for each attempt are observations from the original run.

For each panel restrict the comparison to addresses eligible for all four extra readings, including all failures. The common baseline has already paid for both scale-8 scalar tails. Charge the sum pass in full to either the equal or cover arm. Take the smallest whole-arm total separately for products, slots and CPU. The matched comparison keeps each arm's longest ordered prefix satisfying all three ceilings. A skipped suffix contributes its unchanged baseline. The per-parent, single-ceiling and simultaneous-ceiling rows in the [comparison](A28-B28/d10-price-match.tsv) all use the same denominator within each panel. The time ceilings are retrospective and machine-specific. The proof uses all completed bounds independently of timing.

On the original run three workers replayed both sets of multipliers in 468 seconds, then verified every histogram result and budget refusal in 252 seconds. They reproduced all deterministic receipts byte for byte. The independent assembly matched all 2,092 parent caps.

The [literal control](../tests/topology_family/a28_tail_literal.py) checks 63 crossing sets, 480 simultaneous and 1,440 scalar tails over all 945 six-tip named trees. Exhaustive integer offsets confirm 29 strict cover improvements and 98 further joint improvements. It checks 153 implications and forces both kinds of cap refusal.

Run from the checkout with the full historical results archive available.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A28-B28.6yV6R34x/proof"
A28_WORKERS=3 bash tests/topology_family/a28_proof.sh --check "$out" "$data"
~~~

The [driver](../tests/topology_family/a28_proof.sh) checks frozen receipts, reconstructs all pricing rows and tails and reassembles the parent tables without a solver. Omit the check flag and use a fresh output directory to reuse the archived multipliers with new measurements. Set A28_REFIT=1 and A28_FIT_PYTHON to a Python with SciPy's HiGHS interface for new proposals. Timing-dependent prefix tables may change on another machine.
