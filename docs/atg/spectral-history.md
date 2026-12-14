# When does the exterior carry a decision?

The best candidate for a new spectral experiment is a **choice between still-unpaid shared computations**. First eliminate routes that cannot change any score decision, preserve the absolute price and keep physical production availability separately. Then test whether a model buys a better exact calculation. The archive contains several instances where a strong spectral signal has no decision left to make.

## A new retrospective test of coherent exterior menus

At one fixed typed edge let a feasible inside body have masks $x_i$ and scalar $S(x)$. Each coherent route $b$ supplies a scalar $E_b$ and masks $b_i$. With nonempty four-state masks, integer weights and unit change costs, write

$$
 c(m,u)=[m\cap u=\varnothing], \qquad
 Q(x,b)=S(x)+E_b+\sum_i w_i c(x_i,b_i).
$$

The existing [outside code](../../src/native_grammar_outside.cpp#L117) coalesces equal mask vectors numerically. The [earlier two-route proposal](../../GRAMMAR-NATIVE-SEARCH-DIRECTION.md#L2450) asks whether one exterior always wins. There is a stronger test when the identity of the best alternative varies with the inside.

**Test a route against a small set of real competitors at once.** Let $M_i$ contain all inside masks possible at original $i$ in the intended scope. For a route $b$, take a set $A$ of $k$ other routes, each available for every body being compared. Compute

$$
 W_b(A)=\sum_{a\in A}(E_a-E_b)+
 \sum_i w_i \max_{m\in M_i}
   \sum_{a\in A}\left(c(m,a_i)-c(m,b_i)\right).
$$

If $W_b(A)<k$, remove $b$ from the **price minimum**. For a body on which $b$ strictly beats every competitor, each integer difference $Q(x,a)-Q(x,b)$ would be at least one. Their sum is bounded above by $W_b(A)$, a contradiction. Delete sequentially and retain the physical routes for provenance, ties and future changes. At $k=1$ and all 15 masks, the per-site maximum is simply $[b_i\not\subseteq a_i]$. At $k=2$ the same mask must work against both competitors. This is the useful analogy to the shared index in [Arithmetic tensor geometry, §1.1](https://github.com/openai/math/blob/main/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex#L116-L177). The proof above uses integer costs and elementary inequalities only.

For example, take two unit-weight sites with exterior masks $(A,G),(C,G),(\{A,C\},T)$ and scalars 0, 0, 1. Neither first route nor second route dominates the third alone. Their joint worst difference is $-2+1+2=1<2$. The third route can leave the price calculation. This fixture runs in the audit.

For unrestricted masks the maximizer can be a singleton in $b_i$. A mask missing $b_i$ gives a nonpositive difference. Shrinking a mask that intersects $b_i$ to one intersecting state preserves the target toll and can only increase rival tolls. For two competitors the maximum is therefore the sum of two bits, testing whether $b_i$ has any state outside their union and whether it has any state outside their intersection. The audit checks this formula against all $15^3$ triples of nonempty masks. For larger menus choose nonnegative rational rival weights $\lambda_a$ summing to one. The universal certificate becomes

$$
 \sum_a \lambda_a(E_a-E_b)+
 \sum_i w_i\left(1-\min_{t\in b_i}\sum_{a:t\in a_i}\lambda_a\right)<1 .
$$

One can minimize the left side by linear programming with one auxiliary lower estimate of the minimum per site. Verify the proposed rational weights directly. This extension remains untested. The surviving rival may depend on the inside, so replay must choose an actual minimizing exterior.

### Results on 15 panels

[Reproduce the calculation](exterior_width.py) with `python3 -B docs/atg/exterior_width.py ~/github/ogi-phylo-results` and compare against [the per-panel table](exterior_width.tsv). Inputs are the [Startmat demand cohort](../../../ogi-phylo-results/startmat-demand-study.dgB1fmLn/cohort/RESULTS.md), including NNI, wide transfers, width-conditioned closures, new inside supply and sampled Source exteriors, plus the [d1/d4 crossed features](../../../ogi-phylo-results/grammar-spectral-sieve/stalk/RESULTS.md). These are 340 port occurrences with overlapping cuts and owners. Counts include the old body and exterior axes.

| Sequential filter | Exterior rows left | Body × route cells left |
|---|---:|---:|
| Original physical menus | 6,415 | 123,355 |
| Cheapest row per identical exterior mask word | 5,272 | 111,218 |
| All 15 masks, one competitor | 4,412 | 94,005 |
| All 15 masks, then two competitors | 4,092 | 87,222 |
| Per-site masks observed in this finite body menu, one competitor | 351 | 6,345 |
| Same restricted domains, then two competitors | 351 | 6,345 |

Every filter retained the minimum **for each body** over the original coherent menu. All 116,676 reconstructed Startmat cell prices agree with archived sealed matrices. The remaining 6,679 d1/d4 prices use the archived profile formula with both singleton axes checked. This replay used the already acquired profiles. It measures potential reuse, with no CPU speedup or new tree score established. Prices are compared at the same port within the same owner. No result here bounds all possible tree topologies.

The strongest gain came from identifying which inside masks were possible. Nine port occurrences retained multiple exteriors. In seven, full enumeration confirms that no single route realizes all body minima. Summed across ports, the rational ranks of the interaction matrices $Q_{ij}-Q_{i0}-Q_{0j}+Q_{00}$ drop from 671 to 11 after restricting to surviving columns and reanchoring. These ranks describe measured matrices after pricing. They are unsuitable as free ranking features. In particular, the d4 feature panel contains real rank reversals yet the restricted menu needs only one exterior per cut to recover every best score.

**How to use this result.** At [one-port query time](../../src/native_grammar_outside.cpp#L389) first use the universal single-competitor check on repeated routes. Try two competitors only in heavily reused banks where a cheaper scalar and complementary masks leave multiple singly undominated rows. Exhausting all pairs for every target takes cubic time in route count. Test the cheaper domain restricted to all nonempty subsets of states observed under the typed cover, when the observed-state theorem applies. For an already priced body catalogue, use its actual domains and skip pair testing unless another panel shows value. Include domain discovery and all comparisons in timing against packed contraction. Widening a body catalogue invalidates its restricted filter. Never merge across incompatible exteriors, independently choose a route at each site, or delete structural rights on the strength of a numerical test.

## What the archive already rules in or out

Each study linked below retains its own setup, holdouts and cost definition. Counts across successive studies reuse observations. Post-opening work excludes common preparation where the archive does so.

| Study and comparison | Measured result and implication |
|---|---|
| [Backward demand](../../../ogi-phylo-results/grammar-demand-coupling-sheaf.hCEvJ1XD/RESULTS.md), [fixed attachment](../../../ogi-phylo-results/startmat-spectral-components.NQQb2ScW/RESULTS.md), [vector stalks](../../../ogi-phylo-results/startmat-vector-stalks.gfEIagUF/RESULTS.md) | Of 392 early Startmat pairs the two joint-only gains ranked 4 and 10 by signed price, 4 and 19 by pooled coexact. Two probes already priced the entire bank. A prepared direct scan took 2.3–2.9 ms versus 31.2 ms for projection. Test upstream of profile acquisition. |
| [Exterior refinement](../../../ogi-phylo-results/grammar-exterior-refinement.xJu93V4s/RESULTS.md), [crossed control](../../../ogi-phylo-results/grammar-crossed-exteriors.cMY85GN9/RESULTS.md), [actual crossings](../../../ogi-phylo-results/startmat-crossed-vector.8XxXqGd6/RESULTS.md), [coupled production](../../../ogi-phylo-results/grammar-coupled-coordinates/RESULTS.md) | Three d1/d4 cuts had uniform corrections. A deliberately crossed example reversed order. In four early Startmat holdout cuts all 174 changed crossings had disjoint support. In late d4, 43,880 legal nested pairs narrowed to 311 possible wins and one verified 14,243. Keep narrow-support exploration. |
| [Prospective ordering](../../../ogi-phylo-results/grammar-spectral-prospective/RESULTS.md), [paired changes and solver reuse](../../../ogi-phylo-results/startmat-spectral-delta/RESULTS.md) | Seven owners, 6,473 pairs and 324 frozen schedules gave no whole-score lead for spectral. On eleven paired panels 449 response changes in 18,808 recipes gave zero newly strict compounds. A wider census found three new strict cases, all additive. Reusing factors reduced 900-face numerical time from 1.157 to 0.175 ms. Protect absolute singleton improvements even at zero interaction. |
| [Cellular sheaf](../../../ogi-phylo-results/grammar-cellular-sheaf/REPORT.md), [sieve and cubes](../../../ogi-phylo-results/grammar-spectral-sieve/RESULTS.md) | Moving a face out of the complex relocated all 6.25 units of its coexact energy to harmonic. Through/avoid route prediction matched 72/72 known d4 cells but lost on harder faces. Coexact had zero unique bests on 216 competitive schedules. The 831 matched cube cases motivate tracking legal enablement separately from third differences. |
| [Five-hour study](../../../ogi-phylo-results/grammar-spectral-five-hour/REPORT.md) | Direct matched or beat spectral on four owners across three seeds. In one d4 Source, three individually worse donors together led to 14,509 from 14,513. Distinct Startmat producers at 59,906 and 59,913 recombined to 59,903. Preserve the ability to buy complementary physical productions even when their literal scores lose. |
| [Twelve-hour study](../../../ogi-phylo-results/grammar-spectral-twelve-hour/REPORT.md) | Early d4 modal and signed rankings recovered six gains in 21,319 vs 32,248 products. With stronger exact gating and a live incumbent both spent 9,955. A signless mode closed 365 conflict vetoes at eight tests per root versus 367 for direct parity. A three-original obstruction escaped pair tests. Include higher-order conflict witnesses and live repricing in every comparison. |
| [Local patterns](../../../ogi-phylo-results/hierarchical-site-patterns/RESULTS.md), [hierarchy and spectral controls](../../../ogi-phylo-results/hierarchical-spectral-3h/RESULTS.md) | Local joins reduced retained chart work 7.69% but update time rose 5.25%. In a separate 59,906 run, preserving an old optimal connector on a conditional tie reduced proposed group occurrences from 4,499 to 242 and improved 59,850 to 59,791. Optimize the physical cost of the selected backtrace. |
| [Pattern closures](../../../ogi-phylo-results/pattern-directed-closures/RESULTS.md), [masked intervals](../../../ogi-phylo-results/masked-split-intervals/RESULTS.md), [masked pair first](../../../ogi-phylo-results/masked-pair-first/RESULTS.md) | At 2,048 units per aperture early d4 demand gained six points versus one by signed, while the root bank gained nine at 65,536. Late d4 masked and singleton closures recombined to 14,242. Pair-first expanded historical target coverage from 2 to 17 apertures without an added matched-budget gain. Price collateral losses and monitor generation coverage. |
| [Anchored exterior](../../../ogi-phylo-results/anchored-exterior-spectral/REPORT.md), [test design](../../../ogi-phylo-results/spectral-test-design/REPORT.md), [cold pairs](../../../ogi-phylo-results/spectral-cold-acquisition/REPORT.md) | Zero strict among 72 open fresh bodies. On archived late positives direct interval ranking found the first in four reads versus 153 for Hodge. In the first genuinely cold held graph, components had at most two nodes. A larger supplement changed 14 forecasts and zero purchases relative to local. Require room for a different action. |
| [Triplets](../../../ogi-phylo-results/spectral-triplet-acquisition/REPORT.md), [pair optima](../../../ogi-phylo-results/pair-optimal-layout-study/REPORT.md) | At 100,000 post-common units direct reached 59,916 and spectral 59,921 from the same 59,922. All 24 beneficial early triplet replies had zero extra projected floor. On a fresh deck targeted refinement of paid pair layouts recovered the same 13 winning shapes as exact triplets at 33,164 vs 54,235 units to full gain. Triplets bought the first gain sooner and six additional negative certificates. Separate constructive and proof rewards. |
| [Raised fitting cap](../../../ogi-phylo-results/spectral-raised-cap/REPORT.md), [late repetition](../../../ogi-phylo-results/spectral-raised-cap-late/REPORT.md) | Early four-round warm-only reached 59,891 and 59,898 at 25k and 75k per round vs converged spectral 59,896 and 59,902 on different initial decks. Late all six reached 59,440. Triplet-only certified 20 families using 246,784 units vs spectral 17 at 300,000. At 59,434 all tied, and reducing 24/24/22 atoms to 9/8/6 signatures let subset DP close all three residual apertures. |
| [Bundles and quads](../../../ogi-phylo-results/late-arity-and-bundles/REPORT.md), [adaptive routing](../../../ogi-phylo-results/startmat-adaptive-arity/REPORT.md) | Fixed-route quads closed two of three late one-point gaps. An all-active solve on 6–7 signatures gained an extra early point at higher work. The 13-production prerequisite case was score-additive. The fresh staged early portfolio hit 59,904 while a direct laminar portfolio hit 59,902. Record missing rights and failed legality checks explicitly. |
| [Global budget and transfer](../../../ogi-phylo-results/startmat-budget-and-pattern-transfer/REPORT.md), [demand and crossed exteriors](../../../ogi-phylo-results/startmat-demand-exterior-combined/REPORT.md) | Under 450k per round routing gained one early point and two late certificates. Protection transfer lifted top-16 hits from 25 to 54 of 144 with the same strict winner. A new coupled gain at 59,914 → 59,913 removed an adverse event at 10,755 to expose a saving at 11,674. Direct signed reached it at 118,475 units versus 131,632 for hierarchy. Preserve signed costs per original. |

## A prospective spectral comparison

Build a bipartite graph between **unbought conditional tables** and **still-open physical decisions**. Each edge means that buying this table can change that decision under an actual route. Collapse identical numerical keys for computation and retain every physical recipient. Give each decision total weight one across aliases. The [current normalized contact model](../GRAMMAR-SPECTRAL-SEARCH.md) is a control. Raw endpoint differences are a gradient, so attach signed *role-specific* observations to this graph only when they are actually paid.

On components where an unpaid reply can change two or more live decisions, compare a direct benefit-per-unit queue with a diversity tie-break. Form a decision-by-table matrix $B$ of reachable interval reductions divided by the square root of the charged table cost. A table’s column is $v$. Among otherwise equal offers, favor high $v^T(I+\sum_{u\text{ bought}} uu^T)^{-1}v$ on current rows. This discounts repeated directions. Use a cheap distinct-decision count and one-hop interpolation as matched controls. This is a proposed numerical heuristic. It gives no safe exclusions. Disable it for singleton decisions and components unable to change the next purchase.

Freeze named and numerical aliases together across owners. Hold out entire attachment clusters. Recheck the live incumbent after each purchase. Compare the first strict witness, verified TOTAL at matched CPU and chart work, number of independently closed families, and topology availability after the next generation. Charge input preparation, basis updates, rejected or capped attempts and publication. Keep the signed, eager, targeted warm and all-active controls on identical menus. If the spectral tie-break changes no purchase or gains only on forecast error, retire it on that regime.
