# A23 d2 · Charging changes inside compulsory branches

The supplemental upper bound on the number of named rooted binary optima at score **493** falls from **1.409630 × 10¹⁴⁵** to **8.064648 × 10¹³⁴**, a factor of **17.48 billion**. The score and the [constructive lower count](A18-B18/d2-union.tsv) stay unchanged. The proof uses the same 97 boxes, including box 99, and leaves 78 contributions unchanged. Child order is immaterial.

The [exact totals](A23-B23/joint-upper.tsv) show why it helped to keep going after the five proposed boxes. Substituting just those five reduces the total by **98.87×**. The remaining mass shifts to old boxes where the score calculations can support more than one test on a common topology.

| Box | A22 upper | Clipped pair charts and scalar marks | Strongest A23 |
|---|---:|---:|---:|
| 89 | 4.585068 × 10¹⁴⁴ | 4.011002 × 10¹²⁹ | 4.011002 × 10¹²⁹ |
| 18 | 3.173432 × 10¹⁴⁴ | 2.531905 × 10¹³⁰ | 2.531905 × 10¹³⁰ |
| 5 | 2.281959 × 10¹⁴⁴ | 4.792938 × 10¹³⁸ | 4.876668 × 10¹²⁸ |
| 107 | 2.279757 × 10¹⁴⁴ | 4.823851 × 10¹³⁵ | 6.291234 × 10¹³⁴ |
| 96 | 1.633508 × 10¹⁴⁴ | 2.598176 × 10¹²⁴ | 2.598176 × 10¹²⁴ |
| 3 | 6.800275 × 10¹⁴² | 2.608091 × 10¹⁴² | 2.020575 × 10¹³³ |
| 111 | 2.940803 × 10¹⁴⁰ | 4.411327 × 10¹³⁷ | 6.703686 × 10¹²⁷ |

## Put a second change into the credit calculation

Let $C$ be [A21's distinct-site credit](A21-joint.md) and $T$ its target. A surviving topology must satisfy

$$
\sum_g m_g\max(0,s_g-2)\le C-T,
$$

where each marked group represents $m_g$ distinct sites with a common binary projection score $s_g$. All targets here are positive. We can strengthen this condition at some sites that have **no** one-change credit in the original calculation.

Color the letters in two classes and inspect the branches incident to a compulsory junction. A branch is mixed when it contains a terminal forced to each class. A path between these terminals costs at least one change entirely inside the branch. For the other branches having representatives of just one forced class, select one such representative per branch. The unrooted paths connecting them avoid the mixed branch. Their binary projection requires at least $s$ further changes. This proves a site cost of at least $1+s$ regardless of the arrangement of either subtree.

When each class has at least two pure branches, $s=1$ requires a separating edge. The [additional tests](../tests/topology_family/a23_joint_mixed.py) enumerate its possible clades with at most four indifferent slots, including the exterior where applicable. A tree displaying any completion of this split gets one new credit. A tree displaying none spends at least three changes, one more than the maximum blanket charge of two. We charge only one internal change even if several branches are mixed. Every newly tested site is removed from all marked groups used in the same inequality.

Thus $K$ extra tests with $G$ successes give new slack $C+G-(T+K)$. The signed chart tracks each new credit under set union, so multiple successful splits for a site still give only one credit. The weighted score tests use the same common resolution. This added eight tests in box 3, seven in 5, eight in 111, three in 91 and six each in 52 and 53.

## Combining partial observations

The [native compressed chart](A23-d2.md) keeps both scores clipped at two together with their total weighted excess. The [chart ledger](A23-B23/joint-charts.tsv) includes 18 full rectangular charts, 55 clipped charts and six unmarked charts. The first two digits specify one-based group indices. Four contiguous digits give the full upper limits on both scores. A hyphenated number gives an excess limit. In the suffix, `m` requests all additional tests or a listed subset, `e` and `x` add groups from the [anchor search](../tests/topology_family/a18_d2.py), and `r` releases one anchor to admit a pair into the six-state alphabet. Releasing a terminal only lowers its score. For example, in box 107 the projection of groups 1 and 2 helps at credit 12 alone, where the allowance is zero.

The report checks agreement on every common complete price range. A rectangle ending at $(h,k)$ with weights $a,b$ is complete through $\min(a(h-1),b(k-1))-1$. The table columns compare different menus and price limits. For matched implementation comparisons use the [native controls](A23-d2.md).

For fixed credit and slack $S$, choose disjoint marks or pairs $i$, each with a measured histogram of weighted price $p_i$. Select integer thresholds $h_i$ and a denominator $d$ between one and three. If $\sum h_i\ge S+d$, every affordable assignment pays at least $d$ in total under the tariffs

$$
u_i(p_i)=\min(d,\max(0,h_i-p_i)).
$$

Indeed $\sum(h_i-p_i)\ge d$ and clipping preserves this lower limit. The sum of the individual tariff costs divided by $d$, rounded down, bounds the count. The [integer search](../tests/topology_family/a23_joint_prices.py) minimizes this expression with disjoint group masks. It checks every winning tariff again. For example, `1/12@1,34@2` uses denominator one, testing price zero on pair 12 and prices through one on pair 34. We preserve the earlier A22 slice bounds for box 3 whenever stronger.

Three observations let small charts work together.

* Adding $K$ grants moves a resolution from credit $c$ to some $c'\in[c,c+K]$. For any unchanged price bin the new count at $c'$ cannot exceed the sum over old credits $c'-K$ through $c'$. This works for nested test sets too. A missing bin can therefore use a conservative bound from a wider earlier chart.
* With exactly one new grant, a discrete difference recovers the joint observation. If $F_c$ and $H_c$ count an unchanged price bin before and after the shift and $X_c$ counts grant successes at old credit $c$, then $X_c=F_c-H_c+X_{c-1}$, with $X_{-1}=0$. Both recovered parts must be nonnegative and the terminal carry must vanish. The [site 1135 calculation](A23-B23/joint-shift.tsv) uses this to condition prices in box 3.
* New slack never exceeds old slack. At any cutoff we may bound the prefix below it by the new ledger, then cover the rest with the old suffix. The [cutoffs](A23-B23/joint-tails.tsv) include a genuine splice in box 91 at slack six. Exact prices and the winning receipts are recorded for [268 ordinary slices](A23-B23/joint-credits.tsv) and [163 additional-test slices](A23-B23/joint-mixed.tsv).

## Checks, limits and replay

The [small controls](../tests/topology_family/a23_joint_small.py) enumerate 10,395 resolutions with a compulsory mixed cherry. Of 2,079 grant successes, 639 display multiple eligible cuts. The controls also check every affordable assignment on a 3,125-point cost grid at twelve budgets and reject five mutations. The [report](../tests/topology_family/a23_joint_report.py) checks unconditioned projections by a separate generating-function recurrence, the scalar margins, chart overlaps, all tariffs, shifts and total counts. The checks use integer arithmetic throughout. A frozen replay relies on pinned signed histograms and independently checks their projections and consequences.

Box 3's leading pair with eight extra grants at price limit two exceeded the experimental memory allowance after more than 120 million intermediate terms. Its price-zero calculation succeeded. The bound uses that calculation, larger budgets on other pairs and transfers from narrower sets of grants. No failed chart contributes a partial result. Box 107 now supplies about 78% of the bound, predominantly at zero slack. A useful next test would measure a third compatible mark jointly with the leading pair there. Boxes 108 and 128 are the next largest contributions.

Run the frozen check with a fresh destination. The second command regenerates the new profiles serially from the pinned prior inputs, including seven earlier scalar tables. The binaries are the two CMake test targets. Python remains part of the research workflow.

~~~sh
R=../ogi-phylo-results
tests/topology_family/a23_joint.sh "$R" /tmp/a23-joint-check "$R/larch3-A23-B23.7YViPMG3/joint"
A23_JOINT_TOOL=build/test_topology_family_joint_prices \
A23_RECT_TOOL=build/test_topology_family_joint_scores \
  tests/topology_family/a23_joint.sh "$R" /tmp/a23-joint-fresh
~~~
