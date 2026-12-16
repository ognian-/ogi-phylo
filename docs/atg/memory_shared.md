# Shared action forecasts and the response of coherent blocks

A neutral admission can change which sites can be satisfied together. In d3 there were **666 four-site blocks** whose proper subsets could all attain the singleton minima in the old grammar, even though no common derivation attained all four. After admission, all four minima became jointly attainable and the donor alone could not do it. The verified full score stayed at 9,364. This gives a concrete test for learning which new combinations are worth retaining.

## One operator for two tasks

The [temporal lock](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/temporal/lock.json) and [proof plan](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/spectral/plan.json) pin the same [operator](memory_shared.py). The shared interface maps an eligible action in its current state to subsequent measured responses. Each task has its own training labels, feature meanings and units. There is no cross-task pooling of outcomes. Every model returns a forecast, with all acceptance and proof checks left to the respective exact evaluator.

| Use | Training row | Response | Group for weighting and shuffling |
|---|---|---|---|
| [Optimizer](memory_temporal.py) | A feasible neutral parent and priced continuation, its reply support, block features and producer schedule | Savings in each of four successive pairs of jobs, and work | Founder within clock |
| [Certifier](memory_spectral.py) | A proposed action and its previously observed signed margins, payments and support under successive duals | Violation divided by the square root of the support size, plus its share of positive new row weight | Observed acquisition round |

See the [optimizer study](memory_temporal.md) for the frozen decisions, exact symmetry rule and separate physical overlay. The [certifier study code](memory_spectral.py) includes the warm start, exploration reserve and direct history controls. Both callers build eligible menus before ranking. On the optimization side only forecast gains are averaged across the identified equal-price symmetry class. Work can differ under the relabeling.

### Decomposition

Let rows be actions. Fit a separate unpenalized response mean and ridge coefficients on weighted, centered features. Each group with observations gets equal total weight. Estimate all moments and degrees on the training prefix. Clip standardized deviations to eight standard deviations in either direction. A constant training coordinate contributes zero deviation. The optional feasibility mask gives a maximizing selector negative infinity for unavailable actions.

* **Direct** uses the standardized coordinates.
* **Normalized** separates positive and negative deviations and the exact zero set in original units. Divide each incidence by the square root of the product of its row mass (at least one) and weighted training column mass (with a pseudocount of one over training size). Above 24 features a fixed hash folds each channel separately to 24 bins.
* **Spectral** adds signed pair products of standardized features to normalized incidence. Up to seven inputs all distinct pairs are used. Otherwise 24 fixed Rademacher projections of the squared linear forms, minus the diagonal terms, probe the off-diagonal products. The largest lifted feature matrix has 96 columns. These are weighted response coordinates on the same action, preserving which features occurred together.
* **Residual** adds a spectral fit of the in-sample direct residuals to the direct forecast. **Shuffle** permutes complete residual vectors within group before this second fit. Without groups or with only singleton groups the permutation is global.

For the last four modes, diagonalize the feature-side Gram matrix and apply the ridge filter to all singular modes. For singular value \(s\), the multiplier is \(s/(s^2+\lambda)\), with \(\lambda\) one tenth of the mean Gram diagonal, floored at \(10^{-10}\). These contrasts test the representation and conditioning. An eigensolver alone would reproduce an ordinary ridge solve on identical features. This implementation requires no dense action-by-action eigendecomposition.

The reusable `history_features` also handles missing observations. A transition is counted only if adjacent margins were both observed. It exposes positive support, tightness, demand entry and exit, tight-to-positive and slack-to-positive rates and signed drift. The certifier computes task-specific counterparts directly from each available prefix. The optimizer learns increments across future job barriers using pre-dispatch features. None of the retrospective block results below entered either forecast lock.

## Exact response to the d3 and d4 neutral donations

We revisit the terminal baseline and release owners in the [physical admission study](reach_policy.md). Each release admitted a single neutral exchange donor. Both owners share the same singleton minima, named clades and partition rules, and different connections between rules. The two donors redistribute the cost of the old witness across 43 sites on d3 and 74 on d4, offsetting 22 and 40 steps of gains by equal losses.

For block \(B\), write \(b(B)\) and \(a(B)\) for minima under the old and merged grammars. A single physical derivation must serve every site of the block. The independent lower value is \(L(B)=\sum_{i\in B}b(\{i\})\). Compare the merged score both to the old score and to the literal union \(u(B)=\min(b(B), c_B(\text{donor}))\). We check \(L\le a\le u\le b\) on every row.

A **new order** gain means \(a(B)<b(B)\) while every proper subset has unchanged cost. The final column below requires the stronger event that every proper subset already attained its independent value and the merged block now attains its own, strictly beating the literal union.

| Panel | Blocks | Lower than old | Below union | New order | New order below union | Newly compatible below union |
|---|---:|---:|---:|---:|---:|---:|
| d3 pairs | 9,591 | 17 | 11 | 17 | 11 | 10 |
| d3 triples | 437,989 | 2,375 | 1,615 | 651 | 377 | 217 |
| d3 quadruples | 14,891,626 | 151,357 | 111,787 | 3,087 | 2,066 | 666 |
| d4 pairs | 64,261 | 63 | 55 | 63 | 55 | 55 |
| d4 triples | 7,647,059 | 11,797 | 9,845 | 360 | 211 | 117 |
| d4 quadruples, seeded 100 | 3,921,225 | 0 | 0 | 0 | 0 | 0 |
| d4 quadruples, exploratory 72 | 1,028,790 | 58,926 | 54,150 | 31 | 31 | 0 |

[Grades for d3](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/shared/d3/grade.tsv) · [Grades for d4](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/shared/d4/grade.tsv) · [Exploratory d4 panel](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/shared/d4/target.tsv)

Rows use all potentially varying alignment positions for d3 (139 of 10,299) and all pairs and triples among such positions for d4 (359 of 3,221). Invariant sites add the same constant on every derivation. Thus the reported new-order counts also exhaust the entire alignment for those orders. The grades separately count reductions repeated by appending invariant sites.

For d4 quadruples the fixed seeded sample of 100 positions missed every changed pair. Site 927 alone participates in 50 of the 63 changed pairs. The exploratory panel ranks positions by changed pair degree and uses the first 72, breaking ties by alignment position. This captures all 65 endpoints. It uses observed responses to study where the effect resides. The contrast is unsuitable as an unbiased estimate of forecasting benefit. A prospective version should select columns from support changes computable before dispatch and reserve a uniform sample to measure blind spots.

Two examples use one-based alignment coordinates.

| Case and sites | Independent | Old | Donor | Merged |
|---|---:|---:|---:|---:|
| [d3](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/shared/d3/witness.tsv) 354, 3138, 3432, 5769 | 34 | 35 | 35 | 34 |
| [d4](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/shared/d4/witness.tsv) 13, 735, 927 | 73 | 74 | 76 | 73 |

### Why these counts are tractable

1. The [block oracle](memory_shared_blocks.py) first computes single-site Sankoff minima. A second recursion chooses an internal state before allowing the worst child alternative in each physical slot. By induction this bounds the cost of every fixed derivation from above. Equality with the minimum certifies that a site is invariant. The union of potentially varying sites over the two owners defines the working columns.
2. The [diagram compiler](memory_shared_diagram.py) represents the Fitch response of a site as a function of one categorical variable per physical slot. A variable selects one of its legal child nodes. Variables at unvisited nodes do not affect that derivation. Disjoint child leaf sets preclude selecting the same physical node twice. Any assignment yields a derivation and any derivation extends to such an assignment. A leaf of a diagram stores a Fitch mask and a cost. At a polytomy count how many child masks contain each state and pay the number of children less the largest count. At the root include the fixed reference edge. Merge identical decision tuples and suppress choices whenever all outcomes coincide.
3. The [product DP](memory_shared_diagram.cpp) advances the highest pending slot simultaneously in every diagram that tests it. It minimizes over the common choice. A sum of individual suffix minima allows early exit when attained. The bounded memo table stores complete keys, so collisions cause recomputation. Aliases with different physical rights remain distinct even if named partitions coincide.
4. An independent [Hamming Sankoff oracle](memory_shared_blocks.cpp) minimizes whole-block messages over physical alternatives. A separable transform propagates the \(4^k\) assignment costs along edges. Traceback recovers an explicit topology, which is independently rescored over all potentially varying sites. For d3 the [witness cover](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/shared/d3/summary.tsv) reuses these residual vectors to verify **every** pair and triple in both owners. On a triple, the excess must exceed or equal the maximum pair excess and half the sum of pair excesses, rounded up. Any witness attaining that lower bound proves equality. Other rows invoke the oracle.

The [grade](memory_shared_grade.py) cross-checks both owners on 241 d3 and 203 d4 challenges spanning all three orders. The [audit](memory_shared_audit.py) walks each selected merged topology, checks legal arcs and complete named-tip coverage, and computes full-alignment cost. All 82 d3 and 61 d4 challenge witnesses beating the literal union used at least one newly enabled projected rule connection. Their full scores were **9,365–9,368** and **14,249–14,506** respectively, above the incumbents of 9,364 and 14,229. Tie choices minimize only block cost. A better full-score completion could exist. A useful next test would predict the outside-block cost of a new joint response, or keep several alternative completions to represent that uncertainty.

All block values concern the tested grammars only. A reduced block minimum means the grammar can represent a cheaper block. It is neither a verified whole-alignment improvement nor a higher global lower bound.

## Reproduction

Run in `docs/atg` with NumPy and the sibling results archive. The first independent d3 coverage run is slower than diagram pricing. Keep `--check` to compare with the stored arrays and tables, or omit it to populate an empty output tree alongside the historical reach archive.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
M=../../../ogi-phylo-results/atg-memory.Vqv2L2c4
mkdir -p "$M/shared"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror -fPIC -shared memory_shared_blocks.cpp -o "$M/shared/block.so"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror -fPIC -shared memory_shared_diagram.cpp -o "$M/shared/diagram.so"
python -B -m unittest memory_shared_test
python -B memory_shared_blocks.py "$M" d3 --check
for case in d3 d4
do
  python -B memory_shared_diagram.py "$M" "$case" --check
  python -B memory_shared_grade.py "$M" "$case" --check
  python -B memory_shared_audit.py "$M" "$case" --check
done
python -B memory_shared_target.py "$M" --check
```

The [tests](memory_shared_test.py) cover missing observations, group weighting, utility masks, held-batch independence, a pure pair interaction, lexicographic block indexing, correlated aliases with flat singleton prices and nonbinary roots. The arrays index the active positions from zero. Witness tables use the original one-based columns.
