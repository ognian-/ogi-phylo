# T17 · keep a search alive or keep its splits?

22 December 2026 · [Campaign](A17-B17.md) · [A16 donor study](T16-geometry.md) · [Replay](../tests/topology_family/t17_retention.sh)

**On these panels preserving structural alternatives is easier to justify than forecasting which searches to stop.** A compact archive drawn from paid pair and triple optima recovered the same future minimum and the same complete family as saving all six old trees on 30 of 30 comparisons. Keeping only one tree gave a much smaller family. Under that budget a complementary tree was more useful than the cheapest previous winner.

## Forecast before observing the future

[Protocol](A17-B17/t17-retention-plan.txt) · [Forecast lock](A17-B17/t17-retention-lock.tsv) · [Feature and decision code](../tests/topology_family/t17_retention.py) · [Grading](../tests/topology_family/t17_outcomes.py) · [Unrounded records](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/retention/)

The first cohort comprises 18 d10 average-linkage acquisitions, seeds 33101–33118, in three groups of six. Use the same single-founder and TBR tools as A16. Keep the 17-step prefix 0 through 16 separate from the complete history. At each step pay for 15 pairs and four rotating triples. A paid chart optimizes the union of named splits with the real reference observation. Within a group it can combine a donor's split with any compatible descendant splits. Each named tree has a unique Fitch response and is counted once. The measurement budget is 969 charts and 485,207 inside joins. Independent recalculation checks every paid price, multiplicity and join count.

At steps 0, 4, 8, 12 and 16, select two, three or four searches to continue. Only those trajectories supply trees at the evaluation step. Intervene once per window. Precomputed trajectories are valid for this counterfactual because acquisition is independent and there is no optimization feedback from the pooled tree. Grade at +4, +12 and terminal. A completed branch holds its last tree. The 540 frozen rankings cover all budgets, groups and twelve arms. The primary comparison, fixed before grading, keeps **three donors for twelve more scans**.

The [24 target panels](A17-B17/t17-retention-owners.tsv) retain all inclusion-minimal winning donor sets. A 64-bit support table gives feasibility under every donor subset. A separate chart for each of the 1,512 nonempty subsets confirms the optimum and counts. A mask uses bits 0 through 5 in ascending seed order inside its group. An intervention reaches the full optimum iff it retains some minimal winning set. Regret compares with the best subset of the same size, while the gap compares with all six. The uniform control averages over every subset.

### What the operators observe

- **Price** uses the cheapest already priced subpanel of the proposed set. **Single** uses the cheapest individual. Gain compares a pair to its better parent. Trailing gain averages that difference over at most four frames.
- **Transport** extrapolates each individual price four steps from the latest observed secant and subtracts the pair's trailing relative saving. The third-order correction adds the latest excess triple saving over its best constituent pair. It is zero where no such triple has been paid for.
- **Rights** counts distinct literal splits. Volume uses the largest multiplicity among the best-priced pairs. **Classes** scores changes in whole-tree acceptance. The top-down signature of a state records its incoming parent class and exact sibling state. Across snapshots the same response is related only through a common named subtree, checked recursively. New, lost, split and merged classes each contribute to the score. The paid observations include 22 class splits and 13 mergers.
- **Diffusion** uses a vertex per paid donor set and time. Incidences are named live splits and the identity of the set across the last four frames. Remove universal split columns, average observed gains within incidences and then over each row's incidences. Use two iterations for the low-frequency signal, and subtract the first from the original for contrast. A control shuffles alignment separately within each time and set size. All three average their current pair responses over the candidate. Remaining ties use current price then seed order.

The full [decision table](A17-B17/t17-retention-summary.tsv) includes outcome variation, action changes, coverage and loss. The column `strict` counts improvement over the best individual of the six. `exclusive` is the mean fraction of the full optimum population retained uniquely relative to price. Intersection counts use the same future score and require every named split in the other menu. Reversing the intersection gave identical counts.

| Primary task, 15 decisions | Best at budget three | Full optimum | Regret | Gap to all six | Full optimum in first two |
|---|---:|---:|---:|---:|---:|
| Price | 4 | 4 | 13 | 14 | 9 |
| Single | 5 | 5 | 11 | 12 | 9 |
| Trailing gain | 2 | 2 | 17 | 18 | 3 |
| Transport | 5 | 5 | 12 | 13 | 9 |
| Third-order correction | 4 | 4 | 12 | 13 | 7 |
| Volume | 6 | 5 | 15 | 16 | 7 |
| Classes | 5 | 5 | 15 | 16 | 10 |
| Diffusion | 3 | 3 | 27 | 28 | 3 |
| Shuffled diffusion | 3 | 3 | 26 | 27 | 5 |
| Uniform expectation | 5.2 | 4.9 | 15.65 | 16.65 | 7.45 |

Transport's one-point regret reduction comes entirely from group 3. The cheapest individual does better on total regret. The original diffusion spends budget on high relative savings that need not yield the best absolute score. It trails its own shuffle here. On the [13 informative rankings](A17-B17/t17-retention-ranks.tsv), classes recover nine full winners in the first two versus eight for price. These small differences do not establish transferable scheduling gains.

The [turnover audit](A17-B17/t17-retention-turnover.tsv) asks for one fixed set that would have kept the optimum available at **every** measured target. It costs five donors in group 1 and four in each other group. Even when a size-three set can win at a particular horizon, the identity of the required founders changes. Intersections across time are the relevant objects for irreversible pruning.

## A separate test of memory

[Second protocol](A17-B17/t17-memory-plan.txt) · [Archive lock](A17-B17/t17-memory-lock.tsv) · [Storage policy](../tests/topology_family/t17_memory.py) · [Independent replay](../tests/topology_family/t17_memory_outcomes.py) · [Results](A17-B17/t17-memory.tsv)

After observing the low retained volume on the first cohort, freeze an additional experiment on seeds 33201–33218. The primary selector is price. Transport is secondary. Three searches continue for twelve scans. At purchase time save up to **296 productions**, one complete binary tree. Every archive is a parent or an actual minimizer in a paid pair or triple. No future donor tree participates in the choice. At evaluation, union the saved splits with the three current trees and reprice. A memory arm can therefore outperform the six contemporaneous parents. No such overtake occurred here.

For the **contact** policy, among tied derivations in each paid chart maximize the number of novel productions whose parent is already a span of the three active trees. Break ties by the total number of novel productions. This additive objective admits an exact traceback. Select the most complementary witness over all paid charts, then prefer lower price. The cheapest-winner control uses the same charts with a fixed tie order. The two large controls save all paid live splits or all six literal trees. Their storage budgets differ from one-tree methods.

| Price-selected searches, 15 decisions | Reached full price | Improved over no memory | Same-price family expanded | Median count factor on price ties | Total future joins |
|---|---:|---:|---:|---:|---:|
| No memory | 9 | 0 | 0 | 1 | 9,206 |
| Cheapest stopped donor | 9 | 0 | 15 | 316.05 | 11,654 |
| Most distinct stopped donor | 9 | 0 | 15 | 377.57 | 11,755 |
| Cheapest paid witness | 9 | 0 | 4 | 1 | 10,285 |
| Class changes | 9 | 0 | 11 | 7.11 | 10,779 |
| Diffusion | 10 | 1 | 9 | 3.45 | 10,491 |
| Contact witness | 10 | 1 | 14 | **1,754.00** | 12,008 |
| All paid live splits | 10 | 2 | 13 | 93,333.33 | 16,876 |
| All six old trees | 10 | 2 | 13 | 93,333.33 | 17,501 |

The contact and diffusion arms save the **same single point** in group 2 at step 4, reaching 638 from 639. The larger banks also improve 642 to 641 in group 1 at step 0, short of the current population's 640. With transport, no archive already reaches 12/15 full prices, and one complementary witness expands all 15 families by a median factor of 1,728. Tied count growth is relative to the retained family. The contact arm's mean coverage of the future six-parent winners is still just 0.034% for price and 0.037% for transport.

### An exact retrospective storage requirement

Let $A$ be the future active split menu, $B$ the complete saved old menu and $L$ the live splits in the optimum chart on $A\cup B$. The smallest subset of $B$ preserving every such winner in a named-split grammar is **$L\setminus A$**. Every live split is used by some winner. Omitting it loses that tree. Conversely, these rights restore every winning derivation. This statement concerns preservation of the full family. One optimum may need much less.

The [oracle](../tests/topology_family/t17_floor.py) solved every restricted chart and checked this equivalence for all 300 choices. Across the 15 price decisions, only 1,525 of 4,951 old split occurrences absent from the future menu are necessary. The cheapest paid witness recovers 74, the most distinct stopped donor 634 and the contact witness 846. All paid live splits recover every necessary occurrence in both selection arms, saving 431 stored occurrences per 15 decisions versus the full historical bank. This is measured agreement on 30 related cases. A previously losing split can become valuable in another context. The [coverage table](A17-B17/t17-archive-cover.tsv) and [per-window requirements](A17-B17/t17-floor.tsv) quantify that risk.

There are only three groups per experiment. Clocks overlap and terminal labels recur. Among 502 and 523 consecutive TBR observations respectively, each cohort had 18 score ties, all unchanged stopping trees. The test captures competing branches, changes in equivalence and multiplicity, and intervening price ties across menus. It cannot establish the efficacy of steering during long neutral walks on changing topologies. A follow-up should explicitly randomize neutral plateaus, compare matched storage in bytes and charge memory retrieval and pricing separately.
