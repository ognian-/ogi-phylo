# Which sibling choices survive a change of parent state?

[Prefix features](geo_hull.py) · [Independent checks](geo_hull_test.py) · [Experimental design](geometry_design.md) · [Archived results](../../../ogi-phylo-results/atg-geometry.ymScrxGV/hull/)

**Project the change onto differences the grammar can actually express.** A parent-state change can alter many conditional costs yet leave almost all differences between feasible tuples unchanged. On the two historical prefix panels, an ordinary Euclidean radius recognized 217 safe cases. Restricting the same test to the span of feasible differences recognized 1,348. Here “safe” means one tuple stays best under a new fixed state word, in the same root and the same menu. This does not predict whether a later admission or search will beat holding. The projected test was added as a diagnostic after fixing the forecast features.

## Two hulls and a price

In the [physical donor experiment](realize_geometry.md) each of two named roots has eight triplets with two choices each. The anchor pairing distinguishes roots. A physical label $h$ records the exact top genome within its named root. It determines which sibling choices can combine. All ancestral states are free to change when scoring a complete topology. In this family every slot choice determines an entire child topology.

Work within one named root. Label $h$ admits choices $A_{hi}$ in slot $i$. With one-hot coordinates for each slot, define

$$
P = \operatorname{conv}\bigcup_h\prod_i\Delta(A_{hi}),\qquad
Q = \prod_i \Delta\left(\bigcup_h A_{hi}\right).
$$

A common direction $g$ gives the physical and folded support functions

$$
H_P(g)=\max_h\sum_i\max_{v\in A_{hi}}g_{iv},
\qquad H_Q(g)=\sum_i\max_{h,v\in A_{hi}}g_{iv}.
$$

Each takes a scan. The deficit $\delta(g)=H_Q(g)-H_P(g)$ is nonnegative. It measures the cost of requiring one label across all siblings. The convex hull preserves the best linear value. For a tree we select a real attaining tuple. The amount of overlap between products matters because several labels may supply the same tuple.

The [November Euclidean tensor preprint](https://github.com/openai/math/blob/main/preprints/Euclidean-geometry-in-the-asymptotic-spectrum-of-tensors-November-24-2026/README.md) and [December simultaneous comparison](https://github.com/openai/math/blob/main/preprints/Simultaneous-adelic-comparison-and-arithmetic-tensor-geometry-December-14-2026/build/main.tex#L134-L171) motivate measuring how a common choice is shared. In Larch3, products may overlap. The direct-sum rule for disjoint tensor blocks does not apply to their union. The identities here follow from linear optimization on finite sets.

For an actual scoring direction choose one common parent word $z$ across the original sites. A leaf sends mismatch cost. At every internal vertex sum the incoming conditional vectors to obtain $u$ at one site and send $\min(u_b,1+\min_c u_c)$ to parent base $b$. Let $m_{iv}(z)$ sum these messages over sites for triplet choice $v$. Take $g(z)=-m(z)$. The exterior $E_r(z)$ is the cost of the two anchor messages plus the fixed reference edge at root $r$. For a single root write

$$
L(z)=E_r(z)-H_Q(g(z)),\qquad
F_Q=\min_z L(z),\qquad
F_P-F_Q=\min_z[L(z)-F_Q+\delta(g(z))].
$$

Every real sibling tuple uses one topology at every site. This is why the choice maximum comes **after** the site sum. The implementation computes the free prices and minimizing state words for all $2\times2^8$ complete alternatives by Sankoff, preferring the reference then DNA order on ties. The envelope across roots is taken after the compatible prices have been formed. If an exterior depends on the physical label it must remain within that label's term. Independent sibling products require an explicit compatibility argument on any larger grammar.

For a folded winner's state word $z_*$, the conditional deficit $\delta(g(z_*))$ upper-bounds the loss $F_P-F_Q$. For any bank of probe words $z_j$,

$$
F_P-F_Q
\le \delta(g(z_*))
\le \min_j\left[\delta(g(z_j))+
\sum_i\operatorname{osc}_v\big(g_{iv}(z_*)-g_{iv}(z_j)\big)\right].
$$

Here oscillation means maximum minus minimum. A support increment lies between the smallest and largest projections of the direction change. Both feasible sets lie inside the same product, giving the last inequality. A [companion plan](survive_companion.md) retaining a folded winning tuple at each sampled word makes those sampled deficits zero, with the folded product held fixed. This is one way to choose protected tracebacks. The bound can be loose.

## What enters the forecast

The entry point **features(row, x, prefix, offers)** returns five floating arrays sorted in [the intervention order](survive_predict.py), eleven alternatives to hold per founder. **NAMES** supplies the column order. The current-price fields serve as consistency checks. The module needs no case identity, generator state, actual next arrival or outcome. Synthetic additions are isolated in the last block.

| Block | Information before the decision |
|---|---|
| volume | Base-two log of the sum of physical label volumes and of the sum of folded counts across roots. Also the mean missing fraction and mean nearest feasible Hamming distance for a uniform folded tuple, giving the two roots equal weight. |
| isotropic | Normalized Gaussian mean width lost by enforcing physical compatibility, averaged over roots, and the pooled root mean square of the raw directional deficit. |
| conditional | At common probe words, mean conditional gain over hold, positive share, mean within-root deficit and frequency of a change of cheapest root, preferring the first on ties. Also the free gap between roots, runner-up gap at the winning state word within the winning root, and mean runner-up gap across both roots and the probes. |
| margin | Euclidean switch radius at the winning word, mean such radius over both roots and the probes, and a radius under a metric emphasizing observed perturbations. |
| arrival | Mean synthetic matched gain for each of two label assignments, pooled positive share, and means of lost and additional gain relative to the immediate price. |

**Isotropic control.** With independent continuous identically distributed slot entries every folded tuple wins with equal probability. It loses support exactly when it is absent from the physical union. For independent standard Gaussian entries, normalized width loss is $\sqrt{2\pi}\,\mathbb E[\delta]$, using the [shared-index normalization](https://github.com/openai/math/blob/main/preprints/Simultaneous-adelic-comparison-and-arithmetic-tensor-geometry-December-14-2026/build/main.tex#L658-L664). Conditional on a binary folded winner $x$, the loss is the minimum over labels of the sum of absolute Gaussian differences in the slots where $x$ is unavailable. Each difference has the distribution $\sqrt2 |N(0,1)|$ independently. Enumerate winners exactly and estimate the magnitude moments from 4,096 draws with seed 108903. Cache by the incidence of inclusion-minimal mismatch sets up to slot and label permutation. Discarding supersets preserves the minimum because every difference is nonnegative. This estimates marginal moments, with no cross-action covariance claim. In the two-slot control with only 00 and 11 available, half of folded winners are missing and the exact normalized width loss is $2\sqrt2-2$.

**Conditional directions.** All actions and hold use the same set of distinct words. Include the reference, the stored and freely optimized top words of the prefix literals, and the freely optimized words from each root's pre-action physical and folded winners. Different offers may have different freely optimized winners. Probing those winners supplies the current margins, separately from the common probes.

**Hypothetical arrivals.** For each root consider every one- or two-slot change to alternatives missing there but visible in the other root. Apply each bundle to every distinct current literal template at the target root. Use its stored genome in one scenario and freely optimize the new topology's root genome in another. Merge the new word at the exact matching key or open a new key. Reprice the changed product and retain the other options. Under the same addition, subtract the resulting physical price of the action from that of hold. This difference is nonnegative by inclusion. Weight roots and bundle sizes equally, then average the templates and bundles within each group. The two labeling modes receive equal mass in pooled statistics. The experiment is informed by the generated grammar family. It uses no information about which particular change occurs next. No forecast of a negative terminal response follows directly from this monotone calculation.

## Euclidean radius and a sharper test

For a currently cheapest feasible word $x$ and fixed slot costs $c=-g$, let $d_y=c\cdot(y-x)$ be the price of switching to distinct feasible tuple $y$. Define

$$
\gamma=\min_{y\ne x}d_y,\qquad
\rho=\min_{y\ne x}\frac{d_y}{\sqrt{2d_H(x,y)}}.
$$

The second value is the exact distance in cost space to a competing tuple matching or beating $x$. Each competing halfspace is that far away because the two one-hot words differ in two coordinates per mismatched slot. A distinct tie gives zero. Duplicate realizations of one tuple are ignored. A singleton union has infinite radius. The forecast family requires at least two words per root and rejects missing comparisons.

**Fast computation.** Within each label first pay for slots that cannot take $x_i$. For every other slot that can change, sort its cheapest incremental cost of differing from $x_i$. At a given total number of mismatches the cheapest alternative uses a prefix of that sorted list. Check every nonempty mismatch count and take both minima over labels. This costs a slot scan and sort per label. For the tilted radius, replace the squared denominator by

$$
2d_H(x,y)+\frac{1}{J}\sum_j\big((c(z_j)-c)\cdot(y-x)\big)^2 .
$$

This is the Euclidean radius in perturbation coordinates consisting of the ordinary cost axes and one additional direction $(c(z_j)-c)/\sqrt J$ per probe. It is measured by enumeration here. The choice of scale is experimental.

**Affine projection.** A change $u$ can be replaced by its orthogonal projection onto the span of feasible differences $y-x$ without changing any relative price. In binary notation put $a_i=u_{i1}-u_{i0}$. Let $\Pi$ project onto the span of the ordinary bit-word differences. The squared one-hot perturbation norm after projection is $a^\top\Pi a/2$. Thus a sufficient condition for the winner to remain strict is

$$
(a^\top\Pi a)\,d_H(x,y)<d_y^2
\quad\text{for every }y\ne x.
$$

The [test](geo_hull_test.py) computes an integer multiple of the projector by orthogonalizing integer differences and clearing denominators. It compares squared quantities exactly. To construct the span at scale it suffices to include unit directions for all slots free in at least one product, together with the difference of one representative per product from a fixed base word. Each product's internal differences are spanned by the free coordinates. This reduces the remaining projection to slots fixed within each label.

## Historical checks

The old [realization](realize_geometry.md) and [survival](survive_predict.md) slates supply 140 and 60 founders. The [checks](../../../ogi-phylo-results/atg-geometry.ymScrxGV/hull/checks.json) matched all 102,400 free prices to a separate traversal and checked physical and folded prices for all 2,400 choices including hold. On four slates they rebuilt every hypothetical arrival explicitly, checked fixed and optimized ancestry, stripped the case metadata and reversed input order. The 21 outputs remained unchanged. The checks also cover 512 random unions of products, including moving exactly to a nearest switching boundary.

Across 2,200 non-hold actions and 4,400 root-specific comparisons, the physical loss was positive on 1,860 roots and summed to 5,326. The folded winner's conditional deficit was tight on 2,738 roots and summed to 10,800. The bank-plus-oscillation bound was tight on 2,097 roots and summed to 36,645. The actual price difference between the two root envelopes summed to 2,951. The root-specific totals and the difference between envelopes answer different questions.

At the winning root and state word 19 actions had a distinct tied runner-up. For 836 actions $\rho$ was strictly below $\gamma/\sqrt2$, so one-slot sensitivity would overstate stability. We then changed only the parent word, keeping this root and menu fixed. Of 13,552 queries, 11,983 changed some binary slot difference. In 8,625 of those the old tuple became strictly worse. The remaining 3,358 include ties.

| Sufficient test for keeping the same tuple | Realization | Survival | Combined |
|---|---:|---:|---:|
| Gap divided by maximum tuple distance | 71 | 23 | 94 |
| Exact radius | 129 | 88 | 217 |
| Projected change, gap divided by maximum distance | 703 | 336 | 1,039 |
| Projected change, exact radius | 912 | 436 | 1,348 |
| Directional support test alone | 783 | 381 | 1,164 |
| Either directional support or projected radius | 938 | 446 | 1,384 |

The first two rows center changes within each binary slot. The directional test requires $u\cdot x+H_P(-u)<\gamma$. All tests had zero false stability decisions. The mean dimension of the feasible difference span was 2.84 of eight. These are repeated conditional queries within 200 founders. Projecting changes or computing another support can cost more than a fresh scan on these small products. None of these checks certifies a different menu, a later arrival or a global lower bound.

## Reproduction

Run in the checkout with NumPy, SciPy and the sibling results archives.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/geo_hull_test.py
python3 -B docs/atg/geo_hull_test.py --archives ../ogi-phylo-results \
  --out ../ogi-phylo-results/atg-geometry.ymScrxGV/hull
~~~

The second command recomputes the [historical feature table](../../../ogi-phylo-results/atg-geometry.ymScrxGV/hull/prefix.tsv) and checks it against the saved rows. To regenerate independently, choose a fresh output directory. The [recorded extraction time](../../../ogi-phylo-results/atg-geometry.ymScrxGV/hull/timing.json) was 2.83 process seconds across 200 founders, outside the input decoding and the independent checks. The [forecast driver](geo_predict.py) adds the blocks cumulatively to the direct price baseline and also tests synthetic arrivals alone. The projected diagnostic did not enter those predictions.
