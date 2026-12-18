# R13 · Does changing slack predict the next d3 packing?

**Previous payments predicted a small set of returns.** Among rows currently unpaid, ranking by direct mass one step earlier put nine next-step activations in the first 50 places on each of two transitions. Ranking by the latest slack put fewer than one there in expectation. Changes in slack alone recovered none. These are two related transitions on one trajectory, with direct payments as the outcome. A positive payment need not be essential to the proof or increase the integer lower bound.

## Recovering the prices

The [growth study](R13-fast.md) recorded each discovery slate. We started with its R12 continuation bank and used the precomputed [panel A history](../../ogi-phylo-results/larch3-r13.0nYf7N7K/panel/d3/a/). After each of the first three discovery steps, we independently reopened that step's own checkpoint with `refit --fast --history`. No new generation rounds ran. This reconstructs a price vector available before the next action. Multiple optimal duals can exist, so the precise numerical vector from an earlier process remains unknown.

| Step | Rows | Directly paid | Original charge | Repriced charge | Global LB |
|---|---:|---:|---:|---:|---:|
| 0 | 26,830 | 478 | 7,943.82897259 | Same | 7,944 |
| 1 | 27,453 | 478 | 7,944.43536370 | 1,251,121,459 / 157,484 | 7,945 |
| 2 | 28,057 | 498 | 7,944.99967595 | Same | 7,945 |
| 3 | 28,653 | 526 | 7,946.31982078 | Same | 7,947 |

All four supports were unchanged. At step 1 rational reconstruction changed 297 masses by at most 7.59 × 10⁻⁹ each. The charge increased by 0.00000116246. At steps 2 and 3 the proof files were byte identical to the discovery outputs. The three new solves took 188.51 seconds on CPU 6 with other activity on the machine. They used 16.659 billion work units, including 0.099 billion for history, and 2.126 billion further verification units.

The [driver](benchmark-r13-prices.sh) pins source, proof and checkpoint digests and checks each history against its result. It independently reconstructs both signed column loads and both objectives as integers on each slate's own denominator. Adjacent frames must have identical observation and reference hashes, block keys and column ordering. Row identity uses separate `p` and `g` ordinals so a new primitive cannot change an old cut's identity. Every inherited row must agree on kind, index, right-hand side, divisor, signed coefficient vector and cut ingredients. The numerical prices support prediction only. The native proof checker establishes the interval.

## Forecast protocol

At step *t*, rank only rows already present at *t* − 1 and directly unpaid at *t*. The scorer receives only these two snapshots. Its target is positive direct payment in the original next discovery slate. A primitive used indirectly in a paid cut can still be directly unpaid. New inequalities and those with only one observation never enter the candidate set.

| Forecast | Candidates | Activated | Still paid from current step | Paid with only one prior observation | Paid on arrival | Total paid next |
|---|---:|---:|---:|---:|---:|---:|
| 1 → 2 | 26,363 | 54 | 423 | 5 | 16 | 498 |
| 2 → 3 | 26,971 | 59 | 448 | 4 | 15 | 526 |

For a stored inequality with coefficients \(a\), right-hand side \(b\) and divisor \(d\), slack is \(s_t=(a^\top x_t-b)/d\) using every site and private occurrence price. Lower slack ranks first. Closing slack ranks by \(s_{t-1}-s_t\). Linear extrapolation ranks by \(s_{t-1}-2s_t\). Older mass ranks by direct weight at \(t-1\). We round scores to the nearest 10⁻⁷ before ranking. ROC AUC gives ties half credit and shortlist hits average over uniform tie breaking.

| Ranking | AUC 1 → 2 | AUC 2 → 3 | Hits in 200, 1 → 2 | Hits in 200, 2 → 3 |
|---|---:|---:|---:|---:|
| Latest slack | 0.864 | 0.892 | 1.51 | 2.06 |
| Older mass | 0.582 | 0.584 | 9.25 | 10.26 |
| Closing slack | 0.478 | 0.530 | 0 | 0 |
| Linear extrapolation | 0.851 | 0.863 | 1 | 0 |
| Latest slack, then closing | 0.861 | 0.889 | 1 | 1 |
| Latest slack, then width | 0.890 | 0.926 | 11 | 10 |
| Older mass, latest slack, width | **0.902** | **0.934** | **13.17** | **14.42** |

The signals resolve different parts of the ranking. At step 1 just 56 dormant rows had positive mass one step earlier. Nine returned. At step 2 ten of 55 returned. Slack distinguished a much larger pool of plausible rows, with 34 of 54 activations and 47 of 59 activations in its zero bin. That bin also contained thousands of negatives. A simple tie breaker helped. Width here is \(\sum_j |a_j|/d\), with larger values first. Rules with multiple terms use them in the stated order, breaking ties only. We examined the width combinations after seeing the initial results. Their apparent advantage needs testing on fresh trajectories.

## Can opposing movements hide information?

A slack difference sums signed changes. To measure changes that cancel, we also computed

\[
\frac{\sum_j |a_j\Delta x_j| - |\sum_j a_j\Delta x_j|}
{2\sum_j |a_j|}.
\]

Among rows tight today and directly unpaid at both snapshots, this score achieved AUC 0.546 and 0.605. Width alone reached 0.711 and 0.757. A [matched control](../../ogi-phylo-results/larch3-r13.0nYf7N7K/prices/matched.tsv) compares each activated row with currently tight negatives of the same kind and width, all unpaid at both snapshots. With equal weight per comparable activation, cancellation reached 0.542 and 0.526. Closing slack reached 0.482 and 0.490. There were 26 and 38 comparable activations. Weighting every pair equally instead gives cancellation 0.500 and 0.712, showing the sensitivity to large comparison groups. On matched incidences alone the equal-activation figures were 0.521 and 0.451.

The next prospective test should reserve a small set of slots for formerly paid rows, then prioritize tight, wide inequalities. Compare this with the same schedule plus a price-change signal inside matched groups. Measure first payments separately from returns, and test the impact on verified bounds at a fixed computation budget. The present forecasts provide no evidence that simply following a shrinking slack beats the latest value.

## Reproduction

The [archived measurements](../../ogi-phylo-results/larch3-r13.0nYf7N7K/prices/) include exact charges, history and proof hashes, per-row features and labels, matched comparisons and tie-aware rankings. The script uses the archived native executable, Bash, standard Unix tools and a C++20 compiler. The final argument `--analyze` reuses existing histories. To reproduce the three native solves, choose a new output directory and omit that argument.

~~~bash
S=$HOME/github/ogi-phylo-results/larch3-r13.0nYf7N7K
T=$(mktemp -d)
publication/benchmark-r13-prices.sh "$S" "$T/prices" 6
(cd "$T/prices" && sha256sum --quiet -c SHA256SUMS)
cmp "$T/prices/scores.tsv" "$S/prices/scores.tsv"
~~~
