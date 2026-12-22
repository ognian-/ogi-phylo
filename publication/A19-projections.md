# A19 feasibility study · what a tight block tells us about a tree

22 December 2026 · [Campaign plan](A19-B19-plan.md) · [A18 baseline](A18-B18.md) · [Original Chai–Housworth experiment](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/chai/README.md) · [Reproduction archive](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/README.md) · [Completed campaign](A19-B19.md)

**Include tight projections in A19.** The most useful interface returns a necessary clade, a disjunction of possible clade sets or a charge against a verified budget. A separate exact chart decides how many named trees remain. The results here are offline checks at Larch3 `fa46b020`. The A18 records and unrestricted score bounds remain in force.

## Why the reduction works

Assume unambiguous tip and reference sequences, unit cost for changing one site and a rooted binary tree with the reference edge charged. Count named tips separately, including a tip identical to the reference. For block $B$ of columns write $d_B$ for the number of distinct observed rows, reference included. On a given topology let $c_B$ be its minimum cost on those sites. Pick a coherent sitewise optimal reconstruction. An edge with several changes can be subdivided into unit changes in any order.

After contracting edges stationary on $B$, the projected tree has $c_B+1$ vertices and contains every observed row. Thus

$$c_B \ge d_B-1.$$

If equality holds, each observed row occurs exactly once after contraction. The projected tree is a spanning tree of the graph of observed rows joined at Hamming distance one. This has three consequences.

1. A disconnected graph refutes equality. A bridge of a connected graph is present in every spanning tree. Orient the cut away from the reference, lift all names on that side and require the resulting nontrivial clade. Subdividing and contracting preserves each such edge split. Larch3 already has [observed row construction](../src/topology_certify_block_count.cpp) and [bridge extraction](../src/topology_certify_block_splits.cpp).
2. A connected graph may have few bridges. Each admissible spanning tree instead supplies a **set of simultaneous splits**. Eliminate options crossing required clades or displaying a forbidden clade. No survivors rules out equality. Intersect the survivors' split sets to obtain requirements conditional on equality. Passing this test is necessary. A compatible option can still fail to extend to a full reconstruction.
3. At positive excess $e_B=c_B-(d_B-1)$, at most $e_B$ distinct projected states outside the observations can occur. Repeated occurrences can consume more slack. A single traceback assigning an unseen state rejects at most that assignment unless all other admissible assignments have been excluded.

For a disjoint partition sum the floors, adding singleton floors at uncovered sites. If the total equals a feasible score, every optimum attains every block floor. **Intersect consequences across all such partitions. Never sum their bounds across partitions.** Claims about the entire family require checking every remaining refinement or a completeness argument such as the one below.

## Chai–Housworth p2–p11

The supplied audit reproduced all ten cases, from four through 2,048 named tips. Its intersection of allowed full sequences is sound on these instances. Every optimum maps into the allowed graph. Deleting any claimed compulsory internal vertex separates observed terminals. The $2n-2$ compulsory vertices already require $2n-3$ changes. Their induced graph is a tree with terminal degree one and internal degree three. Equality precludes another vertex or repeated traversal. With the reference equal to t0, the zero-cost fiber at that leaf fixes the root on its pendant edge. The degree and capacity checks matter. In general an articulation label alone need not force a named clade or a unique binary resolution.

The original native global family runs completed for p2 and p3. I reran those verifiers, the archived frontier and adaptive plan checks where supplied, and the score and displayed-count checks on all ten reconstructions. The larger global conclusions come from the separate mathematical checks. A count of one displayed tree by itself establishes no global uniqueness. The 127-tip and junction limits concern particular native routes on the archived build. The supplied timings do not establish comparative optimizer performance.

### A smaller proof using observed rows only

On the author's partitions, the union of bridge clades already determines the p2 tree. On **every p3–p11** it forces $n-3$ of the $n-2$ proper internal rooted clades. The sole remaining junction has three children, each with $n/4$ tips. Its three refinements score $2n-3,2n-2,2n-2$ in sorted order. The four base partitions without group switches suffice throughout. At p11 this leaves just 4,093 versus 4,094 and 4,094. See the [refinement ledger](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/bridges/supplied.tsv) and [minimum subcovers among the supplied masks](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/bridges/compact.tsv).

### Discovering partitions without the column recipe

The [new search](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/discover.py) reads only the clean alignment and reference. It tries a random two-coloring of columns, maximizing $d_L+d_R-2$ by strictly improving one-column flips, then two-column flips when the first neighborhood stalls. Retain different colorings reaching one below the theoretical two-block maximum for $n$ distinct rows. This target was chosen after studying the benchmark. A different target or a resource stop is inconclusive. The proof uses the measured floor and a matching full tree, independent of how any coloring was found.

* Across three randomized column orders on each of ten cases, **30/30** trials forced all $n-2$ internal clades within 32 starts. The largest observed number of starts was 19. These are perturbations of the same benchmark with a common random start stream, not 30 independent datasets. An earlier exploratory run with a different ordering and a 12-start cap left 16 clades missing on p11.
* At p11, the best individual partition in each trial yielded only 1,023 or 1,024 clades. A union of **six, four or five** selected partitions respectively yielded all 2,046. Each reconstructed tree scored 4,093 with the reference. This is a reason to retain complementary equal-price partitions even after the numerical bound stops rising.
* A [second checker](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/check_search.py) used breadth-first spanning trees and edge incidence across each subtree cut, followed by a four-state Sankoff recurrence. Only after scoring did it compare to the recovered rooted Newick and the planted unrooted splits. All matched. [Compact receipts](A19-plan/chai-partitions.tsv) include input hashes and sufficient left masks. Bit zero denotes the first original column. The right mask is its complement. The smallest covers reported here are relative to the masks discovered in each run.

Try this bridge calculation before constructing a full ancestral graph. Retain the graph as a conditional fallback on small components where split information is insufficient. Neither the favorable number of states nor the unique rooting argument extends automatically to other alignments.

## Real alignments with known complete families

A [separate check of the named families](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/real/README.md) reproduced the d7–d9 tables. With the optimal DAGs withheld, a second calculation took the existing required hierarchies, the certified score, column observations and disjoint block definitions. For d7 this includes 13 extra [A3 omission results](A3-B3/d7-repacking.json). The d9 A2 hierarchy is a premise alongside the later R21 score. This is a test of analysis before family construction, with earlier certificates supplied.

| Case | Optima | Blocks | Always / sometimes / never tight | Decided by individual site ranges | Variable sites in joint chart | Joint profile joins |
|---|---:|---:|---:|---:|---:|---:|
| d7 | 21,870 | 138 | 89 / 4 / 45 | 116 | 108 | 60,717 |
| d8 | 162 | 141 | 121 / 1 / 19 | 127 | 34 | 1,768 |
| d9 | 3 | 114 | 106 / 0 / 8 | 100 | 29 | 426 |

First compute each site's cost range over all hierarchy refinements. Drop sites of invariant total cost, carrying their fixed contributions. For the other sites keep the joint Fitch response and lowest inside cost per response. Store componentwise minima and maxima of each tracked block cost on ties. Combine independent children by addition including the actual join costs. Replace both vectors on a better total, take coordinatewise extrema on an equal total, and include the reference at the root. Conditional on the complete response, a more expensive interior cannot win. Separate extrema may have different witnesses and cannot be assembled into one joint assignment.

This [exact chart](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/pre/precursor.py) classified **all 393 blocks** without storing any winning trees or productions. It still solves a joint optimization problem. Its tractability depends on the earlier reduction in arity and variable sites. Compare the [locked predictions](A19-plan/pre-summary.tsv) with the [family control](A19-plan/family-control.tsv). The independent site ranges alone settle 343 of 393.

After sealing the predictions, the [comparison](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/pre/comparison.tsv) matched all 786 endpoints. [Independent Sankoff controls](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/pre/README.md) covered 12,657 generated tree instances.

**Counterexample to using one optimum.** Requiring every block tight on the checked d7 witness fixes blocks 30 and 84 spuriously and retains only 3,645 of 21,870 named optima. Blocks 12 and 30 are never tight together. Exactly one of 84 and 94 is tight on each optimum. On d8, block 33 is tight on 54 of 162. These zero-based block IDs are mandatory negative controls.

For the disjoint R21 partitions, the plain slack guarantees 0, 92 and 104 tight multisite blocks per tree. If $q$ blocks are already forced loose with total certified excess $C$, at most $q+S-C$ can be loose at plain slack $S$. Existing connector and chart extras give guarantees of 8, 103 and 104. Crossing compulsory bridge splits also require a vertex cover by loose blocks. The [exact covers](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/real/cover.tsv) replace the disjoint-pair term and conditionally raise the multiblock arithmetic by 1, 2 and 0 respectively. These are internal terms below the established global scores. Do not spend the same loose-block units twice.

## Overlapping blocks under the actual proof budget

The plain disjoint block guarantees are vacuous on d2, d6 and d10. The hybrid certificate already pays for many useful overlapping inequalities. Let $e_s$ be excess at site $s$ over its singleton floor, $F$ the sum of singleton floors, and $a_j e \ge b_j$ valid rows with nonnegative scaled weights $w_j$. Let $D$ be the common denominator and $r_s=D-\sum_j w_j a_{js}\ge 0$. At hypothesized ceiling $U$,

$$
\sum_s r_s e_s + \sum_j w_j(a_j e-b_j)
  \le G = D(U-F)-\sum_j w_j b_j .
$$

Use the **unrounded** numerator. Select rows with unit coefficients on exactly the block and right side equal to the bare projected floor less the singleton floors. Merge identical rows. A loose block consumes at least its weight. Sorting cheapest first bounds how many can be loose. An individual weight strictly larger than the unspent budget forces tightness. A stronger charged floor can already allow unseen rows and needs its own analysis.

| Hypothesis | Eligible paid blocks | At least this many tight per tree | Individually forced initially |
|---|---:|---:|---:|
| d2 at 493 | 123 | 83 | 0 |
| d6 at 853 | 246 | 189 | 2 |
| d10 at 628 | 57 | 23 | 0 |

See [scaled budgets](A19-plan/pressure.tsv). The two d6 blocks are 687/1728 and 1392/1620. Neither yields a nontrivial bridge. Keep their alternative spanning trees coupled to the skeleton. At d10 the R21 numerator is 62,700,003,362 at denominator 100,000,000, leaving 99,996,638 scaled units at ceiling 628. This calculation is conditional on a tree of score at most 628.

### One pass over A18's 2,231 signed d10 pieces

Use forced individual site excess to lower-bound the residual site prices and the nonnegative slack of each paid row. For each eligible block enumerate projected spanning trees when the number of edge subsets of size $d_B-1$ is at most 5,000. This covered 42 of 57 blocks. Use only bridges on the other 15. When no alternative survives, charge the maximum of the site-derived and graph-derived slack for that row. If the remaining budget is nonnegative, use the common clades of all surviving alternatives on each newly forced tight block. Recount each surviving signed piece after adding those clades.

| Outcome | Pieces | Share of A18 upper before | Share after |
|---|---:|---:|---:|
| Budget exceeded | 115 | 4.84584% | 0 |
| Contradictory compulsory clades | 64 | 0.85253% | 0 |
| More compulsory clades | 618 | 27.04027% | 2.16853% |
| Unchanged | 1,434 | 67.26136% | 67.26136% |

[Exact integer totals](A19-plan/d10-screen.tsv) · [Pilot and assumptions](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/pressure/README.md)

The [second check](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/pressure-check/README.md) verified all 151 paid-row capacities, regenerated graph options and matched every incoming and narrowed count with an alternate inclusion-exclusion recursion. It shares the observation reader, prior certificate premises and hierarchy helper. The closest strict debit failure at box 96, piece 52 exceeds the scaled allowance by 716,419.

**Exploratory result.** The resulting upper estimate is $5.117844 \times 10^{591}$ versus A18's $7.371241 \times 10^{591}$, a 30.57% reduction. Most of the gain comes from shrinking surviving pieces. Bridges alone excluded zero pieces. This screen reuses the A18 disjoint cover and earlier proof arithmetic. It has no new native certificate. **The global interval stays 628–629.**

The [matrix-tree counts](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/sizes.tsv) suggest a better admission test. At a limit of 5,000 actual trees, 47 d10 blocks fit versus 42 using raw edge subsets. The analogous counts are 79 versus 58 on d2 and 136 versus 116 on d6. Some graphs have hundreds of billions of spanning trees. Use bounded enumeration with early rejection of incompatible partial choices, retain bridges on overflow, and charge construction and verification separately.

## Reproduction

The [650-file archive manifest](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/SHA256SUMS) has SHA-256 `04b46bf59053aa953e239fd3d65a52a396935e5db6edfbe265eb6d938121e845`. The archive contains the supplied experiment and later README extension, fresh verification logs, all discovery orders, the locked comparison and both d10 implementations. The five tables in [A19-plan](A19-plan/) are byte-identical extracts. Use the [replay instructions](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/README.md) with the pinned research inputs. These checks do not depend on retaining the original temporary directory.
