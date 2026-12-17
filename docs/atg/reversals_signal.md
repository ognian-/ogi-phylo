# How far are the proposed d10 assignments from the current tree?

**None of the 109 tested E3 and E4 assignments is reachable within four tree bisections and reconnections from the 629 anchor, even allowing arbitrary intermediate scores.** All 55 E2 assignments fail within three moves. This is a local distance result for a particular binary starting tree. Separately, forced paths give a topology-independent contradiction for each of the three E3 assignments. Neither statement exhausts the assignments of total cost 628.

[Forest counts](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/signal/forests.tsv) · [Direct third-step audit](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/signal/direct.tsv) · [Path checks](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/signal/verifynative.log) · [Previous search](futures_signal.md)

## Data and direct physical search

All labels below are absolute site prices after adding back the per-site minimum. E is the sum of the positive changes from the anchor. E3 thus adds three units and removes four. Input trees carry all 297 named tips plus the fixed reference. Only the 312 variable sites require computation. Repeated tip sequences remain separate. [Panel preparation](reversals_signal_panel.py) and [grading](reversals_signal_grade.py) bind the old E4 labels and three fresh labels to exactly the 106 entries in the current [offline survivor list](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/branch/full.json). E3 uses prior indices 52, 223 and 229.

We reran the [directed common-cut screen](futures_signal_screen.cpp) on those three E3 assignments. Every binary first neighbor through 632 was eligible. At the second move the score could rise to 630. The last move would have to decrease all requested site costs across the same physical cut. On that cut the optimal Fitch sets must be disjoint at each site requiring a decrease and overlap at each requiring an increase. A single move changes a site by at most one.

| First price | Distinct first trees | Second transitions at most 630 | With a common third cut |
|---:|---:|---:|---:|
| 629 | 9,866 | 516,753,094 | 0 |
| 630 | 40,638 | 482,262,859 | 0 |
| 631 | 77,390 | 57,850,154 | 0 |
| 632 | 113,617 | 62,491,599 | 0 |
| **Total** | **241,511** | **1,119,357,706** | **0** |

The earlier screen counted 135,610,626 second transitions at 629 or below, so 983,747,080 transitions were new. Second transitions count physical operations. Different histories can reach the same final topology.

## Searching by agreement forests

A fourth step looks prohibitive if every trajectory is enumerated. The useful invariant is the set of connected subtrees surviving the edits. After at most k binary TBR moves, cutting at most k original edges suffices to obtain subtrees that occur disjointly in the destination, allowing subdivisions and suppressing degree-two vertices. To see this, maintain the surviving subtrees during the moves. A new cut can split at most one of them. When it does, cut the corresponding path in the original copy once. Reattaching the pieces preserves each surviving subtree. Empty components are unnecessary.

1. **Count and trace cutsets.** The [forest DP](reversals_signal_dp.py) roots at the reference edge, allowing that edge to be cut once. A state records the number of cuts, the Fitch sets of the component still open toward the parent, and the per-site sum of all component minima. Retaining a branch uses the ordinary Fitch join. Cutting it closes its open component, retaining its price and returning an empty mask to the parent. We multiply child multiplicities, sum equal entries and keep traceback alternatives. For every target and k the raw count must equal the binomial coefficient for choosing k of the 593 edges. There are 5,100,404,860 choices at k = 4 alone.
2. **Check the site budget.** If the component sum is f and the target q, every site must satisfy f ≤ q ≤ f + k. Each additional join of two subtrees increases that site's minimum by the disjointness bit at the chosen insertion edges. The DP first checks sites differing from the anchor for E2 and E3 and sites requiring decreases for E4. Independent full-component repricing then checks all variable sites.
3. **Check simultaneous attachment.** On sites with q = f, no connector can cost a change. For each reduced component, [enumerate optimal state sets](reversals_signal.cpp) for rooting at every insertion edge, using the observed state for a singleton. Connect two components in a graph only if some *one* pair of positions overlaps at every tight site. Any feasible reconstruction gives a connected graph. External Steiner paths have zero cost there and induce such contacts. Allowing different contacts to use incompatible internal extensions can leave false positives.
4. **Reassemble exactly.** The [reconstructor](reversals_signal_join.cpp) takes the remaining physical components, including singletons. With h joins left, every contact pays its all-site Fitch clash vector. Residual zero forbids a clash and residual h requires one. For each eligible contact, join those two physical components, recompute insertion positions including the new connector and both subdivided edges, subtract the clashes and recurse. This includes repeated grafts onto one ancestral edge and new internal vertices. At a complete solution we recompute every site directly.

The fast ordering chooses the component with the fewest eligible contacts and tries each. For any chosen component of a valid destination, there is a path to some other component meeting no third component. Restrict the destination to those two components, suppressing the external branching points on that path. This gives one of the tested contacts. Their union with the connecting path is again a subtree disjoint from the others. Repeating the argument permits a new choice of anchor at each stage. The ordering is exact even when the eventual destination contains further grafts along that connection.

| Tested targets | Cut limit | Cutsets passing projected budgets | Connected after screening | Contact comparisons | Partial joins | Solutions |
|---|---:|---:|---:|---:|---:|---:|
| 55 E2 | 3 | 825,655 | 38 | 815,672 | 44 | 0 |
| 3 E3 | 4 | 106,039 | 134 | 3,754,018 | 206 | 0 |
| 103 prior E4 | 4 | 1,206,596 | 323 | 10,216,022 | 332 | 0 |
| 3 fresh E4 | 4 | 1,302 | 0 | 0 | 0 | 0 |

Counts of cutsets sum over the target and all cut counts through the limit. The E3 control fixes the largest component as the anchor and always adds one component to it. It required 261,131,322 comparisons and 101,974 partial joins with the same zero solutions. Choosing the most constrained component cut comparisons by a factor of about 70. This measures the reassembly work after forest generation.

[Independent small tests](reversals_signal_test.py) use explicit edge surgeries and breadth-first search, with all binary split characters so the score vector identifies the topology. Both orderings recover the exact minimum distance from each of two six-tip anchors to every one of the 105 labeled binary topologies. The fixed ordering exercised 229,584 successful four-cut constructions and the adaptive ordering 66,528. These counts include multiple constructions of the same tree. No improved d10 tree arose for native upper-bound replay.

## What the forced paths add

An optimal unit-weight projection forces the path between any two tips bearing the same projected word to keep that word throughout. Otherwise identifying equal endpoint words creates a cycle with a positive-cost edge, which can be deleted to produce a cheaper connecting tree. Subdivision, resolution and zero-length terminal copies restore binary topology and names without increasing cost.

The [letter cross-check](reversals_signal_letters.py) represents cutsets by bit vectors. For each forced class, a retained edge has a forced path crossing it if a terminal of the class can still reach it from each side. Incompatible letters cannot occupy the same retained edge. Distinct classes are also incompatible when the known class count equals the number of regions, since each region of an optimum must touch an observation. Recoloring a region with no observation to match a neighbor would improve the cost.

Using the projection team's premised closures on E3 flags 31,722 of 34,242, 41,277 of 41,315 and 30,432 of 30,482 budget-feasible cutsets. It rejects 128 of the 134 remaining contact-compatible cases. This diagnostic is conditional on the supplied closures. The forest result above uses no such assumptions.

**A separate global test excludes all three E3 vectors.** We [reconstructed](reversals_signal_links.py) the six missing path separations in the projection team's packings. We then [checked](reversals_signal_verify.py) all 198 separations from the original observations, extracted unit projection rows from three prior accepted receipts, verified their hashes, and matched the target site vectors. Each of three packings contains 12 terminal pairs differing at site 543, with 66 pairwise separations. Each separation fixes one path and chains segments of the other through paths forced to have a different projected word or a different letter at one site. Connectivity makes the full second path disjoint from the first. All 12 paths thus require distinct changes, yet each E3 vector budgets 11. The respective checks used 29, 27 and 28 distinct supports, including singletons. No general disjoint-set closure is needed in this verifier. It is an offline implication from the accepted projection premises, separate from a native global d10 certificate.

## Reproduction

The archived [tables](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/signal/grade.log) and proofs can be checked without rerunning the large searches. Run from the repository root with its sibling results directory present. The binaries are offline drivers. The original source proof receipts retain their own verifier identities.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
A="$(realpath ../ogi-phylo-results/atg-reversals.kWiz1OWq)"
F="$(realpath ../ogi-phylo-results/atg-futures.nXwQj86H)"
B="$A/signal"
U="$F/signal"
(cd "$B" && sha256sum --quiet -c receipts.sha256)
python -B -m unittest discover -s docs/atg -p 'reversals_signal_test.py'
cd docs/atg
python -B reversals_signal_grade.py "$A" --check
python -B reversals_signal_links.py "$A" | cmp - "$B/links.json"
python -B reversals_signal_verify.py "$A" | cmp - "$B/verifynative.log"
python -B reversals_signal_letters.py "$A" | cmp - "$B/letters-final.log"
```

The test builds its own temporary binaries if `REVERSALS_BIN` is unset. For the full forest experiment, the following commands use a new temporary directory. Leave assertions enabled. The fixed-anchor comparison runs only on E3.

```bash
scratch="$(mktemp -d)"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror reversals_signal.cpp -o "$scratch/filter"
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror reversals_signal_join.cpp -o "$scratch/narrow"
REVERSALS_BIN="$scratch" python -B reversals_signal_test.py
CHOICE=narrow REVERSALS_BIN="$scratch" python -B reversals_signal_test.py
for name in d2 d3 d4 new
do
  args=()
  case "$name" in
    d2) src="$U/d2-0.in"; args=(--last 3) ;;
    d3) src="$U/d3rest-0.in" ;;
    *)  src="$B/$name.in"; args=(--lost) ;;
  esac
  python -B reversals_signal_dp.py "$src" "${args[@]}" --cuts "$scratch/$name.cuts"
  cmp "$scratch/$name.cuts" "$B/$name.cuts.txt"
  "$scratch/filter" "$scratch/$name.cuts" < "$src" > "$scratch/$name.labels"
  cmp "$scratch/$name.labels" "$B/$name.labels"
  "$scratch/narrow" "$scratch/$name.labels" narrow < "$src" | cmp - "$B/$name.narrow"
done
"$scratch/narrow" "$scratch/d3.labels" < "$U/d3rest-0.in" | cmp - "$B/d3.join"
```

The direct scan takes longer and is supplementary to the unrestricted forest test.

```bash
for first in 629 630 631 632
do
  "$U/verified/query" 12 "$first" 630 0 0 0 < "$U/d3rest-0.in" | cmp - "$B/d3-$first.log"
done
```
