# A27 · Pricing clades to bound the number of d10 trees

[Starting partition](A26-proof.md) · [Integer searches](A27-modes.md) · [Exact stages](A27-B27/d10-frontier.tsv) · [Arithmetic and price driver](../tests/topology_family/a27_proof.sh)

At most **$2.6211375\times10^{509}$** named rooted binary trees remain possible at 628, rounded up. The preceding upper bound was $2.208276\times10^{524}$. The 297 tips have distinct names, the two children are unordered and the reference edge is charged. The candidate set may still be empty. The unrestricted score interval remains 628–629.

The useful common index is the topology itself. Single sites, projected blocks and the hierarchy of required clades see different parts of it. If low score forces the same tree to display many expensive clades, it can only come from the tail of a **joint** distribution. We can bound that tail far more sharply than the sum of separate restrictions suggests. The calculation uses an LP to suggest a direction and exact combinatorics to measure its consequence.

## Revisit policy

The [queue](../tests/topology_family/a27_queue.py) starts at all 3,205 A26 wave-19 parents and uses the existing signed split refinement. The largest remaining child is revisited up to four times per parent in total. Two controls restrict initial eligibility to at most 12 or 24 incoming signed terms. They and the unrestricted control order parents by remaining count. The other two policies give a parent priority proportional to $M/(4+r)$ or $M^2/(4+r)$, rounded down, where $M$ and $r$ are the count and term width of its leading child. Each arm can use only its own preceding outcomes. The same visit on the same parent is computed once and charged to every arm that uses it.

| Share remaining | Largest parent | At most 24 | At most 12 | Squared mass | Linear mass |
|---|---:|---:|---:|---:|---:|
| 8,192 terms | 63.90% | 46.06% | 60.96% | 41.40% | 36.39% |
| Also match the other bills of the first arm | 63.90% | 72.39% | 82.56% | 66.24% | 69.32% |
| 24,576 terms | 20.95% | 40.15% | 59.56% | 17.23% | 17.90% |
| Also match the other bills of the first arm | 20.95% | 42.40% | 61.05% | 20.76% | 22.08% |

[Single ceilings](A27-B27/d10-queues.tsv) · [Matched ceilings](A27-B27/d10-matched.tsv) · [All distinct operations](A27-B27/d10-shared.tsv)

The first run ends on crossing 24,576 terms or reaching 640 visits. A reported prefix fits its ceilings, including the last operation. Matched comparisons cap propagation closures, screens, volume queries and terms at the reference's actual bills. The density advantage at 8,192 terms reverses once screening and queries are charged. The union of the five histories costs 895 visits to 530 parents, 51,052 screens, 3,294 queries and 33,818 terms. It reduces the total 7.126-fold and leaves 3,814 physical domains. It clears no entire parent.

## A price every feasible topology must pay

In each parent use the [existing site bank](../tests/topology_family/a19_repack_rows.py). Write $e_i$ for excess over a site's unconditional floor. The 180 repeated-pattern representatives have multiplicities $m_i$. The reference and all copies are included in the budget $\sum m_i e_i\le628-375=253$. Preserve required and forbidden clades, the induced paid and perfect sites, and the valid projected inequalities.

For a clade $x$ let $z_x$ be its display indicator in this same tree. For each free site enumerate the surviving complete alternatives $g$ for a perfect realization. Introduce a grant $q_g$ with $e_i+\sum_g q_g\ge1$ and $q_g\le z_x$ for every free clade of $g$. If a site is perfect, set one matching grant to one. If it is paid, all grants can be zero. Clades crossing each other satisfy $z_x+z_y\le1$. Reuse an indicator across every occurrence.

The [proposal](../tests/topology_family/a27_entropy.py) prices $z_x$ by the integer part of $\log_2(N/N_x)$ with a minimum of one. Here $N$ counts refinements of the mandatory hierarchy and $N_x$ those also displaying $x$. This gives the LP a preference for rare clades. Its penalized slack permits a finite proposal even for an impossible address. Neither objective values nor solver status certify a count.

Reconstruct the original rows $Au\ge b$ with the exact score cap. For any recorded nonnegative integer multipliers $y$, put $L=A^\top y$ and

$$
H=b^\top y-\sum_{j\ \mathrm{outside\ display\ columns}}\max(L_j\ell_j,L_j h_j).
$$

The bounds on variable $j$ are $[\ell_j,h_j]$. Eliminating these variables and dropping negative display coefficients gives $\sum_x L_x^+z_x\ge H$. With $D=10^{10}$, round $sL_x^+/(8D)$ to a nonnegative integer $w_x$ capped at 512. Charge every downward error, including clipping. The integer threshold is

$$
h=\max\left(0,\left\lceil
\frac{sH-\sum_x\max(0,sL_x^+-8D w_x)}{8D}
\right\rceil\right).
$$

Every qualifying tree has $W=\sum_x w_x z_x\ge h$. If $h>\sum_x w_x$, there is no such tree. We try $s=4,5,6,7,8$ and keep the best valid bound per parent.

## Counting the weighted tail

In the counting sum only, release the bans and inherited signed filters. This enlarges the set over which a nonnegative function is summed. The [partition calculation](../tests/topology_family/a27_partition.py) computes

$$
Z=\sum_{T\ \mathrm{refines\ the\ hierarchy}}2^{W(T)}
=\sum_T\prod_x\left(1+(2^{w_x}-1)z_x(T)\right).
$$

Each affordable tree contributes at least $2^h$, so their number is at most $\lfloor Z/2^h\rfloor$. The expansion needs only compatible subsets of marks. Inside a required node with $n$ children, choose disjoint maximal marks. A chosen mark spanning $k$ children contributes its weighted interior and contracts $k-1$ places. After a total contraction of $d$, the exterior has $(2(n-d)-3)!!$ resolutions. Unconnected overlap components convolve by contraction degree. Each marked node is checked both by precomputing maximal-mark coefficients and by taking largest marks first. Independent required nodes multiply.

The [full distribution](../tests/topology_family/a27_tail.py) replaces $2^{w_x}-1$ by $t^{w_x}-1$ and retains the price degree as well as contraction degree. It checks nonnegative final coefficients, total at $t=1$ and the earlier moment at $t=2$. Sum the coefficients from $h$ upward. If a node exceeds 500,000 coefficient products, discard that histogram and keep the previously verified bound. A dash in the [trials](A27-B27/d10-tails.tsv) records that fallback. There is no assumption of independence between marks.

## Follow the mass that remains

Each new panel was selected **before** intersecting with the independent branch exclusions. These are exploratory refinements. They give valid upper bounds regardless of how the targets were chosen.

1. [Reprice 64 parents](A27-B27/d10-targets.tsv) with the largest initial moment bounds. Compute full tails at scales 8 and 16 for the first prices. License additional inherited joint inequalities at their actual signed addresses, reprice and repeat.
2. [Reprice the next 96 largest remaining bounds](A27-B27/d10-block-events.tsv). A tight projected block $a^\top e=b$ must have a viable realizing option. Group the options by which priced clades they require and which they cross. Introduce at most one unit of grants for the group of signatures, with $a^\top e-b+\sum q\ge1$. For each $x$, bound total grants requiring it by $z_x$ and total grants killing it by $1-z_x$. The [implementation](../tests/topology_family/a27_events.py) skips uninformative events and those with over 16 signatures. It adds 49,857 events across the panel.
3. [Reorder again and reprice 96](A27-B27/d10-soft.tsv) after computing the minimum site score on the required hierarchy and again with each additional marked clade forced. For any strengthened excess floor $l_i$ and a larger conditional floor $u_{ix}$ add $e_i\ge l_i+(u_{ix}-l_i)z_x$. This gave 1,870 raised floors and 67,060 conditional rows. Both later panels use scale 16 for the histogram and all five original scales for the moment.

The [soft-polytomy calculation](../tests/topology_family/a27_soft.py) carries a child minimum and the set of cheapest stem states. Any other state costs one more. A local resolution using states $S$ needs at least $|S|-1$ changes to connect them, plus a payment for each child whose mask misses $S$. We can add one state from every missed child without increasing this lower estimate. A smallest hitting set attains the resulting bound by grouping children by a hit state and connecting the groups. The union of minimum hitting sets gives the possible cheapest root states. The reference is an extra leaf at the outermost node. Bit planes evaluate sites in parallel and keep arithmetic carries inside each site. Different sites may attain their floors on different resolutions. Only their necessary inequalities enter the common proof.

| Cumulative policy | Price calculation alone | With arithmetic and all branch exclusions |
|---|---:|---:|
| Five scales | 4.795593 × 10⁵¹⁹ | 4.933250 × 10⁵¹⁷ |
| First histograms | 6.238747 × 10⁵¹⁷ | 4.008995 × 10⁵¹⁷ |
| Additional rows | 1.856000 × 10⁵¹⁵ | 7.792196 × 10⁵¹² |
| Repriced histograms | 1.741637 × 10⁵¹⁵ | 5.425599 × 10⁵¹² |
| Tight blocks | 1.039944 × 10⁵¹¹ | 6.622647 × 10⁵¹⁰ |
| Conditional site floors | 3.576034 × 10⁵¹⁰ | **2.621137 × 10⁵⁰⁹** |

[Exact ablations](A27-B27/d10-exposure.tsv) · [Overlap](A27-B27/d10-attribution.tsv) · [Remaining boxes](A27-B27/d10-boxes.tsv)

The first five prices improve all 3,205 parents and exclude 991. The full sequence excludes 1,022. The separate search excludes 95, of which 91 are additional. That leaves 2,092 parents containing 2,524 wave-20 domains across 11 boxes. Boxes 43, 46 and 53 hold 53.18%, 31.63% and 10.34% of the final upper respectively.

## Where to spend the next price

The order changed substantially. The eight largest remaining contributions started at ranks 1,896, 374, 2,188, 457, 1,329, 1,570, 758 and 816. At every positive parent the clade-price bound is strictly below the current signed arithmetic count. A reduction in that arithmetic count alone must cross the price bound to change the total.

The following retrospective comparison sorts positive entries in `proof/limits.tsv` by decreasing `effective`, breaking ties by box, piece and path. Match those same three fields against each of the [64 repriced](A27-B27/d10-targets.tsv), [96 tight-block](A27-B27/d10-block-events.tsv) and [96 soft](A27-B27/d10-soft.tsv) panels. A parent can appear in more than one panel. The last column divides the count of trees still allowed in the untested part of the prefix by the **entire** remaining upper.

| Leading parents | Share of upper | Repriced | Tight blocks | Soft | Outside all three | Share outside all three |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 26.61% | 1 | 1 | 1 | 7 | 21.16% |
| 32 | 68.02% | 8 | 6 | 1 | 22 | 47.01% |
| 64 | 89.00% | 11 | 7 | 4 | 48 | 64.40% |
| 96 | 96.04% | 16 | 10 | 4 | 73 | 69.80% |
| 128 | 98.46% | 19 | 14 | 6 | 98 | 71.69% |
| 2,092 | 100% | 45 | 73 | 74 | 1,917 | 72.78% |

This makes the 73 untested parents in the first 96 a strong target for the next measurement. Their share measures available scope, with no promise that a new inequality will improve any particular price.

## Continuing the proof safely

Use the [archive](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/) under the results root. The physical files `proof/leaves-20.tsv`, `origins-20.tsv` and `filters.tsv` include descendants of excluded parents. Their exact signed counts remain unchanged by scalar prices. Join `proof/limits.tsv` on the wave-19 parent identified by box, piece and origin. Remove closed parents. For each remaining parent cap the **sum** of surviving child bounds once. A numeric upper has no associated list of trees that could be subtracted or used as a split filter.

The [independent queue replay](../tests/topology_family/a27_budget.py) reconstructs all choices and bills. The [assembly](../tests/topology_family/a27_assemble.py) checks addresses, signed scopes, disjoint siblings, exclusions, exposure panels and totals. [Mutation tests](../tests/topology_family/a27_ledger_test.py) reject nine damaged records. [Literal tests](../tests/topology_family/a27_literal.py) cover 945 labelled trees, 96 distributions, 360 rounded prices and 828 qualifying occurrences, including 83 strict reductions. The separate site test compares 11,200 soft scores to exhaustive binary minima.

~~~bash
run="$data/larch3-A27-B27.vrbzyRru"
bash tests/topology_family/a27_proof.sh --check "$run" "$data"
python3 -B tests/topology_family/a27_ledger_test.py "$run" "$data"
A27_WORKERS=2 bash tests/topology_family/a27_proof.sh --prices "$run" "$data"
~~~

The quick check uses the [frozen receipts](A27-B27/d10-proof.sha256). The last command also reconstructs every clade-price proof and trial without SciPy. For regeneration run the [campaign driver](benchmark-a27-b27.sh) in a fresh directory. Its default path recomputes the signed refinement from A26 and replays stored price proposals. The optional refit invokes SciPy. The earlier fit and the integer checks were executed separately. Repeating the queue after changing the path separator to `+` reproduced the acquisition and schedule byte for byte.
