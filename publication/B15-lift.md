# B15 · One lifted route per displayed topology

[Research question](strassen-A14-A15.md) · [Native implementation](../src/topology_family_lift.cpp) · [Measurements](A15-B15/b15-lift.tsv) · [Local multiplicities](A15-B15/b15-lift-local.tsv) · [Independent replay](../tests/topology_family/b15_lift.py)

**On all three reference DAGs, a smaller set of productions suffices to realize each distinct topology exactly once.** The new counter constructs that grammar, verifies that every production can be used through a real physical parent, and checks the equality of the two display languages. It recovers the [reference counts](../docs/topology-count/counts.json) and all 10,824 pairs of support numerators. The scope is the rooted unordered displays of a supplied DAG, retaining its actual arities and tip identities. Optimality and coverage beyond the supplied DAG require separate proofs.

## Run and replay

```bash
larch3 count-topologies --source input.pb --lift --support --out counted
larch3 verify-count --source input.pb --lift --support --result counted
```

Use a new output directory. Add `--leaf-identity node-id` to both commands for the nameless optimized DAG. Omit `--support` on both for just the counts and the grammar. The solver runs in native C++. A successful lift sets `lift.verified` in `RESULT.json`. Replay regenerates the canonical artifacts from the same source and options and compares their bytes.

## Construction and checks

Use a distinct partition for each named clade and ordered list of child spans, ordering the slots by their tip masks. Within a partition, each physical node is a product of its available child sets. Build the new grammar $H$ bottom up alongside the physical grammar $G$.

1. Mark each completed state of $H$ with a nonempty set of physical **owners**, each able to realize every subtree at that state. Project each child state onto the physical parents at one slot that accept any of its owners. Group equal, nonempty projections into one list of alternatives.
2. Select one list per slot. Intersect their parent sets. If nonempty, emit one production with these lists and the intersection as owners. A single physical parent now serves every combination in this product. A leaf uses the empty product. All child lists are shared by exact equality, including across different partitions.
3. Recheck every owner's partition and every child against the original physical edges. Starting at the universal ancestor (UA), take any permitted owner at each visited child. Induction lifts a complete route of $H$ to one of $G$. No outside choice can force a different owner halfway through the slots of one production.

For two grammars let $K(A,B)=\sum_T m_A(T)m_B(T)$ count pairs of routes with the same display, and $R_A=\sum_T m_A(T)$ count all routes. Compute matching route pairs within identical partitions. Multiply the aligned slot sums of matching child pairs. The native checker verifies both equalities **at every node**, summing over the other grammar's nodes of the same partition.

* $K(H,H)=R_H$ proves unambiguity since $m_H(T)(m_H(T)-1)$ is nonnegative. At completed child partitions, different lifted states therefore have zero intersection and only matching IDs need to be visited in a self comparison.
* $K(G,H)=R_G$ then proves coverage since each physical route contributes at most one pair. This equality alone cannot reject an extra tree in $H$. For example, allowing only combinations 00 and 11 in $G$ and independently allowing either choice at both slots in $H$ passes both equalities. The owner check rejects 01 and 10.

The distinct circuit sums each shared list once, multiplies within productions and accumulates the reverse contributions of every use before descending a shared gate. Its root must agree with the synchronized self count. A mark at a proper internal clade occurs once on each display containing it. The physical circuit separately supplies raw route counts and supports.

### Reading the artifacts

* In `lift.tsv`, states are numbered from zero in construction order, with the UA last. Clade IDs rank distinct tip masks in increasing numeric order. Owners are zero-based node positions in the input reader's bottom-up order. The [replay script](../tests/topology_family/b15_lift.py) reconstructs the mapping to physical IDs from wire edges. A leaf has `-` for slots. Otherwise `|` separates slots, `id=a,b,...` defines a list of child states at first use and later slots reuse `id`.
* The last row of `lift-check.tsv` records $R_G,R_H,K(H,H),K(G,H)$ at the UA. Other rows give local counts on the independent cuts below. The native replay checks deterministic regeneration. The research driver also reads the emitted grammar, checks its owners, and independently counts routes, synchronized pairs and supports.
* The default `--tuple-limit 1000000` caps the input node count, attempted products, logical edges, and each pair chart's combined node and matched-child tuples separately. A partition with over 64 physical owners also exceeds this compiler's capacity. On such a stop, both TSVs carry a fallback reason, `lift.verified` is false and the exact suffix counter takes over. The work already spent is charged. Hard work, memory, limb or deadline limits can still prevent completion and publication.

## Size and cost

| Input | Physical → lifted nodes | Physical → logical edges | Slot references | Lists | Child IDs stored | Physical → lifted circuit gates |
|---|---:|---:|---:|---:|---:|---:|
| Full | 228 → 220 | 2,308 → 2,268 | 2,137 | 150 | 262 | 2,091 → 2,072 |
| Merged | 6,008 → 5,861 | 9,915 → 9,566 | 9,272 | 5,627 | 5,902 | 6,950 → 6,939 |
| Optimized | 34,039 → 29,499 | 135,971 → 183,298 | 90,310 | 14,816 | 42,097 | 116,385 → 88,689 |

The optimized graph has **more logical edges**. Sharing the lists cuts the number of additions and brings the total below even the 95,236 gates in the [B14 suffix circuit](A14-B14/b14-suffix.tsv). The price is extra work for construction and verification. On optimized with support, producing the lift takes approximately 121 million metered units against 104 million for direct counting. Its two artifacts occupy 1,554,592 bytes. Native rechecking reconstructs the grammar. Use these single-run timings and counters as diagnostics.

Wide overlapping products can grow exponentially. On the prefix-8 fixture, 57 physical nodes become 304, and with distinct incoming addresses 90 become 1,353. Prefix-16 hits the logical edge cap and prefix-130 the physical owner width. Both fallback counts and all support rows agree with the analytic values. On a four-slot address control, adding just one incoming edge increases the distinct count from 32 to 36. The previous result fails replay on that input.

## Local ambiguity

Cut a child clade when **every** incoming slot selecting that clade accepts **every** physical root at the clade. Conditional on occurrence, any interior can be substituted through any such edge. The lift verifies this condition for its own lists too. Clip each cut slot to one marker and count local displays rooted at each nontrivial cut clade, including the full span. Clipping preserves unambiguity in $H$. Two routes with equal clipped displays could be completed by identical subtrees at every marker. This would contradict the synchronized row checks.

For one clipped region, compute the physical route count $R$, the lifted count $D$ and the physical ordered pair count $M_2$. Then

$$
M_2-R-2(R-D)=\sum_{T:m(T)>0}(m(T)-1)(m(T)-2).
$$

A positive value proves some local display has at least three routes. Otherwise the maximum is two if $R>D$ and one if $R=D$. This test uses an already verified $D$. It classifies local ambiguity without computing a third moment.

| Input | Internal cuts | Present in every display | Max 1 | Max 2 | Max ≥3 |
|---|---:|---:|---:|---:|---:|
| Full | 10 | 8 | 9 | 0 | 1 |
| Merged | 1,994 | 1,513 | 1,993 | 1 | 0 |
| Optimized | 3,784 | 1 | 1,033 | 209 | 2,542 |

Only the full span is compulsory among optimized internal cuts. Optional cuts can be mutually exclusive and the local counts cannot generally be multiplied. A separate exact DP tracks the vector of physical route multiplicities at each local partition, saturating each coordinate at three while counting how many displays attain it. It independently verifies all native classifications. In 419 optimized regions **every** local display already has three or more physical routes. In 1,506 regions all three multiplicity bins occur.

### What disappears under signature folding?

The [B14 fold](B14-moments.md) merges nodes with identical child sets in every slot after recursively folding the children. The research driver first holds the original cuts fixed. Every local distinct count must remain unchanged, and route counts and pair counts can only decrease. Then it recomputes which clades are freely substitutable in the smaller graph. This changes the local questions because more subtrees may become markers.

| Optimized | Cuts | Max 1 | Max 2 | Max ≥3 | Every display has ≥3 | All three bins present |
|---|---:|---:|---:|---:|---:|---:|
| Original | 3,784 | 1,033 | 209 | 2,542 | 419 | 1,506 |
| Folded, fixed cuts | 3,784 | 1,584 | 259 | 1,941 | 0 | 1,939 |
| Folded, recomputed cuts | 5,471 | 2,871 | 350 | 2,250 | 0 | 2,248 |

Folding unlocks 1,687 more internal cuts. The largest clipped distinct count falls from 570 to 556 bits. Even after this additional factorization, almost every region with a high multiplicity witness also contains displays with exactly one and exactly two routes. A useful next test would condition **within** a region on shared incoming addresses, then split the few remaining high multiplicities by the first slot that distinguishes their owners. Any such refinement must preserve the choice of one owner across all slots. The prefix controls show why an explicit expansion of every distinguishing product can be too expensive.

## Reproduce

```bash
python3 -B tests/topology_family/b15_lift.py /path/to/larch3 NEW_DIR "$HOME/matsen/larch/data"
cmp NEW_DIR/local-summary.tsv publication/A15-B15/b15-lift-local.tsv
```

The optional data directory selects the three pinned cases in addition to the generated controls. The 304 control invocations include 64 seeded comparisons with explicit display sets, malformed graphs, stale inputs, artifact mutations, a hard work stop and caps at different construction stages. The driver saves per-region integers in `local.tsv` and reports a SHA-256 digest of the ordered data rows of each group. `lift.tsv` in the work directory is the resource table. Each case subdirectory holds its own native grammar and replay artifacts.
