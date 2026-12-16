# When to keep a partner on Startmat

**The decision to spend a check mattered much more often than the choice among tied partners.** On two reconstructed Startmat paths, 828 menus had partners tied at today's price. Only 12 gave different next-step savings. At 325 checks, updating a direct price model after each observed transition found 323 useful choices. The fixed spectral model found 319, the unfiltered operator 319.67 in expectation and current marginal gain alone 313.17.

[Reconstructed paths](response_history_frames.py) · [Forecast and grade](response_history.py) · [Frozen choices](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/lock.json) · [Coverage](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/report/coverage.tsv) · [Every transition](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/report/results.tsv) · [Summary](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/report/summary.tsv)

## The intervention

Enable a missing contact $i$ as the anchor for one chart decision. A partner $j$ qualifies if enabling the pair would strictly beat both singletons at **some** root, even a losing one. Group the partners of this anchor by equal current global score. Each group is one decision. Retain the anchor alone or preserve one additional contact from its group.

Let $C_t(S)$ be the minimum coherent parsimony score in the current chart with the subset of contacts $S$ enabled, including the reference edge. Internal states can be reassigned. The [exact degree-two chart](d2_frozen.py) supplies prices at every root. The current marginal value is $C_t(i)-C_t(ij)$. The outcome of retaining $j$ is the corresponding marginal **after** the next donor arrives. An installed contact is already included under both decisions. An unrecognized future contact would abort this comparison. The forecast uses the earlier and current charts only.

The gate predicts whether at least one choice has strictly positive future value. We score its probabilities by Brier loss, and select the top quarter of menus at each step, rounded up. Within each selected menu the second model compares partners. A hit means a strictly positive marginal for the chosen partner. Each tie in gate or choice receives uniform mass. Secondary diagnostics include admitting only probabilities above one half, and choosing a partner in every menu. The quarter budget counts proposals. It excludes the cost of constructing the full charts. Menus overlap, so their gains cannot be added to claim a tree improvement.

## Temporal and geometric controls

* **Current** ranks menus by current marginal gain and treats a positive gain as probability one. Its partner choices are uniform.
* **Direct** uses singleton and pair prices, marginal gain, local support counts and root margins. **Partners** adds endpoint degrees and common-neighbor counts, once over the union of roots and once counting each common root separately.
* **Available** records both endpoint observation flags and the number of comparable neighbors. **IDs** adds the analogous flags and counts for contacts active in a prior strict pair. Unknown history keeps its own availability mask. **Old** adds prior degrees, retained neighbors, root support, persistence and changes on comparable cells.
* **Raw** and **spectral** use the same features as Old plus a matrix with contacts as rows and root-partner combinations as columns. Stack the preceding and current adjacency channels and their signed difference on common cells. Restrict to currently active contacts, carrying their exact identities over time. Divide the contact Gram matrix $K$ by its mean diagonal. Read out both diagonals, the overlap and both entries of the off-diagonal operator applied to centered current singleton gains. The raw readout uses $K$, the filtered one $K(I+K)^{-1}$. The [earlier partner experiment](diverge_spectrum.md) motivates this comparison.
* **Shuffle** reassigns previous contact identities within each parent among currently active contacts with known history. The same permutation applies to every root. Its power as a control is limited when prior activity is constant among comparable contacts.

The logistic gate takes the logarithm of one plus menu size and the mean and maximum of every partner feature. The second model fits centered partner savings by ridge regression within tied menus. Both fits standardize with a minimum scale of 0.1 and penalty 0.05. Every training transition has equal weight, divided equally among its menus and then among their partners. Fixed fits use 447 menus from four [archived transitions](flow_natural.md). The rolling fit additionally uses all completed transitions from the same test path. Each prediction file is written before reading the destination chart.

## Two paths with late incumbent changes

Start from the historical H graft DAG. The first donor establishes a second observed snapshot. Four arrivals per path then supply outcomes. Path A adds baseline, chains-repairs, low-combined-all, combined-all and record-low from the earlier host experiments. Path B adds low-ordinary, wide-repairs, low-combined-paid, wide-combined and record-combined. These ten literals have distinct hashes. Both paths use the same named observations, founder and reference as training. This checks temporal transfer to different donor sequences on one alignment. Path order was chosen for this experiment and does not reproduce an optimizer's chronological run.

There were 8,316 oriented options, 1,576 with at least one missing prior endpoint and 62 with at least one endpoint installed on arrival. Of 1,292 menus, 616 had a useful intervention. The six transitions with an unchanged unmarked price had no variation among tied partners. On each final arrival the unmarked price fell from 59,419 to 59,418. Each caused 38 errors in the rule that predicts future usefulness from current gain.

| Gate and choice | Fixed Brier ↓ | Fixed hits at 325 | Rolling Brier ↓ | Rolling hits at 325 |
|---|---:|---:|---:|---:|
| Current | .0588 | 313.17 | .0588 | 313.17 |
| Direct | .1926 | 304 | .1330 | 323 |
| Partners | .1865 | 304 | .1264 | 316 |
| Available | .1759 | 304 | .1285 | 316 |
| IDs | .1919 | 310.67 | .1353 | 316 |
| Old | .1913 | 315.67 | .1393 | 316 |
| Raw | .1863 | 319.67 | .1316 | 316 |
| Spectral | .1862 | 319 | .1306 | 316 |
| Spectral shuffle | .1812 | 317 | .1305 | 315 |

The frozen spectral gate plus the partner-only chooser also found 319 useful partners. Holding the partner-only gate fixed and changing only the chooser to spectral left the total at 304. Filtering gave no clear advantage over the raw readout. The active-ID shuffle matched the ID model. All 6,740 options with two observed prior endpoints had both active, so this sample gave little leverage to separate prior activity from availability. These rows repeatedly reuse contacts, trees and paths. They cannot supply 1,292 independent replications.

## Keep the current price ordering

After observing these results we tried a second policy. Spend the same quarter budget in descending order of current marginal gain. At the price where the budget runs out, use the learned probability to decide which remaining menus to check. Keep the same learned partner choices within each menu. This fixes the sum of current predicted gains exactly. An additional control discounts the costs at a single root by one, two or three points under both decisions. Average the positive-gain indicators, or the gains themselves, over every root and discount. This probes sensitivity to a common change in root prices.

The [additional paths](response_history_stress.py) place stronger donors earlier. C uses native, transfer, best and auto-live. D uses union-3, union-transfer, current-pairs and current-portfolio. All eight literals have distinct hashes from the previous ten. Their searches reuse historical material. The [boundary comparison](response_history_ties.py) uses the frozen fit throughout, checks the A and B predictions against the first run, and recomputes labels from the sparse target supports after transporting keys back to their original chart. This second readout checks extraction and transport and shares the same underlying chart calculation.

| Secondary rule at the current price boundary | A and B hits at 325 | C and D hits at 125 |
|---|---:|---:|
| Uniform | 313.17 | 34.10 |
| Direct | 310 | 32 |
| IDs | 316.67 | 35 |
| Raw | 321.67 | 35 |
| Spectral | 321 | 41 |
| Spectral shuffle | 319 | 38 |
| Common root discount, by hit or gain | 325 | 41 |
| Maximum under the per-step quotas | 325 | 41 |

[Summary](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/boundary/summary.tsv) · [Per-step comparison](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/boundary/details.tsv)

The discount control reached the attainable hit count on all four paths. The algorithm only needs the minimum across roots and the value at the discounted root. For a cost vector $v$ and a discount $d$ on root $r$, the new minimum is $\min(\min_s v_s, v_r-d)$. Use the same $r,d$ in both cost vectors before subtracting. A partner earns credit for remaining useful across these common perturbations. No training is needed.

This is a narrow signal. **All 50 useful C and D menus occurred on D's first graded arrival** and only 41 could be checked that step. In the five other transitions even a perfect ranker would have spent 84 checks without a hit. They give a concrete reason to forecast whether to allocate any checks to an entire arrival, separately from deciding which menus to check. The next comparison should vary the donor regime and hold out complete alignments. Keep the discount control alongside temporal filtering. All 11,926 post-arrival option gains across the four paths matched the separate extraction from sparse supports.

## Reproduction

Use the sibling results checkout, Python with NumPy and SciPy, and an empty output directory. Set `D` below to reuse the archived frames and lock when rerunning only the grading drivers with fresh `--report` and `--out` destinations.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
D=$(mktemp -d)
python3 -B docs/atg/response_history_test.py
python3 -B docs/atg/response_history_frames.py "$D/frames"
python3 -B docs/atg/response_history.py "$D" --lock
python3 -B docs/atg/response_history.py "$D"
python3 -B docs/atg/response_history_stress.py "$D/frames"
python3 -B docs/atg/response_history_ties.py "$D"
~~~

The [archive](../../../ogi-phylo-results/atg-response.ipIBLdJA/history/) contains frame hashes, the frozen specification, forecasts, reference grades and a byte-identical repeat of the original eight-transition study. The small tests cover unknown history, reordered contacts, donor installations, common price discounts and exhaustive lexicographic quota checks. This experiment supplies conditional chart prices and forecasts. It makes no claim of improvement to a verified tree or global bound.
