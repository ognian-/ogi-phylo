# B15 · Can several continuation products cover another?

[B14 baseline](B14-suffix.md) · [Native results](A15-B15/b15-suffix.tsv) · [Resource stops](A15-B15/b15-suffix-stops.tsv) · [Whole-tree context experiment](A15-B15/b15-suffix-context.tsv)

**Yes. On one synthetic family the largest prefix falls from 65,536 states to one.** On the supplied optimized DAG, union coverage removes only four completed states and 33 arithmetic gates. An additional experiment identifies the next opportunity. When two subtrees can be exchanged in every accepting whole-tree context, they can share a state even across different root partitions. On the optimized DAG this reduces 26,623 states to 13,582. Both experiments preserve all 10,824 clade-support rows on the three historical inputs.

## Native interface

```bash
larch3 count-topologies --source DAG.pb --out new-result --suffix --cover --support
larch3 verify-count --source DAG.pb --result new-result --suffix --cover --support
```

Use the same leaf identity options as [B14](B14-suffix.md). Omit `--support` on both commands for totals alone. The producer counts physical routes separately. The verifier regenerates the canonical calculation including the plan and all reductions. The independent physical-parent [B2 proof](A2-B2.md#portable-counting-proof) remains available with `--proof`. A compressed bit records continuation behavior and cannot establish membership at a particular physical node.

## A criterion for exact union coverage

Fix a partition and order the named slots as in the original counter. Let $P$ be a set of possible physical parents after a prefix. A continuation $u$ specifies one child class for each remaining slot and one incoming address, including the physical ancestor and its slot. Write $W(u)$ for **all parents simultaneously accepting that tuple and address**. A prefix admits $u$ precisely if $P\cap W(u)$ is nonempty.

The largest equivalent prefix is

$$
\overline P=U\setminus\bigcup_{u:\,P\cap W(u)=\varnothing} W(u),
$$

where $U$ is the partition's owner set. This preserves every hit because it includes $P$. It cannot turn a miss into a hit because every owner that would cause one is excluded. Thus two prefixes have equal continuation unions exactly when their closures agree. The existing single-product reduction can still remove covered products after closure. For singleton prefixes it already produces the same representative.

The [native plan](../src/topology_family_suffix_cover.hpp) constructs witnesses backwards. Start with the owners at each incoming address. Prepending a child class intersects each witness with the owners accepting that class. Drop empty intersections. If a witness is a union of other witnesses, its hit bit is their logical OR. Deleting it also preserves every earlier test because intersection distributes over union. Remove duplicates and covered rows as the plan grows. A separate shortcut stops once every owner has a private singleton witness. Extending those witnesses by any earlier allowed children still distinguishes every possible owner set.

The forward pass applies closure before [B14 reduction](../src/topology_family_suffix_internal.hpp). Restricting a union by the next child class preserves equality. At completion only incoming addresses matter. Induction therefore makes these summaries valid for every subsequent projection. Each distinct child tuple follows a deterministic transition and is counted once, including when several physical parents accept it.

The extra plan is optional per partition. At most 65,536 words of witness rows and 786,432 additional planning work units are allowed. Crossing either cap discards the entire partial union plan and uses B14 for that partition. B14 retains its own fallback to ordinary prefix intersections. A hard command limit stops the computation and leaves no result. The nested `suffix.cover` counters include attempted planning work, layers and discarded rows even for capped plans. `expanded` counts closure changes before single-product reduction. It can include additions that the next reduction undoes.

## Measured effects

| Input | Largest prefix, single → union | Completed states | Gates | Work with support |
|---|---:|---:|---:|---:|
| Guard 16 | 65,536 → 1 | 201 → 201 | 590,002 → 233 | 20,865,281 → 343,692 |
| Guard 32 | $2^{32}$ predicted → 1 | — → 393 | — → 457 | capped at 2M → 1,504,749 |
| Identifying siblings, 8 | 255 → 255 | 329 → 329 | 2,650 → 2,650 | 131,823 → 133,326 |
| Prefix 130 | 2 → 2 | 781 → 781 | 1,293 → 1,293 | 8,922,837 → 9,709,268 |
| Full | 1 → 1 | 219 → 219 | 2,091 → 2,091 | 411,501 → 411,501 |
| Merged | 3 → 3 | 5,840 → 5,840 | 6,949 → 6,949 | 10,476,570 → 10,477,445 |
| Optimized | 7 → 7 | 26,627 → 26,623 | 95,236 → 95,203 | 103,174,279 → 103,555,114 |

The 130-slot auxiliary plan hit its local limit. The retained B14 calculation still counted $2^{130}-1$ distinct trees and verified all 260 supports inside ten million units. The optimized DAG used 368,585 units to build union plans with no local stops. The overall 0.37% increase in metered work and the small structural gain support keeping this mode optional. The table files include verification costs, managed memory and single-run elapsed times.

### A family with exponential separation

Take $n$ pairs of binary choices $X_i,Z_i$ on disjoint three-tip slots. Order all $X$ first, then all $Z$, then a final slot with shapes 0, 1 and 2. Two parents accept all binary choices. Their final choices are $\{0,2\}$ and $\{1,2\}$. A further parent for each $i$ requires stars in $X_i,Z_i$ and accepts $\{0,1\}$ at the end. Every parent shares the UA address.

After the $X$ slots, any subset of the $n$ additional parents can survive, and their different $Z_i$ requirements keep their remaining products incomparable. The two unrestricted parents cover every additional product jointly. Union coverage therefore needs only one prefix at every step. The family has exactly $3\cdot4^n$ distinct trees and $(n+8)4^n/2$ routes. The test checks these counts and all support numerators using closed formulas. It also checks the formulas against literal enumeration on small panels, including a 92-owner multiword case.

### An incoming edge can invalidate the merge

Three owners have incoming address sets $\{0,1\},\{1,2\},\{0,2\}$. The first two admit both local shapes, the third only a star. A star and a cherry both reach every address. Delete the edge from address 0 to the first owner, leaving all three owners' own slots unchanged. Only the star can now reach address 0. The quotient expands from one prefix to two, the distinct count falls from six to five, and the previous result fails replay on the edited input.

## A stronger experiment · distinguish by whole-tree acceptance

The [separate Python experiment](../tests/topology_family/b15_suffix_context.py) asks how often a physical address distinction actually changes display in a complete tree. It transfers the [A14 sibling test](strassen-exchange.md#a-shortcut-that-avoids-the-exterior-chart) to a deterministic display grammar with the supplied arities.

Start with the accepting UA state. Visit parent partitions before children. Within one partition scan slots right to left. At a slot, each raw transition takes a left prefix and a child to a new prefix. Its destination already has a label for its possible right continuations. For each child record the partition, slot, original left prefix and destination label. For each left prefix record the mapping from child states to destination labels. Omitted entries reject. Group equal rows. For a completed clade, compare its child signatures across **all** incoming positions, allowing identical signatures even when the subtree root partitions differ.

Every exterior starts with such a transition and continues through the destination. Equality preserves acceptance by induction. A differing entry supplies a separating left prefix and a continuation distinguishing the resulting labels. During read-back the program checks that each accepted pair of classes contains the full Cartesian product of its original rows with a single destination. It then rebuilds the counting circuit, sharing child sums with identical transition columns. Named root partitions remain disjoint, and the reverse pass marks each completed clade once per resulting state.

| Input | Completed states | With root partition kept separate | With full context equivalence | Gates after reconstruction |
|---|---:|---:|---:|---:|
| Full | 219 | 219 | 133 | 2,091 → 2,091 |
| Merged | 5,840 | 5,833 | 5,605 | 6,949 → 6,928 |
| Optimized | 26,623 | 26,321 | **13,582** | 95,203 → **85,416** |

Of the optimized graph's 9,143 named clades, only 2,691 still require multiple states. The maximum is 17. Most of the gain comes from letting different root partitions share a continuation label. The hostile eight-slot input still needs 255 distinguishable states at one clade. This experiment builds the full chart before minimizing it. Native construction cost, incremental invalidation and a compact replay proof remain open. No runtime improvement is inferred from the gate counts.

## Reproduce

Run from the research checkout with a fresh work directory.

```bash
python3 -B tests/topology_family/b15_suffix.py /path/to/larch3 new-work "$HOME/matsen/larch/data"
python3 -B tests/topology_family/b15_suffix_context.py "$HOME/matsen/larch/data" \
  | diff -u publication/A15-B15/b15-suffix-context.tsv -
```

The [native comparison driver](../tests/topology_family/b15_suffix.py) checks historical production counts and every support against the [pinned oracles](../docs/topology-count/counts.json). Its independent truth table keeps complete witness sets and representative raw prefixes on bounded panels. It also exercises duplicate owners, failed budgets, corrupted metadata, incoming-edge edits and 64 additional seeded graphs. The context pilot checks explicit displays on 64 small graphs and verifies the historical support digests. [Archived outputs](../../ogi-phylo-results/larch3-A15-B15.PsYgo0iE/cover/).
