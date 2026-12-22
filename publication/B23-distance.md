# B23 · The third rooted NNI on d10

[Full B22 grammar](B22-enrichment.md) · [Two-move method](B22-distance.md) · [Contraction DP](../tests/topology_family/b23_distance_rf.cpp) · [Distance test](../tests/topology_family/b23_distance_paths.cpp) · [Uphill test](../tests/topology_family/b23_distance_bridge.cpp) · [Replay](../tests/topology_family/b23_distance.sh)

**No path of at most two rooted nearest-neighbor interchanges improves any of the $7.0741912778\times10^{125}$ trees in B22 full.** All cost 629 on 297 named tips with the reference edge charged. A stronger three-step exclusion covers an explicitly selected language of $1.18192\times10^{98}$ starting trees. A separate physical study measures prefix distances to the **entire** B22 language. The three-step test on the full language and the unrestricted d10 interval of 628–629 remain open.

## Complete two-step check

The input hash matches the B22 full compact grammar. [Refining all named states](A23-B23/d10-distance-expanded.tsv) by the full Fitch response and price preserves the exact count. The 325,313 compact states and 6,040,680 accepting products give 1,554,680 raw states and 119,813,705 products. There are 1,398,359 states with varying exterior masks and 9,609,719 variable cells.

Each sweep audits the reconstruction and includes all possible accepting exterior choices. As in [B20](B20-distance.md) and [B22](B22-distance.md), single-site exterior projections relax cross-site consistency for the purpose of exclusion. The chain and balanced checks reopen the actual named products. A negative lower bound would leave an unresolved case. The filter places no ceiling on an intermediate score.

| Two-step audit | Count |
|---|---:|
| [Single orientations](A23-B23/d10-distance-separated.tsv) | 227,661,004,866 |
| Possible recipients of a saving after an exterior edit | 2,177,047 |
| Changed responses at named states | 919 |
| Propagation attempts | 5,326,714 |
| Retained messages including initial changes | 930 |
| Separated partner queries | 2,260,110,335 |
| [Complete separated bounds](A23-B23/d10-distance-bounds.tsv) | 6,425,864 |
| [Adjacent orientations](A23-B23/d10-distance-adjacent.tsv) | 366,577,925,323,936 |
| [Adjacent windows needing all-site bounds](A23-B23/d10-distance-shapes.tsv) | 69,660,190 |
| Negative final bounds | 0 |

Repeating one edge returns to the start or reduces to a single move. All distinct-edge cases are covered by these two checks. The [marked tally](A23-B23/d10-distance-coverage.tsv) gives $4.17377\times10^{128}$ single, $2.11919\times10^{129}$ adjacent and $1.21649\times10^{131}$ separated choices. It counts starting trees separately and identifies the commuting orders of separated edits. Several choices can lead to the same endpoint.

## Contract three edges, refine freely

Use half the rooted Robinson–Foulds distance on binary trees with identical tip labels. This counts proper clades present in the starting tree and missing in the endpoint. One rooted NNI changes exactly one such clade. Every endpoint of at most three NNIs therefore lies in the ball of radius three under this convention. Removing the old unmatched clades leaves the common hierarchy. Refining its multifurcations yields the endpoint. The converse to the NNI inclusion can fail.

The [bounded language experiment](A23-B23/d10-distance-rf.tsv) selects at most $c$ productions at each compact state. Recompute the inside counts bottom up and take the largest products of the two already restricted child counts, breaking ties by the pair of child IDs. Keep all roots. Since productions are disjoint, child choices are independent and every parent sum is monotone in both child counts, this simultaneously maximizes every inside count subject to that cap. Only reachable states enter the search. Counts from different caps overlap and need not be nested.

| Per-state cap | Reachable states | Products | Starting trees | Minimum in the RF ball |
|---|---:|---:|---:|---:|
| 2 | 1,736 | 2,594 | $1.18491\times10^{50}$ | 629 |
| 3 | 11,316 | 31,125 | $1.32453\times10^{77}$ | 629 |
| 4 | 43,712 | 167,553 | $9.85026\times10^{89}$ | 629 |
| 5 | 90,968 | 438,943 | $1.18192\times10^{98}$ | 629 |

The DP stores a list of branches awaiting a common binary refinement. At a fixed named state each entry contains the multiset of complete mask vectors, the sum of already charged costs and a contraction budget. Pick one permitted old production, then combine one entry from each child at the sum of their budgets. Either commit the branches to one subtree or contract the edge above this state for one additional unit. There are at most five branches when the budget is three. To commit, try all pairs as possible cherries and recurse on the resulting list. Every binary refinement has a cherry. Duplicate derivations are harmless when minimizing.

The structural choice is shared by all sites. A list always comes from one legal pair of entries in one old product. Sorting its responses is valid because resolution order is free within that contracted component. Equal lists at the same state and budget need only the cheapest cost. This is a minimum calculation. It does not count the distinct changed trees.

The following reductions retain the minimum.

* **Private tip bases.** The original calls are unambiguous. For each column replace a base occurring once by the mask of nonprivate bases and add a fixed cost of one per such occurrence, 149 in total. In an optimal labeling, any component occupied by a private base can merge into a neighboring component after relaxing its only terminal. Repeating this leaves only nonprivate bases and saves at least one per private base. Conversely restoring each original terminal costs at most one. Every column has a nonprivate base.
* **Comparable branches.** If one visible branch's mask is contained in another's at every site, temporarily remove the second, retaining both interior charges. Deleting a branch cannot increase the residual cost. One can always reattach it as sister to the first at zero additional cost, with exactly the first response. If one branch remains, no further contraction is needed to expose this list.
* **Dominated committed responses.** Compare an edited subtree to any unchanged one at the same named state. Its largest possible saving on the outgoing edge is bounded by the number of sites where its mask adds a base. If the internal price increase is at least this large, substituting the unchanged realization works in any exterior at no greater cost. An uncommitted list is handled separately before this test.
* **Exhausted budget.** Every remaining exterior then comes from the unchanged restricted chart. Propagate complete exterior vectors and prices down through all accepting parent and sibling choices. If three contractions have been charged inside one child, evaluate its committed changes against these exact exteriors immediately. For a final join allocating one and two contractions across its children, test the combined list directly. For a child using two contractions internally and the third to open its own edge, expose every real sibling and upper exterior **as a pair**. Merging this pair first would forbid some legal refinements. A site with empty intersection across the entire list and the exterior costs at least one. Add these units to the existing charges and skip the refinements if even this lower bound reaches 629.

At cap five the last test dismissed 377,336,734 of 378,207,878 allocations across the two children and 2,219,552,098 of 2,225,499,882 nested combinations. The [small oracle](../tests/topology_family/b23_distance_literal.py) caught an initial omission of the nested case. We restored it and regenerated the results. The capped calculations give exact exclusions for their respective starting languages. The uncapped product space was not traversed.

## Growing distance from the full grammar

Write $W$ for B22 full. An improving three-step route must have minimum NNI distance exactly $k$ from $W$ after each step $k$. Otherwise a shorter route to the prefix followed by the same suffix would contradict the full two-step check. This criterion applies even if the shorter prefix would start on a different accepted tree.

We [sampled 4,096 physical starts](A23-B23/d10-distance-walks.tsv) using a fixed seed and local draws among compact productions. This is not a uniform draw over named trees. At each stage enumerate all 590 orientations, holding all off-path subtrees and the charged reference fixed. Retain one geodesic prefix per start. In four equal groups target first and second prices of (629,629), (630,629), (629,630) and (630,630). Choose the closest eligible price, favoring more clades absent from the grammar, then a seeded tie key. On step three seek the cheapest eligible endpoint. Later stages depend on the retained path. Orientation counts can include repeated endpoints.

| Stage | Already accepted | Shorter repair | Exact distance $k$ | Certified by absent clades alone | At 629 among exact-distance choices |
|---|---:|---:|---:|---:|---:|
| 1 | 1,175,182 | 0 | 1,241,458 | 1,087,953 | 90,640 |
| 2 | 6,204 | 1,169,032 | 1,241,404 | 672,929 | 43,110 |
| 3 | 0 | 1,176,462 | 1,240,178 | 613,570 | 20,326 |

The distance oracle parses the entire topology bottom up using the deterministic child-state transitions in the original compact chart. It searches for a repair of length at most $k-1$. Each repair move removes at most one absent clade. When the remaining budget equals that count it must remove one. A production missing from the named grammar must also be touched. One NNI changes only the productions at its two incident vertices. With one move left, test only edges incident to a missing production. With two moves left, also allow edges touching a neighbor of that vertex. A first edge farther away from the missing production leaves the star of that vertex untouched, and commutes with the required second move there. Therefore one of the tested orders suffices. If every named production exists but state compatibility fails, the parser still searches the possible repairs.

On the first 16 starts the [broader repair search](A23-B23/d10-distance-walks.tsv) without the production filter gave identical stage counts and saved paths. On the third step it needed 52,650,150 repair attempts, compared with 49,544 using the filter. This is a count of search operations on that prefix. No wall-time comparison follows.

## Which uphill ties actually advance?

Every retained path with a 630 first step in the main panel still cost 630 after the second move. We therefore [replayed the very same starts](A23-B23/d10-distance-bridge.tsv) and considered **all** uphill first moves followed by either orientation of every incident second edge. There were 1,150,818 first moves and 5,496,130 ordered adjacent paths. Of the 3,280 paths returning to 629, every first move cost 630.

* 3,217 land in the original language.
* 57 land one repair from the language.
* **Six reach distance two**, one each on six starting draws.

The six prefixes gave 1,797 choices at true distance three, including 111 ties and no strict improvement. The [saved paths](A23-B23/d10-distance-prices.tsv) include one 630 → 629 → 629 route for each of those six starts. The percentage of qualifying paths concerns this draw procedure, not all of $W$. The [earlier observation of many uphill ties](B22-distance.md) made them plausible search candidates. The distance test shows why a tie can nevertheless add little reach. Before using these outcomes for learning, keep the value of split acquisition separate from distance gained by a literal walk.

## Controls and reproduction

The [literal controls](A23-B23/d10-distance-literal.tsv) enumerate all rooted binary trees on four, five or six named tips. Construct the exact graph by connecting resolutions differing by one proper clade, compute distances by breadth-first search, and enumerate all increasing prefixes. Also minimize each RF ball directly from the clade sets. Three five-tip examples have no strict improvement at radius two and do improve on a third NNI. Three more improve in the RF ball but have no strict three-NNI path. A two-start example checks parsing and distance to a language. Padding attaches reference-valued tips outside the small tree and adds columns of constant price. Restricting back to the original leaves cannot increase either distance, and a small-tree path lifts unchanged.

A separate [multistate Sankoff check](../tests/topology_family/b23_distance_sankoff.py) generated 64 six-tip languages of one to four equally priced trees. It scored all 945 trees per case independently of the contraction recurrence, including the reference attachment. The unions of their RF balls covered 28,818 case–tree pairs. The DP reproduced [all 64 minima](A23-B23/d10-distance-sankoff.tsv), including the 53 cases with a strict gain.

The independent [physical readback](../tests/topology_family/b23_distance_verify.py) checks all preordered starting derivations against the supplied products, reconstructs the saved moves and recalculates the prices and absent clades via Python integers. The [receipt audit](../tests/topology_family/b23_distance_report.py) checks both radius-two ledgers, exact marked volumes, movement totals and the two repair algorithms. [The manifest](A23-B23/d10-distance-pins.sha256) covers deterministic outputs.

A second [distance checker](../tests/topology_family/b23_distance_joint.py) confirmed [all six uphill routes](A23-B23/d10-distance-joint.tsv) without the production or absent-clade filters. At each subtree it stores the exact current parse and the set of parses obtainable by one move, including a move between that vertex and either internal child. At the third step it enumerates all 590 neighbors and checks that none parse either immediately or after another move. The recorded paths give matching upper bounds.

Use [the driver](../tests/topology_family/b23_distance.sh) with C++20, GMP, Python 3.11 or later and the sibling results root. Allow about 7 GiB of scratch disk and 9 GiB of available memory for sequential execution.

```bash
tests/topology_family/b23_distance.sh /scratch/b23-distance ../ogi-phylo-results
```

The measured commands ran in stages under `larch3-A23-B23.7YViPMG3/distance`. The two-step passes used the unchanged B22 checkers. Replay recompiles them and regenerates scratch files. The temporary raw grammar and cache are removed after the checks. The optional `RF_CAPS` environment variable sets a space-separated list of exploratory caps and skips comparison against the archived manifest. Use the default panel for reproduction.
