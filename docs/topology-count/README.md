# Counting distinct topologies in a Larch3 DAG

20 December 2026 · Research evaluation · `ogi-phylo` base `c4449d8a`

**Recommendation — implement a native exact counter for a supplied DAG.** Lead with bottom-up determinization, preserving the set of parent nodes that can realize each partial choice. It handled all three production DAGs in the [manuscript](../../../../matsen/hdag-fold-tex/tlf_counting.tex) and gives an exact clade-support table in one reverse pass. Treat the laminar certificate as a potential optimization. The production files contain partial overlaps that the laminar rule alone cannot count.

[Exact counts and evidence](counts.json) · [Research prototype](experiment.py) · [Independent checks](oracle.py) · [Small tests](test_experiment.py)

**Native follow-up.** [B1 and its A1 round trip](../../publication/A1-B1.md) now reproduce both counts and every support row on all three original inputs. This page records the original evaluation.

[A2 and B2](../../publication/A2-B2.md) add a portable counting proof, conditional queries, uniform sampling and exact unions of symbolic refinement families.

[A3 and B3](../../publication/A3-B3.md) count all d5 optima by conflict covers and by a multiset chart, and test clade queries inside optimization and certification.

[A4 and B4](../../publication/A4-B4.md) share one grammar across the complete d5, d7, d8 and d9 families. The reader verifies disjoint alternatives before exact conditional counting, membership and uniform sampling.

[A5 and B5](../../publication/A5-B5.md) factor supplied grammars across larger and correlated regions. The planner also counts refinements under joint required and forbidden clades on d2, d5, d6, d7, d8 and d10.

[A6 and B6](../../publication/A6-B6.md) partition paired conditions into disjoint families, profile exchangeable children, and recover the exact d5, d7 and d8 optimum counts through independent constrained charts.

[A7 and B7](../../publication/A7-B7.md) check both complementary counts at each adaptive split, compare candidate chart sizes with exact tree counts and trace intersections between two d10 decompositions. The d2 and d6 counts cover trees satisfying necessary conditions. Complete optimum counts on those datasets remain open.

[A8 and B8](../../publication/A8-B8.md) count both sides of 4,341 candidate splits, including unions of multistate classes. Intersecting all verified answers gives 19 new clade decisions on d2. The exact d5, d7 and d8 optimum counts are unchanged.

[A9 and B9](../../publication/A9-B9.md) keep a disjoint count through repeated deductions and test all four outcomes of 3,669 pairs. D2 gains eight more common clade decisions. A separate count of the joint pair constraints reduces d2 family 50 to 23 disjoint groups without forcing another individual clade.

[A10 and B10](../../publication/A10-B10.md) reproduce all 27 groups from the earlier pair diagnostic in C++. The new partition preserves exact counts across inherited exclusions, fresh tests and repricing. The d5, d7 and d8 optimum counts still agree with independent scoring.

[A11 and B11](../../publication/A11-B11.md) compare exact intersections of candidate families across schedules. The largest estimated d2 chart shrinks by a factor of 170⅔. On a shared 20-tip d6 subtree, exactly 1/969 of the admissible refinements attain the local minimum with a fixed reference at the stem. The global count keeps all admissible refinements of this subtree.

[A12 and B12](../../publication/A12-B12.md) reduce the d2 candidate count by a factor of 50,081 and the maximum chart by 2.25. For the shared d6 subtree the fixed reference and a relaxed exterior each give 2,027,025 tied trees. The two sets are disjoint. The conditional chart keeps the full vector of root states so both sets can be recovered.

[A13 and B13](../../publication/A13-B13.md) recount the exterior after contracting a subtree and check both factors of the count through a second cut on d6. The conditional optimum upper bound is distinct from the ledger of all surviving candidates. Disjoint partitions by the first present clade reduce the d10 candidate count 904-fold at the hypothetical ceiling 628.

[A14 and B14](../../publication/A14-B14.md) compare route multiplicities and merge partial products with equivalent suffixes. On the optimized DAG, this reduces the largest prefix from 14 states to seven.

[A15 and B15](../../publication/A15-B15.md) verify a [constructive lift](../../publication/B15-lift.md) with one route per display and test [coverage by several suffix products](../../publication/B15-suffix.md). All three supplied counts and all 10,824 pairs of support numerators agree. Exchanging subtrees across root partitions gives further savings in an offline context experiment.

[A16 and B16](../../publication/A16-B16.md) construct [whole-tree acceptance contexts](../../publication/B16-context.md) natively, with an optional reduction by Boolean generators. They reproduce all 10,824 supplied support rows. Synchronizing the d10 display automata reveals splits and mergers of acceptance classes as the grammar grows.

[A17 and B17](../../publication/A17-B17.md) regroup 39,624,968 pairs in the 121-founder d10 grammar into [3,776,325 disjoint rectangles](../../publication/B17-rectangles.md), meeting a binary-rank lower bound at fixed response and named split. Shared sums preserve every named display and its clade supports. The [acceptance study](../../publication/A17-acceptance.md) separately measures which contexts change as new productions enter.

[A18 and B18](../../publication/A18-B18.md) update [shared rectangle products](../../publication/B18-rectangles.md) from an earlier response grammar, computing exact intersection, both differences and physical witnesses. The [paired contact study](../../publication/A18-acceptance.md) uses accepted exterior counts to prioritize gains. The [new d10 grammar](../../publication/A18-pool.md) retains every A17 winner and more than doubles its named family.

## What the tool would count

A request starts with one immutable DAG. A display chooses a root under the unary ancestor (UA) and one target from every slot at every **reached** node. Distinct choices give physical routes. Forget internal labels, mutations, node IDs above the leaves, edge IDs and child order to obtain a rooted, leaf-identified topology. Count each topology once regardless of how many routes realize it. Equivalently, on a fixed set of tips a topology is identified by its set of nontrivial proper clades.

* Keep every distinct tip name. For a graph with no leaf names, require an explicit choice of physical leaf IDs. Counts using those IDs describe positional tips, with no correspondence to another file implied.
* Keep multifurcations as displayed. A three-way split counts as one topology. Counting its binary refinements would be an additional operation.
* Preserve the input's authorized choices. Erasing labels before merging can import combinations that never occurred under a common parent. Shared descendants can be reused without pooling the outgoing slots of different parents.
* The scope is every display of this input. A complete family of [globally optimal topologies](../optimal-topologies/README.md) would require a separate coverage proof. The counter can test the family it receives, regardless of score. It cannot certify missing optima.

## Reproduction on the production files

I used the original protobufs from [Larch](../../../../matsen/larch/data) at `4300de4eda7e0980d485e009985a6b9c5909e878`. All three exact topology counts agree with the manuscript's displayed values to the precision printed. [counts.json](counts.json) includes full integers, file digests, clade-table digests, overlap counts and denominators.

| Input | Tips | Physical nodes incl. UA | Raw routes | Routes after signature folding | Distinct topologies |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full test | 43 | 228 | 818 | 318 | **318** |
| Merged | 3,253 | 6,008 | 4.42678 × 10⁴⁷ | 4.42678 × 10⁴⁷ | **3.87343 × 10⁴⁷** |
| Optimized MADAG | 597 | 34,039 | 1.24597 × 10²¹¹ | 1.11226 × 10¹⁸⁶ | **5.08937 × 10¹⁷⁶** |

The initial count runs directly on physical nodes. In a separate check, I folded nodes bottom up only when their leaf sets and complete per-slot sets of target classes matched. This preserved the topology count and all topology support numerators in every file. It changed route multiplicity. On the optimized file the manuscript's 187-digit route count matches the folded graph. The original graph has **212 digits** of routes. On the full test, folding takes 818 routes down to 318. The native interface should reserve “routes” for the original graph and name any quotient explicitly.

The optimized file has no leaf names. The experiment used 597 distinct node IDs. The parser restored 19 omitted child fields as node zero, two omitted parents on the merged graph as UA zero, and one omitted child on the full test. It validated one connected acyclic structure, one full-span UA slot, identical leaf sets within a slot, pairwise disjoint slots, distinct leaves and no other unary vertices. It ignored mutation payloads and made no clade repairs.

### Which support changes?

Each support is the fraction of routes or distinct topologies containing a given clade. The counts below compare exact integer cross-products before rounding.

| Input | Proper clades | Differing support rows, raw routes vs topology | Largest absolute difference | Differing rows, folded routes vs topology |
| --- | ---: | ---: | ---: | ---: |
| Full test | 44 | 37 | 0.07849 | 0 |
| Merged | 2,235 | 6 | 5/56 | 6 |
| Optimized | 8,545 | 8,545 | 0.33723 | 8,545 |

On the optimized graph the folded comparison reproduces the manuscript's maximum difference of 0.18122, with topology support higher on 6,509 rows and lower on 2,036. The raw comparison instead gives 5,987 higher and 2,558 lower. Choosing the denominator changes the scientific result.

**Independent checks.** A second algorithm used top-down inclusion-exclusion over intersections of same-partition alternatives. It agreed on the three exact totals and all **10,824** topology support numerators. It shares the validated input with the first algorithm. An independent route recurrence also agreed on the raw and folded numerators. Explicit display enumeration confirmed all 818 routes, 318 distinct trees and both support tables for the full test. The tests also cover 200 seeded small DAGs, correlated parent choices, collective containment, partial overlap, malformed slots and all three trees from the d9 pilot.

## Corrections that matter for implementation

The source reviewed is `tlf_counting.tex` at `f6a1cbf` (SHA-256 `bb35cc1f229b8754fff139b6f1de0d9ac48234c50010c34ea07eb185776a0cc6`). The manuscript files are unchanged.

1. **Covering needs a disjunction.** The [theorem statement](../../../../matsen/hdag-fold-tex/tlf_counting.tex#L245) calls (i), (ii) and (iii) equivalent. The [proof](../../../../matsen/hdag-fold-tex/tlf_counting.tex#L629) establishes **(i) iff ((ii) or (iii))**. Let X admit two shapes A and B on one slot and a fixed sibling. Let Y admit only A with that sibling, and Z only B. This is a laminar family. Y and Z cover X together, but neither contains X. In the reverse direction, one strict superset alone covers X while the sum over targets inside X is zero. In a laminar family, first test whether some target contains X. Otherwise sum the sizes of deduplicated maximal targets lying inside X and compare with the size of X. The telescoping count remains valid wherever laminarity is established.
2. **Real partial overlap is observable.** The [purity definition](../../../../matsen/hdag-fold-tex/tlf_counting.tex#L255) conflicts with the [production account](../../../../matsen/hdag-fold-tex/tlf_counting.tex#L467) if “certified” means every family is pure. On the optimized graph, parent 9520, slot 0, targets 6531 and 9521, direct enumeration on four tips gives two trees each, one common, three in union. On the merged graph, parent 2794, slot 0, targets 2795 and 2847 give four and six, two common, eight in union. Both are genuine partial overlaps. Under the exact signature fold I found 314 distinct partially overlapping node pairs, including 201 that occur in a common slot, on the optimized graph. The merged graph has three and one respectively. Record pair universe and folding stage explicitly. The manuscript's 92 + 2,130 + 191 classifications also leave 129 of its 2,542 pairs unaccounted for.
3. **Support equality has weaker conditions than injectivity.** Uniformly duplicating every topology preserves all supports. For an individual clade, equality holds precisely when its indicator and route multiplicity have zero covariance under a uniform draw over topologies. A reverse pass must use an outside multiplier excluding the inside count. Using an already inclusive through-count would multiply twice.
4. **Separate timings and conventions.** The 7.2-second support result in the manuscript refers to a route-based calculation. Its [later deterministic transpose](../../../../matsen/hdag-fold-tex/tlf_counting.tex#L476) computes distinct topology support. The version of the manuscript reviewed here describes two different computations. The other dial and placement experiments were outside this replication.

## Proposed exact algorithm

The useful starting point already exists in [the research language comparison](../atg/reach_policy_language.py#L79) and [the native binary coverage routine](../../src/larch3_coverage.cpp#L153). The experiment groups parent choices by their shared compatibility with each child **before** combining slots.

1. Process leaf sets in increasing size. For one clade, group its physical nodes by the unordered partition of the clade into child leaf sets. Different partitions generate disjoint trees. A leaf has one topology.
2. Within a partition P, a completed child state S denotes all child topologies realized by **exactly** the physical nodes in S. At slot s, project S to the set of parents in P with at least one target in S. Count each child topology once regardless of how many targets match. Sum counts of states with the same projected parent set.
3. Start with the entire parent group and count one. Combine one slot at a time. For a prefix admitting parents A and a child choice admitting parents B, multiply their counts and add to the bucket for A ∩ B. Drop empty intersections. Coalesce equal buckets after **each** slot.
4. A completed bucket is a new state at the parent clade. At the UA, sum accepted topology states once. Evaluate the original all-targets circuit separately for physical routes.
5. For optional support, store sum and product gates. Send one outside unit from the result. At a sum, pass the outside value to each summand. At a product, multiply the outside value by the other factor. Accumulate inside times outside only at completed proper clade states. Intermediate slot prefixes and the UA earn no clade credit. Emit integer numerators and shared exact denominators.

**Why counting is exact.** A topology fixes its child partition and its child topologies. Each child topology determines a unique state and hence a unique set of possible parents. Intersecting those sets keeps exactly the physical parents that can realize every child simultaneously. Equal prefixes may be combined because later compatibility depends only on the remaining possible parents. Induction gives one derivation per topology in this circuit even when the input has partial overlaps. A clade occurs at most once in a realized tree, so the reverse pass counts its incidence once.

**Cost.** For a partition with b physical parents there are at most 2^b − 1 nonempty parent masks. The actual work depends on reachable prefix and child masks, edge incidence, mask width and integer limb sizes. Counting, support and input validation each need memory and work limits. A graph can have a huge number of displays with very few reachable masks. No general polynomial bound follows.

| Raw input | Largest same-partition group | Peak live prefix masks in a group | Completed states excl. UA | Candidate mask products | Median count + topology support |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full test | 2 | 1 | 219 | 2,137 | 0.007 s |
| Merged | 5 | 3 | 5,852 | 9,231 | 0.069 s |
| Optimized | 12 | 14 | 28,421 | 86,563 | 0.525 s |

[Five local CPython runs](../../../ogi-phylo-results/larch3-topology-count.HC6ZZr7x/timing.tsv) used the loaded raw graphs. Parsing and validating the optimized file once took 2.37 seconds. Timings exclude route metrics, the second algorithm and output. Our 28,421 states use physical owners, including the leaves. The manuscript's 28,402 states use a different reduction. Candidate mask products count pairs of grouped masks, including empty intersections and initialization, so they cannot be compared one-for-one with the manuscript's 3.85 billion transitions. This is a feasibility measurement, with no projected C++ runtime.

## Native scope and acceptance criteria

These command forms are available in the research build.

```sh
larch3 count-topologies --source graph.pb --out result
larch3 count-topologies --source unnamed.pb --leaf-identity node-id --support --out result
```

| Milestone | Work and release gate |
| --- | --- |
| 1. Input and semantics | Read the immutable source. Reuse [native zero-default decoding](../../src/native.cpp#L158) and [persistent leaf sets](../../include/larch3/leaf_set.hpp#L45). Verify slot partitions independently of genome scoring. Reject silent [clade repairs](../../src/native.cpp#L461), unknown tip identity, repeated names, mixed leaf universes, condensed tips and non-UA unary nodes in the initial scope. Report identity mode and source digest. |
| 2. Exact counts | Implement sparse owner masks and aggregation for arbitrary arity. Reuse [metered libogi arithmetic](../../src/dag_count_exact.cpp#L57) and preserve [existing physical count semantics](../../include/larch3/dag_count_exact.hpp#L51). Enable the natural-number component and required sources in [the production build](../../cmake/Larch3Production.cmake) when exporting. No new external dependency is indicated. Require exact agreement on all three original inputs, including the 177-digit topology result and 212-digit raw route result. |
| 3. Clade support | Keep the count-only path lightweight. For support, retain or replay the deterministic circuit, using [the RF outside pass](../../src/rf_sampling.cpp#L174) as a structural reference. Match every raw and topology numerator. Report the two denominators separately and use an explicit clade-to-tip mapping. |
| 4. Verification and limits | Cross-check tiny enumerations, the independent signed oracle, artificial high-overlap cases, reordered slots, renamed internal IDs, zero fields and forced hash collisions. Exercise limits on source size, masks, arithmetic limbs, support storage and total work. Return an explicit incomplete status on exhaustion. Publish exact results only for completed quantities. |

The initial tool can produce exact counts without a portable proof format. A later replayable certificate should allow independent reconstruction of target incidence, every projected mask and each complete transition table, including evidence against omissions. The existing [12-tip coverage cap](../../src/larch3_coverage.hpp#L8) applies to a different exhaustive task. The new counter should scale with the supplied DAG and encountered masks.

## Reproduce

From the research repository root with the original Larch checkout, use Python 3.10+ and its standard library for the pinned prototype. The [native campaign driver](../../publication/benchmark-a1-b1.sh) runs without Python.

```sh
set -eu
d=docs/topology-count
out=$(mktemp -d)
python3 -B -m unittest discover -s "$d" -v
python3 -B "$d/experiment.py" "$HOME/matsen/larch/data" "$out/results"
diff -u "$d/counts.json" "$out/results/counts.json"
```

The [generated tables](../../../ogi-phylo-results/larch3-topology-count.HC6ZZr7x/results) contain one row per proper clade. The four tab-separated columns are the hexadecimal leaf mask, distinct topology numerator, raw route numerator and folded route numerator. Bit zero corresponds to the first tip ordered by bytewise name or numeric physical ID. The denominators and table hashes are in [counts.json](counts.json). The [timing harness](../../../ogi-phylo-results/larch3-topology-count.HC6ZZr7x/benchmark.py) accepts the same Larch data directory as its only argument.
