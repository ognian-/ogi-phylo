# T28 · Does the exterior predict the value of an early purchase?

[Opening and physical continuation](T28-live.md) · [Earlier experiment](T27-response.md) · [Frozen program](../tests/topology_family/t28_live_forecast.py) · [Candidate forecasts](A28-B28/t28-live-forecasts.tsv) · [Comparison](A28-B28/t28-forecast-comparison.tsv)

**No forecast beat the first matched offer.** The primary trial held the purchased permissions through two native donations. Its score and count ties persisted in every group, also under common donors. Allowing a refill after one grant created seven informative groups. Each of the three forecasts hit a best final choice six times out of ten on this arm. The first matched offer hit eight times.

## Signals available before the next physical call

Each of the ten d10 histories has two to six purchases matched on current price, winner count, slot count and native chart bill. Decisions were locked together before any resulting branch was opened. The three forecasts share a chart over the current winning grammar. Scores below are local to this grammar. No new donor is used to calculate them.

**Parent-clade risk.** Let b and n count winners before and after the purchase and let k(r) and u(r) denote their counts using a particular named split r. At equal price the derivative of the extra fraction under a log tilt of that split is

    D(r) = (b u(r) − n k(r)) / n².

Use the same 20 historical T26 histories as [the T27 omission model](../tests/topology_family/t27_response_hazard.py). The indicator is a split omitted at least once in the next two donations. Pool incidents by the parent clade and shrink toward the overall rate by one observation. In T28 no single source is known when scoring the purchase. A uniformly sampled winner uses r with probability u(r)/n. Weight D(r) by the square root of that probability times the fitted omission probability. Prefer smaller Euclidean norm of the resulting vector. This is a stability heuristic. A change could help the price.

**Exterior price.** For each winning state compute the exact number of inside realizations. Pass a histogram of Fitch profiles and counts from the reference down through all winning exteriors. To pass an exterior to a child, join it to the sibling profile and multiply its count by the sibling count. For each adjacent pair of internal nodes, the three hanging subtrees and the actual exterior supply four profiles. Reprice both rooted NNI alternatives using those same four profiles. Unchanged interior and exterior costs cancel. Multiply the three subtree counts by the exterior count. Across all profiles this must give exactly 2(297 − 2)n directed moves, including those still inside the grammar.

Restrict to neighbors missing at least one production. The score is the average per winner of 594 times the number of improving moves, plus neutral moves, plus one sixteenth of moves costing one more. The unit counts a move from a starting tree. Multiple paths to the same neighbor remain distinct. All 31 improving-move counts were zero. Neutral and near-neutral moves supplied the entire ranking signal.

**Spectral residual.** Stack weighted split vectors within a group, center each coordinate and remove its linear projection onto centered risk. Predict the exterior score from an intercept and risk, then project its residual through the Gram matrix of the remaining split coordinates. Retain the three largest positive modes, keeping ties at the cutoff. Shrink a mode of eigenvalue w by w/(w + 0.1 times the largest eigenvalue). Add back the direct prediction. This smooths a current observable. It has no fitted future labels. With just two candidates of distinct risks the intercept and risk already interpolate the two exterior scores.

## Cost and comparison

Results here concern the full append arm. A hit means attaining the best final price and then the largest winner count at that price in the group. Tied forecasts take the earlier offer. The next column averages over a uniform decision among tied proposals. Macro concordance averages within-group fractions over the seven groups with unequal outcomes, giving a tied prediction half credit.

| Choice | Hits | Expected hits under ties | Groups with tied forecasts | Macro concordance | Extra forecast work |
|---|---:|---:|---:|---:|---:|
| First matched | 8 | 8 | 0 | 50/63 | 0 |
| Fewest winners using exactly one new permission | 8 | 73/12 | 9 | 4/7 | 124 |
| Best reachable by one named right | 8 | 73/12 | 9 | 4/7 | 1,195,660 |
| Lower risk | 6 | 6 | 0 | 59/105 | 21,122,351 |
| Exterior price | 6 | 53/12 | 6 | 11/35 | 93,193,114 |
| Spectral residual | 6 | 61/12 | 4 | 27/70 | 98,386,462 |

The two inexpensive tie scores retained substantial dependence on offer order. The [evaluation](../tests/topology_family/t28_forecast_panel.py) also computes the full hit distribution under independent uniform selection within each fixed group. Multiply the ten linear probability polynomials for a hit or miss. The mean is 67/12 and the probability of at least eight hits is 1/16. This is a descriptive control on these fixed menus. Multiple policies were tried and all groups share one alignment.

In group 9 the risk choice kept score 630. The exterior rule tied three ways, selecting the first offer. The spectral projection uniquely picked that same offer. It reached 629 after the first native grant released three slots and the branch refilled. Simply waiting and then buying through five also reached 629 for less grammar work. A follow-up should explicitly model the coupled grant and purchase.

The [work tariff](../tests/topology_family/t26_response_core.py) charges joined columns, scanned mask words and count products. The projection also charges a dense arithmetic estimate including a cubic eigensolver term. Training-history assembly is treated as resident. Timings, history loading, sorting and integer bit complexity are outside this metric. The live report includes acquisition, installation and the separate physical bills.

The [literal control](../tests/topology_family/t28_forecast_check.py) enumerates 945 six-tip trees on each of 64 menus, recomputes their scores and identifies neighbors by a single exchanged clade. It recovered all split counts and the exterior price and missing-permission histograms on 731 winners and 5,848 moves. It also checks prediction order invariance on small synthetic menus.
