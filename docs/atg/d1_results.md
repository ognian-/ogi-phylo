# D1. A direct control for contact discovery

[First run](../../../ogi-phylo-results/atg-d1.tuyBgAhJ/README.md) · [Four-contact follow-up](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/quartets/README.md) · [Named exchange language](paired-clades.md) · [G2 physical queries](native-condition.md) · [Research plan](spectral-discovery.md)

**Startmat contains 68 improving triples whose singletons and pairs are all flat.** Twelve partial-site optimum traces missed at least one member of every such triple. A simple rule using the *other* pair prices recovered eight in twenty proposals, including the historical triple. We found this rule after seeing the results. It needs a prospective test. For a single optimum on these donors, direct unrestricted exchange was cheaper and already attained 59,412.

## What was measured

Use the fixed reference and named observations of [F, H and B](paired-clades.md). A contact opens one missing adjacency between two rooted named partitions at a particular child slot. The child covers exactly the requested names. Equal partitions pool their legal children, ignoring stored assignments. The resulting 36,686 partitions come from 36,928 distinct internal node identities. The [catalog](../../../ogi-phylo-results/atg-d1.tuyBgAhJ/pilot/catalog.json) records all 18,377 missing contacts and both lists of aliases, giving 18,417 potential physical endpoint pairs. These are possible reconstructions. Historical co-occurrence of complete selections inside an input DAG is unknown.

Let $C(S)$ be the minimum Fitch score after enabling contacts $S$ in the partition grammar. All other missing adjacencies stay closed. Use is optional, so $G(S)=C(\emptyset)-C(S)$ is nonnegative. The empty menu scores 59,416. A strict support beats every proper submenu. A mixed effect sums $(-1)^{|S|-|A|}G(A)$ over subsets $A$ of $S$. A strict support can have zero mixed effect, and a positive mixed effect can occur with a profitable proper subset.

| Enabled contacts | Menus | Strict supports | Strict and every proper subset flat | Mixed +1 | Mixed −1 |
|---|---:|---:|---:|---:|---:|
| One | 18,377 | 7 | 7 | 7 | 0 |
| Two | 168,847,876 | 15 | 0 | 6 | 12 |
| Three | 1,034,193,240,500 | 93 | 68 | 96 | 3 |

All other mixed effects through three were zero. Among the 93 strict triples, 68 gain one, nine gain two, and 16 gain three. All equal-cost traces, frequencies, prices for mandatory use, and the feasibility of using particular contacts simultaneously would require more information. In particular a flat enabled pair can contain incompatible contacts.

### Exact computation without enumerating a trillion menus

The [frontier](d1_frontier.py) keeps each sparse Fitch response, aggregate cost and sorted set of used contacts. Join sibling choices on a single common derivation. Disjoint child covers ensure no contact can appear twice. Drop sets larger than the requested budget. If one response $u$ uses a subset of the rights used by $v$, it can replace $v$ whenever

$$
c_u + \sum_{i:M_{vi}\not\subseteq M_{ui}}w_i \le c_v .
$$

At any parent state the replacement can cost at most one extra change at precisely those patterns. $w_i$ retains original multiplicity. For large sibling products the DP also projects out sites with a strictly winning parent state for every combination. Charge the corresponding child transitions before comparing the projected replies, then join surviving original replies. Summing the least possible vote margin against each competing state over the sibling slots proves this strict plurality. The reference transition is charged once at the root.

The first run retained 116 root entries on just 30 active contacts, including the empty support. The minimum over retained subsets gives the exact value of **every enabled set through size three**. For a set containing inactive contacts the value depends only on the active subset and its mixed effect vanishes. The [grader](d1_grade.py) counts such sets by binomial multiplicity. The three-contact run took 60,021 joins, peak 3,033 retained replies and 64.0 solver CPU seconds after setup. The separate two-contact run produced the same 23 entries through two in 47,657 joins and 18.5 solver CPU seconds. The [original four-contact attempt](../../../ogi-phylo-results/atg-d1.tuyBgAhJ/limit-4.log) stopped at a projected sibling product of 1,308,608 above the one-million limit.

[Small exhaustive tests](d1_tests.py) check every enabled subset of four marks on 33 rooted examples against four-state Sankoff with fixed UA, including aliases, mutually exclusive contacts, repeated patterns, empty purchases and rollback. Another 12,288 comparisons check projected versus unpruned replies for all exterior assignments and enabled subsets on the generated pools.

### Historical holdout and independent verification

[Trace selection](d1_contacts.py) reads pinned donor files. [Nomination](d1_nominate.py) receives the catalog and twelve partial traces. The winning file, historical contact IDs and subset gains first enter in grading. The historical benchmark was known during development. These are retrospective controls.

The historical bits 1, 2, 4 and 8 map to catalog IDs 17878, 11615, 10572 and 8117. Direct deletion and reoptimization reproduced every subset. With 4 present the gain is the number of opened contacts. Without 4 only mask 11 gains one. Independent native assignment and validation, followed by rereading all 33,039 named sequences, the reference and the selected partitions, confirmed both witnesses.

| Enabled set | Used contacts in returned tree | TOTAL | Actual UA |
|---|---|---:|---:|
| [Mask 11](../../../ogi-phylo-results/atg-d1.tuyBgAhJ/verification/triple/RESULT.json) | 8117, 11615, 17878 | 59,415 | 1 |
| [All contacts](../../../ogi-phylo-results/atg-d1.tuyBgAhJ/verification/expanded/RESULT.json) | 3371, 8280, 10572, 12271 | 59,412 | 1 |

The unrestricted chart used 45,994 joins in 14.4 solver CPU seconds. This implementation breaks equal score ties by fewer marks. The earlier score-only [control](paired-clades.md) used 38,857 products. A restricted grammar minimum makes no claim about the global minimum over all topologies.

## What nomination missed

Split original positions by a fixed hash into four folds. Buy each cyclic window of one, two or three folds and solve the resulting expanded chart. The twelve windows overlap and collectively touch all positions. No full candidate score enters a pilot. Keep one minimizing trace per window. They cost 505,026 joins and 39.4 solver CPU seconds combined. Only 170 distinct contacts occur among 287 uses. A zero in this incidence matrix means absence on that chosen trace. A contact never seen remains unpriced as a full-score intervention.

Compare contact frequency, alias count, degree, seeded random and rank-two reconstruction of pair versus single contact incidence across these traces. Try single-contact prefixes through 64 from the full catalog. Also quote 16, 128 and 1,024 distinct triples among the 170 seen contacts using direct counts, frequency, pair sums, random and rank two. The [grade](../../../ogi-phylo-results/atg-d1.tuyBgAhJ/grade.json) separates improving menus from triples whose three rights all matter. At 1,024 quotes rank two had 301 improving menus and only two strict supports. Frequency had 466 and one. No method hit a triple with flat proper subsets. Even the whole 170-contact vocabulary contained two members of 14 such triples, one member of 44 and none of ten. A better spectral ranking within this vocabulary cannot close that gap.

### A stronger direct proposal

The only six positive pair interactions form a star around bit 4. For a center with positive mixed effects, [release it and try three neighbors](d1_pivots.py) whose own pairs are flat. This uses the separate two-contact prices. On this example it proposes 20 triples. Direct deletion checked all 64 menus among the six neighbors. Eight triples win, including mask 11. The best on those six without the center is 59,415. This second chart used 41,638 joins and 10.1 solver CPU seconds in addition to the pair computation.

After grading, grouping contacts by the full set of partner pairs reveals an exact structure. The 68 winning triples are **all** choices of one contact from each of three distinct classes among four classes of sizes 2, 2, 5 and 2. The positive pair star exposes the three size-two classes. It misses the entire size-five class. This equality is specific to the measured flat-subset outcomes. It does not justify collapsing physical rights in the grammar. A future contact producer should try to recover the missing class before seeing triple scores, while charging for the pair oracle and every failed proposal.

## Follow-up through four contacts

The [revised frontier](d1_frontier.py) counts feasible sibling tuples *before* applying the product limit. For each slot form a polynomial with one monomial per surviving reply, its degree equal to the number of used contacts. Multiply the slot polynomials through degree four. Since sibling covers are disjoint, the degree counts the distinct contacts in that tuple. Pay each slot's minimum degree up front and traverse the remaining choices with a stack, skipping entire branches once the allowance is exhausted. The 1,308,608 raw tuples at the previous stop reduced to **15,859 joins** with degree counts 1, 29, 363, 2,640 and 12,826. The same per-node and total join limits apply. The small tests check 815 products against full iteration and a 1,200-slot case with budget one.

The [four-contact run](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/quartets/frontier-4.json) finished in 92,837 joins and 95.9 solver CPU seconds. It returned 455 root entries on 41 active contacts, covering all 4,750,566,650,236,750 enabled sets of size four in this named partition grammar. It reproduced every earlier entry through three. Among 339 strict four-contact supports, gains of one, two, three and four occurred 216, 79, 36 and eight times respectively. All 216 one-unit wins have flat proper subsets. Fourth mixed effects were positive one in 255 cases, negative one in 768, negative two in 40 and zero otherwise.

**Exactly eight four-contact menus attain 59,412.** Each consists of the common center 10572 and one of the eight successful neighbor triples identified above. The [independent deletion chart](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/quartets/center-replay.json) checked all 128 menus on these seven contacts in 45,679 joins. The [audit](d1_quartets.py) compares every one of those values through four against the new frontier and checks all 16 historical subsets. The 170-contact pilot vocabulary contains only two members of four optimum menus and three members of the other four. A pair oracle followed by direct neighbor exploration therefore gives a stronger retrospective control here. Its computation still costs more than unrestricted exchange for a single minimum. This follow-up adds coverage of the attainable menus, with the same best score and no universal lower-bound claim.

## Frozen local price selection

The [fixed-menu control](d1_frozen.py) reproduced 152,773 historical prices over 74 scopes and 2,377 body entries. Rankings use only the 21,214 paid cells. The remaining 131,559 cells grade selection. There were 1,412 body entries beyond the first in their equal paid-price class. In 244 classes full costs differ, so discarding ties is unsafe. The exact simultaneous zero-sum single-role adjustment on the graded matrix reached the finite menu minimum in every scope.

Expected numbers of the 13 strict menus with at least one qualifying alternative use uniform cutoff ties and exclude the incumbent. Lift scores contract each option with the unfolding, using unordered distinct pairs and all singleton indices. Rank two projects the singleton axis before this contraction. Signed costs retain original multiplicity. Lift and support use each archived local row once.

| Ranking | First | First three | First eight |
|---|---:|---:|---:|
| Uniform | 2.21 | 4.99 | 8.68 |
| Signed paid cost | 5.53 | 10.82 | 12.97 |
| Zero-excess count | 5.45 | 9.83 | 11.22 |
| Raw or rank-two lift at zero | 5.43 | 8.31 | 10.18 |
| Raw or rank-two lift at 1/2 | 6.36 | 10.93 | 12.00 |

The raw and truncated lifts tied on these aggregate hit counts. The small top-one difference does not establish a general advantage or an equal-runtime comparison. All 13 informative scopes belong to the two early snapshots.

For late d4 sites 1764, 287, 1762 and 2129 the sequence is 325 independent, 330 with the **historical** pairing, 331 with the strongest single role, 332 compatible and 333 exact. The three disjoint pair sums are 175 + 155, 173 + 152 and 167 + 164. The best disjoint pairing already reaches **331**. Use that stronger control. See also the [native agreement on 168 records and eleven panels](native-condition.md).
