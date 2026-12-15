# E3–E4. Buying the next shape inequality

**Pricing against the current solution beat ranking by direct gain on 21 of 200 panels and lost on four.** Each policy could admit one new family of inequalities. Opening all pairs of paid blocks then gave the largest gain. With that menu, the previous lower endpoint plus the new evidence matched the enumerated optimum on 195 cases, up from 143. Removing all messages between shape tables still reached 192. Most of the gain came from richer paid rows.

These are deliberately small, previously studied [G4 fixtures](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/README.md). Pricing uses exhaustive enumeration. This is a finite test of the bound and the nomination rule. There is no native certificate change, speed claim, new d-series record or held-out forecast.

## Keeping the comparisons separate

The prior is the stronger of the archived ordinary native lower and the [best two overlapping four-tip panels](geo_shape.md). Each column counts cases. Equality of a lower to the known optimum does not imply the archived run supplied an attaining tree.

| Evidence | Exact alone | Beats prior | Exact with prior |
|---|---:|---:|---:|
| Prior | 143 | 0 | 143 |
| Best single five-tip panel | 130 | 30 | 156 |
| Best integral allocation to independent four-tip panels | 93 | 0 | 143 |
| Fractional allocation to those panels | 98 | 6 | 146 |
| Same with messages on shared triples | 102 | 9 | 148 |
| Add free five-tip connectors | 102 | 10 | 148 |
| Best disjoint matching of directly scored pairs without shape tables | 54 | 10 | 147 |
| Admit one pair by direct gain | 129 | 33 | 159 |
| Admit one pair by mean interaction across shapes | 133 | 37 | 161 |
| Admit one pair by reduced cost | 144 | 44 | 167 |
| All pairs without messages | 179 | 54 | 192 |
| All pairs with messages | 184 | 56 | 195 |

[Outcomes](../../../ogi-phylo-results/atg-flow.32u9r9gL/shapes/results.tsv) · [Paired comparisons](../../../ogi-phylo-results/atg-flow.32u9r9gL/shapes/comparisons.txt) · [Integer certificates](../../../ogi-phylo-results/atg-flow.32u9r9gL/shapes/proofs.jsonl)

The integral control partitions blocks into any number of groups and chooses the best rooted quartet for each group by subset DP. With the same cells, fractional payments raised 16 independent bounds. Linking the fractions through shared triples raised nine more. A free five-tip connector represents all 105 rooted shapes and agrees with each four-tip face. Adding every such connector raised only case 190, from 34 to 35. This is a separate branch. The mixed rows below use only four-tip panels and shared triples.

With all merged rows, messages raised six bounds over the same disconnected menu (016, 024, 028, 075, 137 and 190). In 190, independent allocation gave 36. Messages raised the exact rational credit to 36,258,004 / 1,000,000, which proves 37. The mixed menu beat the stronger of prior and direct five-tip pricing on 42 cases. Direct five-tip pricing still beat it on 090 and 188, both already covered by ordinary evidence. Five cases remain below optimum after pooling the prior and the mixed menu (006, 033, 059, 099 and 189).

## What is paid and what cancels?

Use every original G4 block once in a base floor. For paid block b, let its exact independent minimum be $l_b$ and its excess on topology T be $e_b(T)=c_b(T)-l_b$. Retain singleton credit on any omitted coordinates. The base B includes both parts. For a four-name set Q, a rooted shape s and a singleton or pair A of block IDs, compute

$$
r_{QA}(s)=\min_{T|_Q=s}\sum_{b\in A} e_b(T).
$$

A merged row can expose incompatible preferences even within a fixed shape. Each such row covers up to six original coordinates. With denominator D, allocate nonnegative integer payments $x_{QA}$ subject to $\sum_{Q,A\ni b}x_{QA}\le D$ for every b. Thus every full tree pays at most its available excess. The same block can contribute to many rows without overspending. In the full mixed solution 145 cases used fractional payments. This count alone does not establish that fractions were necessary.

On a shared triple, connect the first panel to every other panel containing it. In the connector control also connect each five-tip panel to each four-tip face. Send a signed integer vector on every edge, indexed by the common induced shape. Add it at the first endpoint and subtract it at the second. The replayed lower is

$$
B+\left\lceil D^{-1}\sum_Q\min_s\left[
\sum_A x_{QA}r_{QA}(s)+\sum_{e\ni Q}\epsilon_{Qe}m_e(s|_e)
\right]\right\rceil .
$$

On an actual tree the two entries of each message cancel. Replacing consistent choices by independent minima can only lower the sum. Round once. Neither an unverified solver objective nor an incomplete shape table grants credit.

## Steering a limited row menu

The [proposal code](flow_shape.py) fits a linear program with local distributions $\mu_Q$ over shapes, matching marginals on shared faces and nonnegative block prices $z_b$. It minimizes $\sum_b z_b$ subject to $\sum_{b\in A}z_b\ge E_{\mu_Q} r_{QA}$ for every available row. The dual supplies payment and message suggestions. Quantize at D = 1,000,000, clip payments to the exact remaining capacity and recompute each minimum with integer arithmetic.

Fit on singleton rows first. Score each new pair by the maximum over Q of $E_{\mu_Q}r_{QA}-\sum_{b\in A}z_b$. The winning pair is available at every Q on refit. Compare choosing the largest independent merge gain or the largest mean of the joint price less the two singleton prices under uniform shapes. All three inspect the same 812,940 new cells. Break ties in block order after rounding the reduced cost to eight decimal places.

The reduced-cost choice won 18 times and lost five against uniform interaction. A positive score preceded 75 integer improvements and 61 non-improvements. None of the 64 nonpositive cases improved. A violated inequality cuts off one fractional solution. Another optimum may survive, or a gain may fail to cross the next integer. Future tests should price candidate rows without first evaluating the entire menu and should measure stability under alternative optimal distributions.

## Reproduction

The generator uses Fitch scores and root bipartitions. The [independent checker](flow_shape_check.py) starts from original bytes, checks named observation and reference pins, generates trees by inserting each tip on every edge, and recomputes all prices used in each certificate with four-state Sankoff including the fixed reference. Only the four to seven foreground names need enumeration. The other names equal the reference and can be restored at the reference edge without affecting foreground restrictions. All 1,600 mixed and fractional certificates passed. The checker validates the numerical evidence for each chosen menu. Reproduction of solver choices and the integral and five-tip controls requires the generator. The [tests](flow_shape_test.py) cover repeated payment, rounding, restriction composition and fixed-reference cost.

~~~sh
export OPENBLAS_NUM_THREADS=1
out=$(mktemp -d)
python3 -B docs/atg/flow_shape_test.py -v
python3 -B docs/atg/flow_shape.py "$out"
python3 -B docs/atg/flow_shape_check.py "$out"
python3 -B docs/atg/flow_shape_report.py "$out"
~~~

The [archive](../../../ogi-phylo-results/atg-flow.32u9r9gL/shapes/) includes an interrupted early solve in the slower dual formulation. Only the complete primal run contributes to these tables.
