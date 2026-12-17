# Can two coordinated edits reach 628 on d10?

**No sequence of two binary TBR moves from the registered 629 tree reached 628 with an intermediate cost through 631.** This is an exhaustive local result for the specified tree and price cap. A longer route, another starting tree or a higher barrier remains possible. All search costs include the fixed reference and optimize the internal DNA states.

[Two-step counts](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/paired.tsv) · [35 beam searches](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/beam.tsv) · [Native admissions](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/paid.tsv) · [Previous one-step study](repairs_signal.md)

## Two-step search

The [lookahead driver](stitches_signal_pair.cpp) enumerates legal first cuts and pairs of new attachment edges, admitting either unchanged endpoint. It computes the rooted postorder with lower minimum leaf first, with one marker per binary join. This is an exact key for a named binary topology with unordered children. Ties in the cost vector alone never collapse trees here. For each distinct topology we reprice it, cache both directions of every edge, and use the [observed-state envelopes](repairs_signal.md#safe-screening-and-a-risk-of-truncation) at the strict final threshold of 628. Any cut whose two separated components already cost more than 628 can be discarded immediately.

| Intermediate price | First moves | Distinct topologies | Second moves before pruning | Second pair prices | Reaching 628 or less |
|---:|---:|---:|---:|---:|---:|
| 629 | 10,802 | 9,866 | 27,854,638,652 | 64,917,624 | 0 |
| 630 | 41,172 | 40,638 | 115,498,696,868 | 10,816,186 | 0 |
| 631 | 77,525 | 77,390 | 221,759,740,412 | 6,554,335 | 0 |
| Total | 129,499 | 127,894 | 365,113,075,932 | 82,288,145 | 0 |

All 2,786,680 possible first moves were covered, with 718,281 pair prices. The much smaller previously observed 754 distinct first-step cost changes are useful for pricing immediate responses. The 127,894 distinct trees matter for future moves. The counts above charge a move whenever a physical cut and attachment pair is considered, even if a different pair gives the same final topology. The [raw log](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/pair.log) is a search record. It does not certify a global lower bound.

## Longer routes through the sampled assignments

For tree site prices `c` and target `q` use `E(q) = sum(max(c − q, 0))`. The [driver](stitches_signal.cpp) enumerates all neighbors under a price ceiling at each retained tree. Delta vectors are exact per-site differences of old and new mismatch indicators. The driver groups equal deltas within a parent and equal resulting price vectors across parents. Each vector gets a sample of physical alternatives, with a reservoir of 16 per parent and then up to 64 combined. Distinct states retained in the beam must have different named topologies. The [checker](stitches_signal_check.py) rebuilds each accepted trajectory by independently cutting and grafting edges, compares its named topology with the C++ dump, and recomputes every site price from leaf observations.

The primary panel starts from the [60 previously surviving points](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/branch/last.points). Width 20 and depth 16 expand 301 parents per policy with ceiling 631 and seed 891903. *Reachable* is the mean over targets of the smallest E among the start and all queried successors. *Retained* uses only the start and successors kept in the beam. The last column also requires the retained tree to score 629. All columns start at 9.967. Smaller is better.

| Policy | Pair prices | Extra physical copies in a round | Reachable | Retained | Retained at 629 |
|---|---:|---:|---:|---:|---:|
| Price | 223,078,691 | 6 | 6.183 | 7.167 | **7.167** |
| One tree per vector | 65,085,123 | 0 | 5.750 | 5.850 | 7.967 |
| Up to five trees per vector | 66,203,926 | 27 | 5.733 | 5.850 | 7.967 |
| Prioritize required decreases | 53,307,935 | 46 | 5.800 | 6.283 | 8.967 |
| Prioritize all required signs | 49,152,473 | 43 | 5.733 | **5.817** | 8.967 |
| Periodic exploratory steps | 79,044,892 | 25 | **5.717** | 5.850 | 7.967 |

The joint priority combines 24 times minimum E, three times remaining mandatory changes, three times price and a penalty for revisiting a cost vector. A new best price always takes priority. The single-tree control uses the same ranking. Across the 60 targets, retaining extra physical variants improved the sum of reachable distances by one and left both retained scores unchanged. The price rule spent substantially more because cheaper parents have many more neighbors below the same cap. This comparison matches expanded parents. It does not match work. None of these policies improved the historical score.

**A successful edit can displace the cost elsewhere.** In [the required-decrease trace](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/last/hard-891903-20-16-631/verified.tsv), tree 91 at depth five achieves all five shared decreases at 318, 385, 612, 621 and 624 and both increases at 411. It costs 631. One more edit exchanges a unit from 57 to 69. The resulting [site vector](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/site631.txt) pays additional units at 162, 498 and 528 relative to the starting tree. These sites were unchanged in the 60 targets. At a ceiling of 632 a six-step trajectory matched the required directions and amounts at all ten shared sites, with E still six.

Broader controls use ceiling 630 with width 24 and depth 20, and ceiling 632 with width 40 and depth 24. Minimum E remained five for the 60 assignments and six for the new distant point. [Cross-pricing](stitches_signal_pool.py) of 3,470 retained price vectors against the expanded 823 assignments found 108 points with E four. Targeting 60 of the closest points reached four again. This is retrospective selection.

The [19 points](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/branch/one.points) one change away in the reverse direction deserve special care. Each point adds one and removes two site units from the starting tree. With our excess convention the initial E is two. Search reached E one for eight points, with the remaining unit at site 42, 384 or 393 in the joint run. On the particular target increasing 11 and decreasing 39 and 57, all three changes coexist after three moves. The tree pays two more units at 69 and 543 and costs 630. The closest point to the 631 anchor and the alternative constrained point both reached E three. The [aggregate log](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/grade.log) covers 19,776 retained trees across 35 runs, counting repeats across runs.

## Recombination and native payment

The [chart](stitches_signal_chart.py) allows free reassignment of internal bases for every observed binary split. At a named clade, profile A dominates B if A's internal price plus the count of sites where B allows a state missing in A is no larger than B's price. An arbitrary exterior message can favor B by at most that count. This rule preserves the minimum possible total, although it can discard tied histories.

* The 60-target and distant-point traces supplied 7,900 internal clades and 14,582 observed binary partitions. Closing under every pair of disjoint known children with known union gave 59,709 partitions. The exact minimum stayed 629, with a peak of 63 surviving conditional profiles at one clade.
* Pooling all 35 traces gave 12,637 internal clades and 24,910 observed partitions. The exact minimum was 629. In the 19-target subset alone, [one extra layer of rotations](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/chart/minimal/summary.tsv) grew 5,176 partitions to 101,372. Its minimum also stayed 629.
* A [bit-plane implementation](stitches_signal_dense.cpp) streamed the larger chart through the same dominance rule. For each original parent partition with a composite child, the [rotation procedure](stitches_signal_rotate.py) adds the two other ways of pairing the three incident subtrees. Exactly one layer is generated. The chart may combine several generated rules in one derivation. The [pooled expansion](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/chart/dense/summary.tsv) has 357,613 internal clades and 888,903 partitions. It took 64,496,496 joins, with 6,301,245 distinct local messages before dominance and at most 168 surviving profiles per clade. Its traceback used 76 generated rules and still cost 629. The Python and C++ runs agreed on the original pooled chart and on both smaller 19-target charts, including the join and profile counts. I stopped the longer duplicate Python expansion after the C++ scan finished.
* The [native check](stitches_signal_pay.py) took six actual donor trees costing 629–631 and admitted them into the same original shared grammar in both orders. Each session added 398 edges, retained 629, and passed independent replay. The totals were 22,409,327 and 22,421,334 work units. A [separate replay](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/signal/paid-dense.tsv) accepted both pooled-chart tracebacks in both orders. Each pair added 528 edges and retained 629. No suffix jobs were included.

## A conditional projection test

If a binary site's target cost is one, its observed split must occur. Orient each such split away from the reference, deduplicate it, and put all nontrivial ones into the mandatory scaffold. For a small product of projected sites, let F at a scaffold vertex v give the cost conditional on its attachment state s. Enumerate connected subsets T of the Cartesian product graph under single-coordinate changes.

```
F_v(s) = min_T [ |T| − 1 + sum_child min_{t in T} F_child(t) ]
```

T must contain s and all observations directly attached at v. Any realizing subtree expands to such a connected set by replacing a multi-change edge with a path. Conversely, a spanning tree on T connects the local states, and a child can attach at a cheapest state in T. Zero-change refinements give binary branching as needed. This is an exact minimum of the projected **sum** under these splits alone. It relaxes individual per-site limits and other required structure.

The [solver](stitches_signal_condition.cpp) screened pairs and triples with at most 16 product states containing at least one requested decrease, and four binary sites containing at least two. Only sites with at least one target above one were eligible. The 60-target and 19-target panels respectively forced 43 and 44 distinct nontrivial splits. Of 290,176 and 109,081 tested projections, 278,742 and 103,546 tightened the unconstrained sum. **None exceeded its smallest target budget.** Stronger projected scores alone did not remove a survivor. The [small tests](stitches_signal_test.py) compare with full enumeration of six-leaf trees, two sequential TBR moves on eight tips, and exact named split recombination.

## Reproduction

Run from the repository root with the archived sibling directories. The scripts use the existing ATG Python environment. The two-edit search is independent of the beam except for its serialized input tree and ceiling.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
J="$(realpath ../ogi-phylo-results/atg-stitches.OhN7cZKH)"
S="$J/signal"
cd docs/atg
for driver in seek condition pair dense; do
    src="stitches_signal_$driver.cpp"
    if [ "$driver" = seek ]; then src=stitches_signal.cpp; fi
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$src" -o "/tmp/$driver"
done
SIGNAL_BIN=/tmp python -B stitches_signal_test.py
/tmp/pair < "$S/last/joint-891903-20-16-631/input" | cmp "$S/pair.log" -
python -B stitches_signal.py "$J" last,far joint,single,price,hard,front,cool --check
python -B stitches_signal.py "$J" last,far joint,single,price --seed 891904 --cap 630 --depth 20 --width 24 --check
python -B stitches_signal.py "$J" last,far joint,hard --seed 891904 --cap 632 --depth 24 --width 40 --check
python -B stitches_signal_check.py "$J" last,far --check
python -B stitches_signal_pool.py "$J" extent --check
python -B stitches_signal.py "$J" extent,one,nearest joint,single,hard --width 32 --depth 20 --check
python -B stitches_signal.py "$J" near19,fixed joint,hard --width 36 --depth 24 --check
python -B stitches_signal_check.py "$J" extent,one,nearest,near19,fixed --check
python -B stitches_signal_chart.py "$J" last,far base --check
python -B stitches_signal_rotate.py "$J" near19 minimal --check
python -B stitches_signal_dense.py "$J" small near19 --check
python -B stitches_signal_dense.py "$J" dense last,far,extent,fixed,nearest,one,near19 --check
python -B stitches_signal_condition.py "$J" near19,last 2,3 1 --check
python -B stitches_signal_condition.py "$J" near19,last 4 2 --check
python -B stitches_signal_pay.py "$J" --check
python -B stitches_signal_pay.py "$J" --dense --check
python -B stitches_signal_grade.py "$J" --check
```

The beam checks validate input, solver, target and trace digests. The separate physical checker replays every retained move. To regenerate from scratch in a fresh sibling archive, copy the branch directory, create signal, and install the compiled seek, pair, dense and condition binaries there. Copy branch files nearest629.point, nearest.point, one.points and fixed.point to signal as one.points, nearest.points, near19.points and fixed.points respectively. Omit the check flags and run the paired scan after the first beam has written its input. The original owner and earlier evidence directories must remain available.
