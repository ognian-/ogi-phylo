# B19 · Named exteriors, shared intersections and display demand

22 December 2026 · [Plan](A19-B19-plan.md) · [B18](B18-rectangles.md)

The native experiments operate on supplied languages. All d10 prices include the fixed reference. A count of named 629 trees in a constructed language establishes a lower bound on that family size. It does not exclude score 628 or certify completeness. The display experiments count a different object, the distinct named trees represented by an input DAG.

## What makes a sibling informative?

On M, one predeclared rule found a distinguishing first sibling in **43 of 44 pairs**. On the first enriched panel it found **46 of 48**. For each pair, the experiment supplies the union of possible sibling classes without revealing which side accepts a sibling, either successor or any completion. Build the first physical representative of each class using recursively the lexicographically first child-class pair. Compute the absolute cumulative Fitch price gap after just one join. Maximize this gap, break ties by **least** named sibling multiplicity, then lowest class ID. A hit means there exists an exterior extension accepting exactly one side.

| First-sibling policy | M hits / 44 | First hits / 48 | Wave hits / 48 | M shortest / 44 | First shortest / 48 |
|---|---:|---:|---:|---:|---:|
| Uniform, expected | 24.67 | 28.42 | 28.44 | 6.91 | 9.03 |
| Greatest multiplicity | 19 | 23 | 23 | 17 | 21 |
| Gap, then greatest multiplicity | 31 | 35 | 35 | **22** | **24** |
| Gap, then least multiplicity | **43** | **46** | **46** | 18 | 20 |
| Gap, then ID | 42 | 45 | 45 | 18 | 20 |
| Least multiplicity | 31 | 34 | 34 | 8 | 11 |

“Shortest” requires a shortest **complete** accepting separator beginning with that action. The last two controls were added after seeing M. The [selection protocol](../tests/topology_family/b19_context_protocol.txt) was fixed before the new panel arrived. This is a within-grammar test using a quotient already built from that grammar. It offers no independent evidence of forecasting future edits. The panels share lineages and many interiors. The [selection summary](A19-B19/b19-selection.tsv) and [all pair choices](A19-B19/b19-actions.tsv) expose the denominators and failures.

The useful tie-break depends on the objective. Least multiplicity finds more separating actions. Greatest multiplicity more often reaches a shortest complete proof. Most of the hit-rate improvement is already present in the local price gap. The failures include an M pair with exactly one useful letter among 610 and zero local gap for every choice. On the first panel the two misses have one useful letter each among 9 and 623. A cheap local rule can order tests, but cannot justify dropping untested siblings.

A naive reweighting by the product of the two inside counts would conceal the difficult cases. On M, pair 87372/87373 alone leaves only $5.61 \times 10^{-56}$ of that weight to the other 43 pairs. Of its 7,230 letters, 7,229 separate. Compute the residual by summing the products `inside_a × inside_b` over the remaining rows of the actions table before division. On first and wave this concentration remains within a factor of two. Use span-stratified tests or an explicit distribution of attainable exterior queries when translating these results to search cost.

## Exact quotient and shortest separators

Run `symbolic-topologies --source SOURCE --rectangles GRAMMAR --shared-sides --separators --out DIR`. Replay with `verify-symbolic` and `--result DIR` instead of `--out DIR`. The [native implementation](../src/topology_family_separators.inc) emits two additional artifacts.

* `classes.tsv` contains named span, exact inside multiplicity and child-class pairs. States in each span are partitioned by their complete rows of actions indexed by raw sibling. The destination is the already computed class at the larger parent span or an implicit rejecting sink. Descending order is valid because every step strictly grows the mask. If every pair in a rectangular block is present and all owners have the same acceptance class, that block is constant. Otherwise exact row comparison refines the partition.
* `separators.tsv` records two independently optimized paths for each same-span pair. Row zero records initial classes and prices. A missing parent persists as rejection. Both physical prices continue to accumulate. The last row of each complete path adds the fixed-reference charge. Rejected trees can still have the same score, as in the five-tip [native control](../tests/topology_family/b19_context.cmake).

Inductively two states have equal rows exactly when they accept the same exteriors. A differing row is witnessed by a real sibling subtree and an exterior distinguishing the destinations. Consequently either child can be substituted by another member of its class without changing the parent class. Each projected product is a complete Cartesian rectangle of raw pairs. Select just the pair of canonical child representatives, preserving its actual raw owner. Check that the sum of represented rectangle cardinalities equals the raw product count. The independent A17 compiler groups every raw pair and checks each rectangle separately. On all three [native runs](A19-B19/b19-native.tsv) the complete quotient and every support numerator were byte-identical to the independent compiler. M went from 615,561 states and 46,005,507 raw products to 298,947 classes and 3,917,063 products. The native quotient and witness stage cost 208,532,975 of 7,477,916,403 charged units.

The prefix metric stops at first rejection. The complete metric then charges the shortest path from the survivor to the root. When both destinations survive and differ, add one to the corresponding distance for that parent pair. Equal destinations cannot separate. For multiplicities, each first action contributes its sibling inside count times the number of minimum continuations. Sum these terms over ties. [Independent replay](../tests/topology_family/b19_separators.py) checks the selected actions and emits both exact exterior multiplicities. They count named exteriors for a fixed pair. The separately recorded two inside counts allow weighting by interior multiplicity. Physical gaps are measured on the chosen representatives only.

The [physical ledger](A19-B19/b19-physical.tsv) reproduces the [44 M swaps](../../ogi-phylo-results/larch3-strassen-xxxiii-xxxvii.9PLdy7fy/physical.tsv) byte for byte in the M export. Independent Sankoff replay checks all named trees. M's 1915 and 1916 have one common first sibling, 1918. The successor classes 1925 and 1926 differ. Sibling 391 rejects 1926. The cumulative gap becomes one at this second join, entirely at site 57. A complete separator requires ten joins. In 12 M swaps the first nonzero cumulative gap comes a join after rejection. First and wave each have four pairs needing two steps for rejection and 16 delayed gaps. M's rejected prices consist of 43 trees at 630 and one at 631, counting each experiment separately. Each subsequent panel has 46 at 630 and two at 631.

[Named transport](A19-B19/b19-tracking.tsv) checks the actual named trees by replaying the old interiors and every sibling in the new grammar. All 44 M examples retain their accepted and rejected status on first and wave. All 48 first examples do so on wave. Class IDs are local to a panel.

The [historical transport](A19-B19/b19-history.tsv) distinguishes reuse of a local test from reuse of a whole witness. The same two named interiors as 1915/1916 can be found in J-before, J-after, K and L. The explicit two-step test still separates them there. Only eight of the ten named siblings of M’s shortest complete path are available in either J panel, and nine in K and L. None of M’s 44 full accepted trees belong to the J panels and just one belongs to K and L. All 44 survive in third. The [independent language product](A19-B19/b19-evolution.tsv) proves zero losses along M → first → wave → third. At the last edit one old class splits while 299,782 matched class pairs gain exteriors. Third was checked with the independent A17 compiler. Native separator replay covers M, first and wave.

## Two-sided language updates

Add `--intersection-sums` to [B18 incremental shared rectangles](B18-rectangles.md). A changed split may still embed **every** old child pair. The exact old pair count and the number of distinct mapped hits certify this condition. For such splits sum child intersection counts once per old shared factor, including zero, and evaluate the old disjoint products. For the other splits use only individual marked pairs. Populate persistent sums before the temporary arithmetic checkpoint. The two containment checks and the separate witness walks remain in force.

On the incomparable P→T edit, 31,841,853 embedded matches use 2,998,904 products and 80,662 distinct common factors. A further 2,691,845 matches use direct products. Charged work drops **7.81%**, from 11,710,007,239 to 10,795,431,467. On six edits with no mixed rows the extra bookkeeping costs at most 0.009%. The [seven replayed edits](A19-B19/b19-intersections.tsv) include insertions, deletions, identity and incomparable menus. All compiled target products and supports were checked against fresh full compilations from B18. Address and witness artifacts agree with B18 byte for byte. Independent checks recognize each witness in both source languages and reprice it.

## Observations of a marked tree

Sample a uniform named tree, then one of its 295 proper internal clades uniformly. Compare its span alone, span plus the presence of the historical three-tip anchor `2c00000000000000000000000000`, its child split, its span and sibling span, or its child split and sibling span. The [research auditor](../tests/topology_family/b19_projection.cpp) retains exact integer masses. For each class and fixed mark, child-split weight is the sum of the products of child inside counts. Sibling weight is the sum of sibling inside count times parent outside count. Multiply these two histograms **within each class** and sum over classes before taking absolute differences. The anchor uses separate marked inside and outside counts. All projected distances are bounded by full-tree variation.

When both panels have a single class at a span, each joint histogram is an outer product. Sort by the ratio of target to old mass using exact cross multiplication. The positive part of each row is then a suffix in the other sorted histogram. A monotone sweep computes the exact variation using two running sums. This avoids most Cartesian cells without dropping zero-support cases. The [projection ledger](A19-B19/b19-projections.tsv) reports unreduced numerators with one denominator per row. Cell counts give the union grid extent, including zeros.

On the J expansion only one old class splits while 247,022 gain exteriors. Full-tree TV is 0.01101372. A clade alone reveals 0.00028192. Adding the fixed anchor gives exactly the same distance. The child split gives 0.00032612, the clade with its sibling 0.00054126 and the split with its sibling 0.00057591. Sibling information captures most of the additional movement. Only 10,180,907 of 199,274,034 joint cells need direct evaluation.

On P→T, full-tree TV is 0.530095. Clade and anchored TV coincide at 0.00680236, child split gives 0.00897610, clade with sibling 0.01466570, and split with sibling 0.01680295. Thus the split with sibling sees 2.47 times the movement seen by a clade alone, still only 3.17% of tree TV. A practical next test would retain sibling information selectively where the first projected marginals disagree. In both comparisons the extra fixed anchor changes no sign in the marginal differences. That observation does not establish independence.

The product audit saves [J witnesses](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/context/JA.context.tsv) and [P→T witnesses](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/context/PT.context.tsv). Each uses a common named interior with a full accepting exterior. An equal-context witness uses a class pair with equal old, common and new exterior mass. A directional witness uses a first sibling span unavailable in the other class. Independent recognition in both quotients and Sankoff pricing checked all five named trees. This simple witness finder can miss differences expressed only by later steps. The product counts and the native shortest-path algorithm do not depend on that heuristic.

## Display demand and eviction

Use `count-topologies --source DAG --contexts --generators --stream-suffix --support --out DIR` or replace `--stream-suffix` with `--batch-suffix`. Replay using `verify-count` and `--result DIR`.

The [display compiler](../src/topology_family_contexts.cpp) marks completed Boolean tables needed by a consumer before the inside pass. A multi-owner partition requires every child projection for exterior tests. A demanded parent propagates that requirement to its children. With one owner and no such consumer, graph productivity makes each physical sibling feasibility question true. Only that Boolean materialization can be skipped. Actual arithmetic always visits child classes. Exact Boolean union identities can eliminate redundant tests, since intersection distributes over union. Formal unions never create displayed endpoints or physical routes. The prefix retains a common physical owner through every slot.

In the streaming pass only one arithmetic column is projected at a time. Two alternating prefix arenas and a separate suffix arena allow immediate retirement after use, or retirement every eight slots. Live suffix payload, allocated capacity, sampled frontier payload and total process peak are different quantities. `suffix_before_eviction` is the sum of live suffix bytes over slot boundaries. `suffix_retired_bytes` totals retired payload over partitions. Retiring a row does not release reserved capacity.

| Case | States | Width | Live suffix peak | Immediate byte sum | Batch byte sum | Total work change |
|---|---:|---:|---:|---:|---:|---:|
| Optimized | 13,582 | 7 | 2,688 | 1,437,456 | 1,943,624 | −0.21% |
| Identifying prefix 8 | 329 | 255 | 2,688 | 11,136 | 19,200 | −0.14% |
| Prefix 130 | 781 | 2 | 1,073,280 | 46,866,560 | 50,708,608 | −20.33% |
| Guard 32 | 327 | 1 | 201,264 | 5,945,088 | 6,670,848 | +19.38% |

Immediate retirement reduces the live byte sum but both schedules start with the same suffix peak. Their work counts coincide. On the optimized case overall peak changes by only 384 bytes. The guard regression argues for retaining both implementations. The [display ledger](A19-B19/b19-display.tsv) includes baseline and reversed run orders, build and verification charges, cold recompilation of the one-edge edit and all 10,824 pinned numerators. No incremental display cache is assumed. The 96 seeded controls per schedule include explicit language checks, with separate route multiplicity, malformed, edit and cap-fallback tests.

## Replaying the experiment

Native paths use Larch3, libogi and ckit. The separate test-only projection audit uses C++20 with STL and GMP, like the A17 independent compiler. The Python drivers require assertions enabled. Use a new work directory for a fresh run. They reuse expensive outputs in an existing directory. The pinned inputs include the original A16 pool manifest with absolute source paths and the A18 independent auditor built from `tests/topology_family/a17_accept.cpp`.

```bash
ROOT="$HOME/github/ogi-phylo-results"
A18="$ROOT/larch3-A18-B18.gDtsiCTc"
A19="$ROOT/larch3-A19-B19.eMcgLgLA"
X="$A19/context-replay"
EXE=/absolute/path/to/larch3
T=tests/topology_family
mkdir -p "$X"
python3 -B "$T/b19_display.py" "$EXE" "$X/displays" "$HOME/matsen/larch/data"
python3 -B "$T/b19_intersections.py" "$EXE" "$X/sums" "$A18"
python3 -B "$T/b19_enrichment.py" "$A18/acceptance/audit" "$X" "$A18" "$A19/enrichment"
python3 -B "$T/b19_native.py" "$EXE" "$X" "$A18" "$A19/enrichment" M first wave
python3 -B "$T/b19_separators.py" "$X" "$ROOT" M first wave
python3 -B "$T/b19_history.py" "$X" "$ROOT"
g++ -O3 -std=c++20 "$T/b19_projection.cpp" -lgmpxx -lgmp -o "$X/projection"
python3 -B "$T/b19_projection.py" "$X/projection" "$X" "$ROOT" JA PT
```

The [artifact ledger](A19-B19/b19-native.tsv) pins the raw grammars, emitted classes and separator traces. [Independent expansion results](A19-B19/b19-enrichment.tsv) pin the support tables as well. Charging includes file preparation, parsing and validation. Shared-host elapsed times vary substantially under load. The work figures are implementation counters and do not estimate speedup across unlike operations. The run directory is [context](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/context/).
