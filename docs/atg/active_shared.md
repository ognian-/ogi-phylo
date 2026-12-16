# Whole-alignment compensation for a shared derivation

**A block gain can be expensive, and flat block prices can hide useful progress.** On d4, merging a neutral donor made 55 pairs cheaper than choosing between the old grammar and that donor. Only six new pair minima were achievable at the best full score. Conversely, 84 other pairs became cheaper *among full-score optima* while their unrestricted minima did not change. On d3, all 11 newly cheaper pairs remained attainable at the full optimum.

The [experiment](active_shared_run.py) revisits all ten [historical DAGs](reach_policy.md) using the [previously studied blocks](memory_shared.md). We solved the full alignment exactly in each original grammar, each post-admission grammar, and a larger grammar that freely substitutes subtrees on matching named clades. **All 30 minima matched the incumbents.** These minima apply only to the respective languages. The all-topology lower bounds are unchanged.

## Measure compensation in both directions

Let \(F(D)\) be the total and \(C(D)\) a block cost, each scored with free internal states and the fixed reference edge. Both use the same physical derivation \(D\). Within an owner define four prices.

\[
 f=\min F,\qquad b=\min C,\qquad
 q=\min_{C=b}F-f,\qquad r=\min_{F=f}C-b.
\]

The global cost of insisting on the block minimum is \(q\). The best block price at full optimality is \(m=b+r\). The penalties \(q,r\) vanish simultaneously, but can otherwise differ widely. A reduction in \(m\) identifies a response compatible with the full objective. No reduction in \(f\) follows from that fact.

Compare the old grammar, its literal union with the separately scored donor trees, and the actual merged grammar. Literal union allows a whole old derivation or one complete donor. No physical connections are added in this control. We reprice each donor and check its named observations. The [expanded grammar](active_shared_expand.py) separately forgets parent-child restrictions between rules on compatible named clades. It can supply fresh topology candidates, with no claim of physical membership. This reduced the sum of singleton minima on d4 from 14,036 to 14,007 while leaving the exact total at 14,229.

| Panel | Tested | Lower \(b\) than literal union | New \(b\) ties full optimum | Largest forced loss \(q\) among drops | Lower \(m\) than union | Lower \(m\) with flat \(b\) |
|---|---:|---:|---:|---:|---:|---:|
| [d3 pairs](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/summary.tsv) | 9,591 | 11 | 11 | 0 | 13 | 2 |
| d3 triples | 2,375 | 1,615 | 1,535 | 1 | 1,572 | 0 |
| d3 quadruples | 151,357 | 111,787 | 102,992 | 2 | 107,513 | 0 |
| [d4 pairs](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/summary.tsv) | 64,261 | 55 | 6 | 230 | 90 | 84 |
| d4 triples | 11,797 | 9,845 | 2,519 | 245 | 2,771 | 0 |
| d4 quadruples | 58,926 | 54,150 | 11,256 | 240 | 15,621 | 0 |

Pairs cover every potentially varying position. Higher orders select previous drops relative to the old grammar. The d4 quadruples come from the earlier targeted 72-column study. Counts on this enriched set are retrospective, with overlapping sites. Outside d3 and d4 no pair had a lower \(b\) or \(m\) than the literal union. The archive stores the one-based coordinates and each owner's \((b,q,r)\) in `shared/d*/block*.npz`.

Among the prior arbitrary block-minimal witnesses beating literal union, the [82 d3 challenges](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/challenge.tsv) lost 295 steps in total. Exact compensation reduces that sum to 11 and recovers 71 full-score ties. On the [61 d4 challenges](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/challenge.tsv), loss falls from 10,523 to 8,033 with 22 ties. Summed losses describe separate queries, never one combined score.

## Exact computation

The [edge-valued decision diagram](active_shared.py) compiles each site's Fitch response over the same physical slot variables. Positions certified invariant by the previous minimax envelope contribute one constant. A depth-first traversal places a slot next to its descendants. On d4 the previous order exceeded a 1.5 million node pilot limit when summing all sites. The new order used 23,317 nonterminal nodes in the old grammar and 32,532 after admission, including intermediate sums. This ordering is heuristic. The construction can still grow exponentially.

Each node subtracts the smallest outgoing cost and carries it upward. Functions that differ by a constant therefore share a node. Every remaining edge cost is nonnegative, and some branch costs zero. To add functions, advance the highest variable still in play, choosing one branch for both functions when the variable coincides. Memoize the pair and normalize the result. A balanced sum of the site functions yields the full objective with exact minimum at its root offset.

For a conditional query, traverse the product again, admitting only branches with zero residual cost in the constraining function. These branches describe exactly its minimum set. Minimize the other function over this product. Swapping the two roots gives the reverse penalty. Traceback supplies concrete slot choices. The [native check](active_shared_publish.py) reconstructs the assignments, rereads named observations and compares with the previous release of Larch3 using zero search rounds. The two examples per case cover both a flat unrestricted price and a strictly lower one.

* [d3 verification](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/native.tsv) confirms 9,364 with UA zero for the [flat-price tree](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/flat.pb) and [new minimum](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/new.pb).
* [d4 verification](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/native.tsv) confirms 14,229 with UA zero for the [flat-price tree](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/flat.pb) and [new minimum](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/new.pb).

## Forecast from lower-order responses and refine only when needed

The [pair bank](active_shared_cover.py) retains full-optimal witnesses and their entire site vectors. For each singleton and pair, add a new witness only when the current vectors miss the optimal price at \(F=f\). Every vector gives an upper bound on \(m\) for any later block. For a lower bound start with the sum of full-optimal singleton minima. A pair's excess over this sum must be paid by its endpoints. Add disjoint pair excesses, or take half the sum around a triangle rounded up. Take the maximum of these bounds and the known unrestricted block price. Equality of the two bounds settles the query. A lower bound above \(b\) proves positive whole-score loss, even without measuring its exact magnitude.

The merged d3 bank used 185 vectors and d4 used 1,221. The lower estimate alone hit the exact merged \(m\) on [151,295 of 151,357 d3 quadruples](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/cover.tsv) and [58,918 of 58,926 d4 quadruples](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/cover.tsv). These counts test the estimates after the fact. Only a matching witness establishes equality before querying.

The [adaptive pass](active_shared_refine.py) carries each new optimal vector forward, including from triples to quadruples. It queries the exact conditional product only when the interval remains open. Both orders reproduced every directly calculated \(m\).

| Merged owner | Rows | Open after pair bank | Queries in site order | Queries by widest interval first |
|---|---:|---:|---:|---:|
| [d3 triples](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/refine.tsv) | 2,375 | 280 | 69 | 69 |
| d3 quadruples | 151,357 | 32,799 | 705 | 691 |
| [d4 triples](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/refine.tsv) | 11,797 | 519 | 188 | 188 |
| d4 quadruples | 58,926 | 3,679 | 149 | 126 |

This comparison counts high-order conditional calls after compilation, unrestricted block pricing, exact singleton and pair work, and witness indexing. It does not measure an end-to-end speedup. Future steering can first ask whether a physical edit reduces \(m\), then sample expensive exceptions to test whether subsequent producers can absorb their outside-block losses.

The [independent comparison](active_shared_audit.py) also checks the unrestricted prices against both archived owners across all 298,307 selected d3 and d4 blocks. All 596,614 values agreed.

## Direct attempts outside the grammar

The [rooted SPR scan](active_shared_spr.py) reconstructs full-optimal trees and deterministically resolves polytomies, checking the refined total. For each possible subtree cut it suppresses the unary parent and prices every remaining attachment edge, including the edge above the root. The [C++ kernel](active_shared_spr.cpp) computes inside and outside Fitch masks in 64-site words. At an attachment midpoint the optimal mask is the intersection of the two incident masks when nonempty and their union otherwise. Adding the cut subtree costs one exactly when its mask misses that midpoint mask. Subtract the attachment cost at the original sibling edge. Columns with at most one repeated state among all terminals including the reference are invariant and omitted.

| Exploratory search | Rooted edit expressions | Strict gains |
|---|---:|---:|
| 12 compensated starts each on [d3](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d3/spr12.tsv) and [d4](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/d4/spr12.tsv), including a control | 79,090,544 | 0 |
| Two 32-step neutral walks on each of d1, d3, d4 and d10 | 458,243,308 | 0 |
| All second attachments after 24 sampled one-point regressions per open case | 171,841,626 | 0 |

The [walks](active_shared_walk.py) compare shuffled choices and a preference for distant attachments among a short random list, avoiding previous topologies. Uphill probes sample 12 distinct moves and 12 long alternatives from a shuffled prefix of at most 1,024 one-step regressions per starting tree. Every tested regression could be repaid. The [counts by dataset](../../../ogi-phylo-results/atg-active.yHXtlBEJ/shared/search.tsv) include repeated topologies and identity placements. Search covers only these tested neighborhoods. The absence of strict gains is consistent with the previously observed plateau and grants no all-topology certificate.

## Reproduction

Run in `docs/atg` with NumPy and the sibling reach, memory and active results archives. Omit `--check` to populate a new output directory. The native check uses the archived memory release. The [tests](active_shared_test.py) compare correlated physical alternatives against enumerated assignments and every tested small-tree SPR against direct reconstruction.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
U=../../../ogi-phylo-results/atg-active.yHXtlBEJ
mkdir -p "$U/shared"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror -fPIC -shared active_shared_spr.cpp -o "$U/shared/spr.so"
python -B -m unittest active_shared_test
for n in d1 d2 d3 d4 d5 d6 d7 d8 d9 d10
do
  python -B active_shared_run.py "$U" "$n" --check
done
for n in d3 d4
do
  python -B active_shared_cover.py "$U" "$n" --check
  python -B active_shared_refine.py "$U" "$n" --check
  python -B active_shared_spr.py "$U" "$n" --check
  python -B active_shared_publish.py "$U" "$n" --check
done
for n in d1 d3 d4 d10
do
  python -B active_shared_walk.py "$U" "$n" --check
  python -B active_shared_walk.py "$U" "$n" --uphill --count 12 --check
done
python -B active_shared_audit.py "$U" --check
~~~
