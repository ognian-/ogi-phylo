# Choosing a partner for the rank probe

**A popular partner can collect credit for improvements that do not need it.** On the historical FHB grammar, ranking partners by positive interaction recovered a panel worth 59,412. The default vote rule picked a panel whose best permitted choice scored 59,413 and whose greedy choice scored 59,414. Ordinary repair already reaches 59,412. On the smaller generated menus, the interaction rule reduced the summed cost of greedy choices by 997. Spectral features helped estimate the size of the workload difference but made the choice of cheaper operation less reliable.

[Driver](rank_frozen.py) · [Historical probes](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/historical.tsv) · [312 finite menus](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/small.tsv) · [Summaries](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/totals.tsv) · [Joint d4](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/live.tsv)

## The operator

Let \(C(S)\) be the minimum score on the fixed donor grammar when contacts in \(S\) may be used. Set \(B=C(\varnothing)\). For a candidate partner \(h\) and voter \(i\), the native probe computes

\[
g_i=C(\{h\})-C(\{h,i\}),\qquad
L_h=\sum_{i\ne h}\max(0,g_i-(B-C(\{i\}))).
\]

The default ranks partners by the number of positive \(g_i\), then their sum and smaller contact ID. The interaction option first maximizes \(L_h\), removing the standalone saving before awarding credit. Both keep up to eight positive voters, largest \(g_i\) first. The diagnostic permits every voter. The [earlier uphill test](route_close.md) restricted voters to contacts with a positive forced debit.

Write \(f(A)=C(A\cup\{h\})\). The signed matrix \(R_{ij}=f(\{i,j\})-f(\{i\})-f(\{j\})+f(\varnothing)\) has diagonal \(g_i\). The probe chooses up to three voters successively, maximizing the positive marginal of

\[
Q(A)=\sum_{i\in A}g_i-\sum_{\{i,j\}\subseteq A}R_{ij}.
\]

The first two increments are exact. A third extrapolates. The probe returns a feature vector and contact IDs. **It emits no witness.** All scores below for these choices come from independent archived optional prices. The diagnostic does not establish a lower bound or modify the grammar.

## Historical donors

The [earlier 18 menus](route_frozen.md) include all ten d-series cases, two additional d4 orientations and six Startmat combinations. F is the 59,416 literal, H the graft DAG and B the combined portfolio literal. The [54 earlier checked producer calls](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/controls.tsv) compared ordinary repair, direct expansion by 47 and unrestricted exchange. Within every case all three scores tied. The table gives positive and negative eigenvalue counts, the squared-singular-value participation ratio, and the score of the native greedy selection according to the archived price frontier.

| Input and rule | Partner | Votes | Positive interaction sum | Inertia (+, −) | Participation | Selection | Probe work |
|---|---:|---:|---:|---|---:|---:|---:|
| FHB votes | 3371 | 7 | 1 | 3, 1 | 1.36 | 59,414 | 248,153,618 |
| FHB interaction | 10572 | 6 | 6 | 3, 0 | 3.00 | 59,412 | 251,754,732 |
| FH either | 7898 | 7 | 3 | 2, 1 | 1.13 | 59,414 | 202,370,327 |
| FB either | 0 | 2 | 0 | 2, 0 | 2.00 | 59,414 | 38,129,921 |

On FHB the seven-vote partner added value for just one voter. Its leading voter, 10572, saved two points. All six remaining marginal forecasts then vanished. With 10572 as partner, the matrix had three independent blocks and the probe picked 3371, 8117 and 12271. The [previous closure run](route_close.md) checked a named tree with exactly these four contacts. Reversing H and B reproduced both spectra and slates. On FB, the two selected contacts 277 and 279 already achieve 59,414 without partner 0. Rank two alone does not establish that the partner matters.

The 12 d-series menus and two stronger Startmat combinations had no positive vote. These cases agree with the historical degree-two census. For the five-input pool the archived independent support frontier is unavailable, so only the earlier census checks the absence of a vote. On FH the two-voter panel chose two redundant rows and lost a point. Going from eight to twelve voters on FH and FHB changed neither slate because only seven positive voters existed. An intentional 100-million cap on FHB [stopped early](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/capped.tsv), with empty matrix and no usable rank features.

## A bounded alternative to greedy selection

For eight voters, exhaustive maximization of \(Q\) needs just \(1+8+28+56=93\) subsets. We broke ties by fewer voters and then sorted IDs. This uses the same matrix. On FHB with the default partner it nominated 4256, 4261 and 10519 and recovered 59,413, the best available within that panel. This proposal was evaluated offline.

We then used all [312 previous finite menus](route_oracle.md), covering 198,050 enumerated trees. The table sums optional scores including the reference edge. Empty proposals receive the unmarked price. The panel oracle uses exact prices for every allowed subset, so its score uses information unavailable to the pilot.

| Partner rule | First three by gain | Greedy | Maximize Q | Better of both after repricing | Panel oracle |
|---|---:|---:|---:|---:|---:|
| Votes | 103,690 | 103,225 | 103,037 | 103,034 | 102,873 |
| Interaction | 102,495 | 102,228 | 102,183 | 102,174 | 102,139 |

Changing the partner altered 194 choices of hub. The interaction rule beat votes in 184 greedy comparisons, lost eight and tied 120. The entire net gain came from the asymmetric and stress families. Among 273 menus with a partner, the selected voters achieved the same cost without it in 243 vote runs and 58 interaction runs. Both rules found no partner on the 24 designed triple-only controls.

With the interaction partner, maximizing \(Q\) beat greedy 17 times and lost three. Its forecast erred 20 times. One inexpensive safeguard is to keep the best exact pair while proposing one triple and to reprice the greedy triple as well when the two slates differ. The two-slate column assumes those extra exact prices are available. No additional chart costs were measured. Even the panel oracle remained far above the unrestricted score sum of 98,434.

## What the spectral features predict

All 312 [archived exchanges](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/native/calls.tsv) reached their enumerated grammar minimum. Exchange beat wide repair on score 221 times and was cheaper in all 91 score ties. The latter wide control allowed 65,536 neighbors. Even running the vote probe alone on every menu consumed 110.11 million units against 98.16 million for exchange and 213.73 million for wide repair. Using a probe before every exchange would be expensive.

A [static simulation](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/static_choice.tsv) applied the untrained routing comparison with ample budget to the original menus. It abstains on zero degree-two gain and otherwise picks wide when rank is at least two or the unrestricted derivation count exceeds the wide count by more than two bits. The remaining cases use exchange. It abstained 39 times, missing 356 points available through exchange on 28 of those menus. Of these, 352 points came from the 24 deliberately hidden controls. These are one-step menu comparisons. Subsequent grammar search and admission can change outcomes.

For a separate [workload test](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/evaluation.tsv), fixed ridge regressions predict \(\log_2(W_{wide}/W_{exchange})\) and wide minus exchange score. The first 20 probe features summarize grammar, replies and structural counts. We appended ten direct response features and then six spectral fields covering exact rank, inertia, participation, stable rank and leading energy fraction. Each fold standardized training columns only, discarded training constants, and used a free intercept with slope penalty 0.25 times training size. No family ID entered the feature vectors. Entries below are mean absolute errors and counts of wrong cheaper-arm decisions on the 312 predictions leaving one whole family out at a time.

| Partner | Features | Log work ratio | Score difference | Work sign errors |
|---|---|---:|---:|---:|
| Either | Grammar and structure | 1.337 | 6.440 | 24 |
| Votes | Add direct responses | 1.049 | 6.629 | 25 |
| Votes | Also add spectrum | 0.802 | 6.208 | 37 |
| Interaction | Add direct responses | 1.421 | 7.022 | 25 |
| Interaction | Also add spectrum | 1.141 | 6.504 | 37 |

A second split used the numeric case suffix modulo five, mixing families. The vote model's log-work error fell from 0.266 to 0.249 with spectral fields, but its cheaper-arm mistakes rose from zero to nine. Interaction gave 0.265 to 0.253 and zero to ten mistakes. Better magnitude estimates therefore provide weak justification for routing by predicted sign. This analysis is exploratory. The same constructed families motivated the features and the comparisons.

## Live d4 and exact work reuse

Five [joint runs](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/live.tsv) started from the same commit, used one search job and independently replayed to **[9,370, 14,240]** with the same literal and UA cost zero. Each had five billion producer work units, 50 million for a probe when enabled and 500 million for the proof attempt. Each charged 21,313,079 for the named request and 2,090,575 for its conditional price. The rank probe found no productive partner.

| Route | Charged producer work |
|---|---:|
| Heuristic rank, chose abstain | 28,316,815 |
| Probed fixed abstain | 28,316,815 |
| Probed fixed wide | 28,612,481 |
| Probed fixed exchange | 44,815,021 |
| Unprobed fixed wide | 28,466,198 |

The 4,900,145-unit probe included a 4,753,862-unit prefix that wide expansion reused. The remaining wide call cost 295,666. This reconciles exactly with the unprobed wide call at 5,049,528. The probe added 146,283 units when followed by wide, and saved 149,383 when it abstained. The verified proof receipts alone supply the interval.

## Reproduction

The grader checks commitments to the inputs, prior price tables, commands and binary. It rebuilds each small menu from the complete enumeration and uses the earlier independent frontiers on 17 historical menus. It checks hub selection, each matrix entry, greedy choices, rank by integer elimination, inertia and energy statistics by an independent symmetric eigensolve and integer traces. It also checks the derivation count bit lengths against each small enumeration. The five live runs use the joint proof replayer in separate processes.

Use the sibling results checkout, Python 3 with NumPy, Linux `taskset` and GNU `timeout`. The [standalone](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/historical/PLAN.json), [small](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/small/PLAN.json) and [live](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/frozen/live/PLAN.json) plans pin absolute paths. For a different checkout path make fresh captures. The original live wrapper initially stopped on the normal bounded exit code 3. It retained the first result and continued the same plan with replay. The driver accepts bounded results directly.

```sh
Q=../ogi-phylo-results/atg-rank.Q7xS7tXe
D=docs/atg/rank_frozen.py
export OPENBLAS_NUM_THREADS=1
taskset -c 8 python3 -B "$D" grade "$Q/frozen"
OUT=$(mktemp -d)/frozen
for stage in historical small live
do
  taskset -c 8 python3 -B "$D" "$stage" "$OUT" --binary "$Q/primary/install/bin/larch3" --cpu 8
done
taskset -c 8 python3 -B "$D" grade "$OUT"
```
