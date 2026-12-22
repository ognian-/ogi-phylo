# B16 · Display equivalence in the whole tree

[Comparison](A16-B16/b16-context.tsv) · [Hard stops](A16-B16/b16-stops.tsv) · [d10 grammars](A16-B16/b16-expansion.tsv) · [Class evolution](A16-B16/b16-evolution.tsv) · [B15](B15-suffix.md)

**A subtree only needs to remember which complete trees can contain it.** On the historical optimized DAG the native compiler reduces 26,623 completed states to 13,582 and 95,203 arithmetic gates to 85,416. All 10,824 historical clade supports and both root counts on every input agree with the pinned oracles. The optimized run costs 14.7% more metered work and 1.6% more managed peak memory than B15. The extra Boolean passes and transition trace make this an optional mode.

The d10 two-founder grammar gives a separate reason to keep the automaton. Acquiring compatible alternatives separates 233 previously interchangeable classes. Repricing then merges old classes on 1,353 spans while growing the displayed family by a factor of 457.8. The same kind of class can gain or lose distinctions as the available exteriors change.

## Native interface

```bash
larch3 count-topologies --source DAG.pb --out new-result --contexts --generators --support
larch3 verify-count --source DAG.pb --result new-result --contexts --generators --support
```

Omit `--generators` on both commands to retain all distinct Boolean rows and group arithmetic columns only by literal owner masks. Omit `--support` for totals alone. As in B15, add `--leaf-identity node-id` only for unlabeled inputs. The command counts distinct rooted, unordered displays with the supplied arities. The physical-route count uses a separate uncompacted calculation. Replaying a context result regenerates its trace, metadata and requested numerators from the input. The [B2 physical proof](A2-B2.md#portable-counting-proof) remains separate under `--proof`.

## Why the merges preserve the named language

The [native construction](../src/topology_family_contexts.cpp) follows the Strassen Campaign XXXII display pilot. It avoids building the full arithmetic chart used by the [B15 minimization experiment](B15-suffix.md#a-stronger-experiment--distinguish-by-whole-tree-acceptance).

1. **Inside feasibility.** For a subtree on span $m$, store the set $Y$ of physical vertices that can display it. For each root partition and slot $j$, let $A_j(Y)$ be the physical owners whose slot accepts at least one vertex of $Y$. Intersect these images across the slots. A common owner realizes the whole tuple. Different partitions represent disjoint named root splits.
2. **Exterior tests.** Begin with the single accepting unary ancestor. A test $T$ at a span lists the physical vertices that a particular exterior can accept. For a hole in slot $j$, intersect $T$ with the owner set and with the other slots' images, then take the union of the surviving owners' choices for $j$. Every such test is realizable because the sibling spans are disjoint. Conversely every whole-tree exterior decomposes into one such parent test and those sibling choices. The two directions hold inductively down the graph. The implementation caches projected Boolean columns, shares left and right intersections across holes and can transpose slot incidence when a hole has many sibling combinations.
3. **Arithmetic.** A completed owner set $Y$ has one bit per test, given by $[Y \cap T \ne \varnothing]$. Equal answer vectors are interchangeable in every whole tree. An unequal bit supplies a separating exterior. After a partial tuple, use the same test with all still-unread slot images intersected into it. These tests decide all continuations of a prefix. Replacing children one at a time by actual representatives preserves acceptance. This also justifies using representatives to construct suffix probes. Every nonempty prefix has some extension because each remaining owner has a nonempty choice in every remaining slot and is reachable from the ancestor.
4. **Counting and support.** Revisit the original partitions and sum all their disjoint named alternatives, including alternatives with equal exterior answers. Multiply only along a common owner. A completed span may share one answer class across several partitions. Mark each proper clade once per resulting state after these sums. A named tree visits a particular span at most once, so the existing reverse derivative gives its support numerator.

### What the generators save

Delete a Boolean row only when it is the union of strictly smaller retained rows. Repeating this operation is sound by transitivity. Slot images and intersection distribute over unions, and hitting a union is the logical OR of hitting its generators. The same reasoning applies to pulled-back exterior tests. Keeping a single larger superset can lose a distinction. A formal union need never occur as the owner set of any one tree. Such unions only support predicate evaluation. They cannot supply a new arithmetic alternative, physical witness or route.

The generators option separately groups child sums when **every** reachable left prefix leads to the same destination signature, including rejected pairs. A surviving representative is always an actual mask. Every constituent child class remains in the emitted transition relation.

## Language check and limits

The tab-separated `contexts.tsv` has four event types. IDs are zero-based. Clades follow increasing numeric descendant masks, followed by a separate unary ancestor. Partitions are ordered lexicographically by slot clades.

| Event | Fields after tag | Meaning |
|---|---|---|
| P | span, arity | Start a root partition with prefix 0 |
| L | child span | Start one ordered slot |
| T | input prefix, child class, output prefix | Accepted pair in this slot. Missing pairs reject |
| M | final prefix, span class | Map the completed partition to the shared span alphabet |

The [independent checker](../tests/topology_family/b16_context.py) constructs a full B15 truth table, minimizes the resulting automaton backwards and verifies the rectangular preimages of its accepted transitions. It reads the native trace and constructs a bijection of local labels, layer by layer. Equal domains check all rejections. Equal destinations under the bijection check all acceptances. The induction begins at named leaves and ends at the unary ancestor. On optimized, this checks 97,862 accepted transitions in both native modes. The checker also rejects a deliberately removed edge. This independent language comparison is a research test. Native verification uses deterministic regeneration.

A planning attempt permits 4,096 physical vertices per clade, 1,024 rows per bucket, at most $2^{20}$ stored rows and $2^{23}$ mask words per arena, and $2^{21}$ trace events. Crossing a cap discards the attempt, releases its scratch and gates, and restarts the complete B15 union counter. A fallback trace contains only `B15`. Context counters record attempted work, while top-level arithmetic counters describe the completed circuit. Hard limits stop without publishing a result. The input determines the fallback decision. Replay rebuilds the plan after any incoming-edge edit.

## Measurements

| Input | Completed states B15 → B16 | Gates B15 → raw → generators | Raw → generator Boolean peak | Work B15 → generators |
|---|---:|---:|---:|---:|
| Full | 219 → 133 | 2,091 → 2,091 → 2,091 | 1 → 1 | 411,501 → 552,192 |
| Merged | 5,840 → 5,605 | 6,949 → 6,929 → 6,928 | 3 → 3 | 10,477,445 → 10,761,315 |
| Optimized | 26,623 → 13,582 | 95,203 → 86,367 → 85,416 | 14 → 8 | 103,555,114 → 118,767,742 |
| Guard 8 | 105 → 87 | 121 → 104 → 104 | 513 → 18 | 93,278 → 105,537 |
| Guard 32 | 393 → 327 | 457 → fallback → 392 | capped → 66 | 1,504,749 → 2,047,466 |
| Prefix 130 | 781 → 781 | 1,293 → fallback → 1,293 | capped → 130 | 9,709,268 → 55,215,978 |

On optimized, the Boolean passes retain 28,182 feasible sets and 16,447 probes with generators, versus 28,421 and 17,115 without. The generated plan costs 13,056,598 units inside, 4,552,621 outside and 4,817,158 to compile arithmetic. It emits a 1,716,360-byte trace. Peak managed memory rises from 108,099,327 bytes in B15 to 109,871,559 bytes. The table files include replay work, memory and single-run elapsed times on a shared machine.

The [original pilot](../../ogi-phylo-results/larch3-strassen-xxxii.VBfCioi4/pilots/display_pilot.py) visited root partitions in input encounter order within a span. It used 86,362 raw gates on optimized. Repeating it with lexicographic split order gives 86,367. The choice of first representative affects literal column equality. Both orders take 85,416 gates after comparing complete transition columns.

### Hostile and edited inputs

* Identifying siblings still require 255 arithmetic prefixes with eight slots, even though eight Boolean generators suffice. Eleven identifying slots trigger the arithmetic cap after partial construction. Restarting B15 gives the expected 2,047 prefixes and 11,264 displays.
* Deleting one incoming edge in the address fixture expands the quotient from 17 to 20 classes while reducing the distinct family from six trees to five. Adding one incoming edge in a separate fixture admits 64 new trees. Stale input, trace, option, counter and support replays fail.
* Guard 16, Guard 32 and Prefix 130 use closed-form checks for the root counts and every support in place of exponential truth tables. The last displays $2^{130}-1$ trees. Both native context commands stop at an eight-million-unit work budget on this input.
* Each mode passes the existing malformed, identity and large-integer controls plus 96 seeded literal product families. One duplicated-star case has a single named tree and four physical routes. A 5,500-owner case exercises the early width cap.

## The d10 family can grow as its automaton shrinks

The [separate cross-check](../tests/topology_family/b16_expansion.py) uses the [two-founder expansion](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/acceptance/donors/pair/). It gives the 297 tips names in mask order and converts each live binary state into disjoint rectangles of allowed child pairs. Left states share a rectangle exactly when their complete right-state sets agree. One physical owner per rectangle retains every pair without introducing forbidden crossings. The test recomputes all support numerators in the source grammar and compares the two native counts and both supports. It then maps each source state to a single display label and verifies that every accepted display pair lifts to the full product of its source classes. This checks both language inclusions.

| Stage | Source states | Source rules | B16 states | B16 gates | Supports checked |
|---|---:|---:|---:|---:|---:|
| Wave 1 | 4,972 | 25,064 | 2,919 | 9,458 | 2,609 |
| Splice | 13,747 | 85,482 | 11,194 | 53,892 | 9,231 |
| Reprice | 14,169 | 125,283 | 9,541 | 49,087 | 9,231 |

The [evolution check](A16-B16/b16-evolution.tsv) synchronizes consecutive display automata on identical named subtrees. It pairs only matching spans and root partitions, using already reachable pairs from each child span. A missing new transition would refute inclusion of the old language. Every old display survived both steps.

* Wave 1 to splice. The 2,919 old classes reach 3,166 new classes. Exactly 233 old classes split, with up to four images each. Another 8,028 classes contain no previous subtree. No new class combines two old classes.
* Splice to reprice. Every old class has one image. Every new class contains some previous subtree. On 1,353 spans a new class combines two to four old classes. This removes 1,653 states and 4,805 gates while the named count grows 457.8-fold.

This suggests a useful incremental experiment. After acquiring new rules, replay old class pairs and refine the spans where old members separate. After repricing, look for newly redundant distinctions. Neither direction is guaranteed by increasing family size. The observed one-sided changes apply to this pair and these stages. The test checks finite score-629 families and does not establish global optimality or completeness.

## Reproduce

Use the native research build, fresh output directories and the historical data path. The second driver takes an existing expansion result directory. Python runs only the external experiments.

```bash
python3 -B tests/topology_family/b16_context.py /path/to/larch3 new-context "$HOME/matsen/larch/data"
python3 -B tests/topology_family/b16_expansion.py /path/to/larch3 new-pair \
  ../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/acceptance/donors/pair
```

[Archived context results](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/context/final/) · [Converted d10 DAGs and traces](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/context/pair/)
