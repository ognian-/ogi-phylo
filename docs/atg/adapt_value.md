# What can a pilot call tell us about the next trial?

**Three adaptive calls suffice to match the menu minimum for every one of the 4,800 forecast scenarios on the 96 new founders.** Under the assumed donor law, the exact policy expects to use 127.95 calls in total. The best precommitted portfolios use 177 calls and still miss 0.983 expected points. A fast test with bit masks settles the exact three-call policy on 83 of 96 founders before dynamic programming.

**On the actual arrivals, terminal-only feedback achieved all 96 best scores in 125 calls at cap two.** Full trajectories used one fewer call but lost seven points on an unexpected response. The [fresh policy file](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/policies.json) and [input digests](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/freeze.json) were frozen before reading the outcomes for this study. We evaluated the decisions retrospectively against the complete slates collected for the separate scheduling experiment. The comparison holds the maximum number of calls fixed. CPU, forecast cost, proof availability and external replay can all vary.

## Sequential decision with a shared donor

For each founder, there are twelve actions and fifty possible arrivals. Each arrival has positive integer mass, with total 120. On the fresh inputs the [prefix preview](adapt_spectrum_menu.py) and [dispatch forecast](adapt_policy.py) agreed on every score and weight. A call to action $a$ reveals a deterministic score sequence $Y_a$ including arrival and all four subsequent jobs. Let $C_a$ be the final score. Choose actions to minimize the expected **minimum** score among purchased calls, then expected calls. Break ties in immediate price order, preferring hold and then the published action order on price ties.

The [exact solver](adapt_value.py) stores a posterior as a mask $S$ of possible donors. Let $W(S)$ be their summed mass. With incumbent $u$ and $k$ calls remaining, stopping costs $(uW(S),0)$. For every possible next action $a$, form children $S_y$ by intersecting $S$ with its observation classes. With $y_{-1}$ the terminal score in $y$, minimize the ordered pair

$$
V(S,u,k)=\min_{\rm lex}\left\{(uW(S),0),\quad
\min_{a,\rm lex}\left[(0,W(S))+
\sum_{y:S_y\ne\emptyset}V(S_y,\min(u,y_{-1}),k-1)\right]\right\}.
$$

Zero calls left forces stopping. The initial incumbent exceeds every score. Each child inherits the original integer masses, so normalization waits until the root. Repeating an action reveals a known sequence and cannot improve the incumbent. Hence the state omits the set of previous actions. Merge donor rows that agree on all trajectories and keep the first action among identical trajectory columns. This equivalence applies only to the score experiment. Replayed proofs remain specific to each branch.

The [decision lock](adapt_value_lock.py) also evaluates four controls. Static marginal selection repeatedly chooses the largest reduction in expected regret against the current portfolio. Static exact selection checks all subsets up to the cap. Posterior greedy updates the scenario mask but optimizes just the next call. The terminal-only Bellman policy uses the same objective with only each completed call's final predicted score revealed.

## A sufficient test for every larger call cap

For each donor $r$, assemble a bit mask $M_r$ of actions attaining that donor's best forecast. For a first action $a$, group donors by the feedback they would reveal. In each group $G$ compute

$$
I_{a,G}=\bigcap_{r\in G:\ a\notin M_r} M_r.
$$

1. If every donor in the group already attained its optimum, stop.
2. Otherwise every policy matching all donor optima must buy a second call throughout the group. One common action suffices exactly when the intersection is nonempty.
3. For each possible first action, sum the mass of its groups requiring another call and add 120. The minimum over first actions lower-bounds the call numerator of **any** policy reaching every optimum, even with unlimited depth.

At cap two, take the feasible first action with smallest required mass, or run the DP if none exists. For larger caps, if that first action also attains the unrestricted lower bound, its two-call tree is already optimal. A first action with an empty required intersection would have to spend a third call with positive probability to attain every optimum. This preserves the tie rule. The [screened solver](adapt_value_cover.py) uses a pass over the donor-by-action table with action masks after menu construction. It returns the same full policy tree as the DP, including all feedback labels.

| Cohort | Two-call test succeeded | Also attained unrestricted bound | DP states remaining at cap 2 | DP states remaining at cap 3 |
|---|---:|---:|---:|---:|
| [Earlier 120](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/history/cover.tsv) | 113 | 107 | 436 / 4,994 | 1,368 / 8,346 |
| [Fresh 96](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/cover.tsv) | 87 | 83 | 647 / 4,474 | 1,660 / 7,584 |

On the [fresh timing panel](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/timing.tsv), median CPU time across five runs for all 96 two-call policies fell from 102.5 to 36.4 ms. At cap three it fell from 118.1 to 45.8 ms. The [timer](adapt_value_time.py) alternated the order and checked equality of the returned trees on every pass. It measured selection only, using already constructed posterior menus. Total end-to-end savings need a separate comparison.

## Forecast versus measured scores

Each gap sums points above the minimum of all twelve actions under the same arrival. Model gaps integrate the fifty rows by probability. Realized gaps use a single native arrival per founder, with [independent replay of the scheduling evidence](adapt_grade.py). The [value analysis](adapt_value_grade.py) pairs outcomes by founder and reports descriptive 95% intervals from 5,000 resamples of whole founders using seed 761079.

[Earlier observations](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/history/oracle/totals.tsv) · [Earlier pairs](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/history/oracle/paired.tsv)

| Rule | Earlier expected gap, two calls | Earlier realized gap / calls | Fresh expected gap, two calls | Fresh expected calls |
|---|---:|---:|---:|---:|
| Static marginal | 5.825 | 5 / 191 | 4.517 | 148 |
| Static exact | 5.600 | 5 / 191 | 4.442 | 148 |
| Posterior greedy | 1.983 | 0 / 167 | 1.525 | 130.783 |
| Terminal Bellman | 1.367 | 0 / 159 | 0.617 | 127.633 |
| Trajectory Bellman | 0.992 | 0 / 157 | 0.617 | 126.542 |

On the earlier panel, both posterior greedy and the two Bellman policies attained the full score of 39,900 under both caps. Retaining fewer branches has consequences for certification. At two calls, the trajectory policy failed to recover the strongest available lower bound on 14 founders compared with 12 under fixed selection.

At cap two the trajectory policy improves expected score over static exact selection on 25 fresh founders. Relative to terminal feedback it improves expected score on none, while saving 1.092 expected calls. On the earlier cohort the richer feedback improves expected score on three founders. At cap three both forms of Bellman feedback and posterior greedy reach every fresh model minimum. Posterior greedy expects 136.333 calls, terminal Bellman 128.917 and trajectory Bellman 127.950.

On fresh founder 037, the best fixed pair is `1-packed` and `2-graft`, with expected score 386.108. Starting with `2-graft` gives sixteen distinct forecast trajectories. Depending on the result, stop or choose among `0-split`, `1-split`, `1-packed` and `cross`. This policy attains 385.250 in expectation after 1.45 calls. Two first-call trajectories end at 409. One already suffices and the other requests `1-split`. Terminal-only feedback requests `1-split` in both.

### Native outcomes on the 96 fresh founders

| Rule | Cap 2 score | Cap 2 calls | Cap 3 score | Cap 3 calls |
|---|---:|---:|---:|---:|
| Static marginal | 31,651 | 148 | 31,641 | 177 |
| Static exact | 31,651 | 148 | 31,641 | 177 |
| Posterior greedy | 31,641 | 132 | 31,641 | 136 |
| Terminal Bellman | 31,641 | 125 | 31,641 | 127 |
| Trajectory Bellman | 31,648 | 124 | 31,648 | 126 |

The [full menu minimum](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/oracle/totals.tsv) summed to 31,641. At cap two, paired savings of trajectory versus static exact were three points [−21, +30] and 24 calls [16, 32]. [Two founders](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/oracle/cases.tsv) account for every score difference. On 071 the fixed pair of `1-graft` and hold reached 398. Buying `0-graft` after `1-graft` reached 388. On 031, `hold` followed the unfitted sequence 344, 284, 271, 266, 266. The trajectory policy stopped on that unsupported observation. Terminal Bellman also saw unexpected feedback on 031 but had already bought `2-packed` at 259.

At cap three [trajectory versus fixed](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/oracle/paired.tsv) saved 51 calls [37, 65]. It lost seven points on the same unexpected response and missed a menu-best floor on 12 founders against ten under fixed selection. With a well specified forecast extra information can never worsen the optimal expected value. This comparison illustrates how the policy chosen under that assumption can lose when the forecast misses an event.

## When a dominated action is the best probe

In this [executable counterexample](adapt_value_test.py), four donors are equally likely. A safe action scores 20 at both checkpoints. A probe scores 50, 51, 52 or 53 according to the donor, then always scores 30. Each of four specialists scores zero on its own donor and 40 elsewhere at both checkpoints.

With two calls the best static portfolio pairs the safe action with one specialist for expected score 15. Posterior greedy and terminal-only optimization also attain 15. Full feedback chooses the probe first, then the correct specialist, for expected score zero. The safe action strictly dominates the probe at both checkpoints for every donor. Discarding the probe by score alone destroys the useful observation. A safe reduction for this objective can discard an action if another both dominates it pointwise and reveals at least the same partition of donors.

**A corresponding failure occurs on an archived menu.** On [earlier founder 033](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/history/counterexample.tsv), `1-split` ties or beats `1-graft` on all fifty terminal forecasts, strictly improving with mass 6/120. The exact two-call policy still starts with `1-graft`, then always reaches the donor-specific minimum. Two particular donor classes explain why.

| Donor mass | Feedback from 1-split | Feedback from 1-graft | Best next action after 1-graft |
|---|---|---|---|
| 6/120 | 458, 405, 373, 361, 361 | 456, 396, 376, 361, 361 | 0-graft reaches 357 |
| 2/120 | 458, 405, 373, 361, 361 | 458, 405, 373, 361, 361 | Hold or 2-graft reaches 349 |

The four final scores in those two feedback columns are identical. Only the trajectories from `1-graft` distinguish these donors. [Pruning by terminal scores](adapt_value_prune.py) forces a different first action and raises expected regret by 0.2. Removing just `1-graft` has the same effect. Requiring partition refinement preserves both score and expected calls. To see the guarantee, simulate each discarded action from its replacement's feedback, keeping the replacement's better score. If the replacement would later be requested, its observation is already available. Requiring a strict improvement somewhere makes the substitution order acyclic.

Across the [earlier](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/history/dominance.tsv) and [fresh](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/dominance.tsv) menus this rule retained 417 of 501 and 350 of 405 distinct trajectory columns, respectively. It preserved both components of the optimal value in every cap-two and cap-three comparison. Score-only pruning retained 276 and 220. In addition to the earlier score loss it required extra expected calls on two fresh founders at both caps. This check is separate from the timing measurements above.

## Producer and donor transfer

In the two-job producer run compare the model's jobs 0, 2 and 4 to observed rounds 0, 1 and 2. Choose using that horizon and grade the actual round-four score. This extrapolates beyond the model. The [first 32 earlier founders](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/history/producer/totals.tsv) lost 13 points with 40 calls under two-call trajectory selection, against 16 with 48 calls under fixed selection. On the [first 48 fresh founders](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/fresh/producer/totals.tsv), the result reversed. The trajectory policy lost 18 points in 59 calls, against eight in 68 calls for the fixed policy.

One failure accounts for nine of these ten extra lost points. On fresh founder 031, `hold` revealed 344, 271 and 266. No donor row matched, so the locked policy stopped. The final score was 263. The fixed pair included `2-packed`, which reached 254. An observation outside forecast support needs an explicit fallback. In addition, an exact prefix match cannot guarantee that jobs beyond the horizon preserve the winner.

In an exploratory [fallback replay](adapt_value_guard.py) after seeing this miss, keep every donor matching the **longest common prefix** of the purchased trajectories. Rank unused actions by their expected positive savings relative to the observed incumbent. At cap two this recovered all nine points in one extra call. On the [pure version of the same founder](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/guard_pure.tsv) it likewise selected `2-packed` and recovered the seven points. In the [earlier three-flip transfer](../../../ogi-phylo-results/atg-adapt.WyorJsxv/value/guard.tsv), two first calls had unseen feedback. Matching the longest prefix bought two extra calls and recovered all four missed points on that panel. Dropping every observation and clipping the same expected savings to the incumbent recovered nine on the mixed producer and zero on the three-flip panel. Three affected founders provide a hypothesis for future validation.

## Reproduction

Run from the checkout with NumPy and the sibling archives. Check mode preserves the measured CPU readings and recomputes policy equality.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-adapt.WyorJsxv
for cohort in history fresh
do
  python3 -B docs/atg/adapt_value_lock.py "$Q" "$cohort" --check
  python3 -B docs/atg/adapt_value_cover.py "$Q" "$cohort" --check
  python3 -B docs/atg/adapt_value_prune.py "$Q" "$cohort" --check
  python3 -B docs/atg/adapt_value_time.py "$Q" "$cohort" --check
  for panel in oracle producer
  do
    python3 -B docs/atg/adapt_value_grade.py "$Q" "$cohort" "$panel" --check
  done
done
python3 -B docs/atg/adapt_value_guard.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'adapt_value_test.py'
~~~
