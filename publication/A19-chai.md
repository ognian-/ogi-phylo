# A19.1 · A pair of tight partitions recovers a complete tree

22 December 2026 · [Plan](A19-B19-plan.md) · [Earlier projection study](A19-projections.md) · [Inputs](../../ogi-phylo-results/larch3-A19-scope.heWTVg5s/chai/README.md) · [Campaign and protocol](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/chai/protocol.md)

**Native discovery recovered the unique global optimum on every Chai–Housworth instance p2–p11.** At p11 the two partitions in a later exploratory test each give the same floor of 4,093. Together their bridge cuts identify all 2,046 proper internal clades on 2,048 named tips. Only one column moves between the two partitions. This is a result for the specified controls. The d1–d10 ledger is separate.

The earlier native global family comparison reached p2–p3. An [offline pilot](A19-plan/chai-partitions.tsv) reached p11, using 6, 4 and 5 supplied partitions for the three p11 trials. The new path starts from a cold source, preserves the reference equal to t0 **and** a named t0 tip, and covers unrestricted named rooted binary trees. It does not constrain the output to the source grammar. The only source information used by discovery is the observations and reference. No target score, planted mask, tree or optimal DAG enters discovery.

## Predeclared test and successive extensions

First rerun the ordinary bounded chart and grammar verifier on p2 and p3. Then use the same per-command ceilings of 12 billion work units, 1,024 MiB managed memory and 120 seconds on all three primary arms. Import the four base partitions, separately import each recorded pilot set, and discover partitions natively with each of seeds 3771, 3772 and 3773. These cases share observations and ancestry. Treat them as repeatability controls. All [70 outcomes](A19-B19/chai-results.tsv) have a matching full score and exact optimum count one.

The last two columns reflect **later** tests. The native core is the smallest nonempty subset of each original search menu preserving its bridge union. The pivot core comes from a new search with a one-column continuation described below. Triples follow seed order.

| Sample | Tips | Optimum | Base clades | Pilot partitions | Best single native | Native core | Pivot core |
|---|---:|---:|---:|---|---:|---|---|
| p2 | 4 | 5 | 2 | 1,1,1 | 2 | 1,1,1 | 1,1,1 |
| p3 | 8 | 13 | 5 | 3,2,2 | 4 | 2,2,2 | 2,2,2 |
| p4 | 16 | 29 | 13 | 3,3,3 | 8 | 2,2,2 | 2,2,2 |
| p5 | 32 | 61 | 29 | 3,4,2 | 16 | 2,2,2 | 2,2,2 |
| p6 | 64 | 125 | 61 | 6,4,4 | 32 | 2,2,2 | 2,2,2 |
| p7 | 128 | 253 | 125 | 4,5,3 | 64 | 3,2,2 | 2,2,2 |
| p8 | 256 | 509 | 253 | 5,5,5 | 128 | 2,2,2 | 2,2,2 |
| p9 | 512 | 1,021 | 509 | 5,5,4 | 256 | 2,2,2 | 2,2,2 |
| p10 | 1,024 | 2,045 | 1,021 | 5,3,5 | 512 | 2,2,2 | 2,2,2 |
| p11 | 2,048 | 4,093 | 2,045 | 6,4,5 | 1,024 | 3,3,3 | 2,2,2 |

The four base rows already recover all but one clade from p3 onward. They leave one ternary junction. The three [resolution scores](A19-B19/chai-witnesses.tsv) are the optimum and two values one higher throughout p3–p11. The bounded spanning-tree filter recovers the last clade on p3 and p4 alone, excluding 24 of 32 and 2,976 of 2,984 options respectively. At p5–p11 the small residual chart closes the gap. All 30 pilot sets and all 30 fresh searches force the complete hierarchy directly.

## Why the count is global

Let d(B) count distinct terminal strings on columns B, including the fixed reference. Contract zero-change edges in a labeled tree projected onto B. Connecting all terminals costs at least d(B)−1. For a partition into complementary blocks, the two lower bounds add. Across different partitions take a common floor L. If a tree has total L, both sides of **every** such partition must attain equality. The contracted graph for each side then has exactly d(B) vertices, each an observed row, with one substitution on every edge. Its edges form a spanning tree of the row graph at Hamming distance one. Every bridge must appear. Its side away from the reference gives a compulsory named clade. Repeated observations retain distinct names. Overlapping floors are never added.

The [search](../src/topology_family_partition_search.hpp) takes 24 seeded balanced starts, raises the price by steepest single-column moves, and tries pairs on a plateau. It retains each best endpoint and up to one equal neighbor per restart at the highest observed price. A mask cache stores exact projected prices. The [evidence builder](../src/topology_family_partition_choices.hpp) reconstructs each retained block with the existing component and named bridge routines. It interns multiword cuts in bytewise name order. At most 64 admitted offers can be reduced by hitting the providers of every bridge. A greedy cover bounds an exact search with redundant clauses removed, a disjoint-clause lower bound and a 30,000-node cap. Beyond the caps a sufficient cover is retained without claiming minimality. [All primary cores](A19-B19/chai-core.tsv) attained the minimum within their tested menus, independently checked by enumerating every smaller-by-one subset. The [saved masks](A19-B19/chai-masks.tsv) are priced and verified afresh. Losing a block can remove a spanning-option implication even if the bridge union is preserved.

For row graphs up to 16 vertices a fraction-free Laplacian cofactor counts spanning trees. The row norms are less than 16, so the minors fit in signed 64 bits and products and differences fit signed 128. At most 1,024 trees per graph are enumerated, with a cycle test and exact census agreement. Each choice keeps its entire set of cuts. Iteratively eliminate any choice crossing a required clade, and require a compatible partner in each other enumerated block for panels up to 512 total choices. Add the common cuts of surviving options. Larger graphs or counts retain bridge consequences alone. This procedure only asserts necessary conditions.

The [residual solver](../src/topology_family_partitions.cpp) applies the joint whole-alignment multiset chart, including the reference edge, at ceiling L. A positive count at L establishes attainability. Every tree at L satisfies the derived conditions and the chart counts named binary resolutions once. At most 16,384 residual refinements are also scored individually by reversible child insertion and bit-parallel Fitch. It uses the original bridge domain if small enough and otherwise the propagated domain. A physical optimum is written when this explicit pass runs. Larger cases emit the checkable residual plan and count. Disconnection, inconsistent premises, unattained floors and resource stops cannot certify a new optimum. The existing general solver remains available.

## One moving column

Several short p9 and p10 covers differed by a single site. An offline probe then found a p11 partner. This motivated a separate [native pivot arm](A19-B19/chai-pivots.tsv). Keep the original 24 ascents. Scan their co-maximal proposals in order. When a new record for single-offer bridge coverage is encountered, probe equal-price one-column flips, allowing at most 16 additional offers. Stop collecting once one or two proposals already cover all n−2 clades. This saves projection work and still pays for all ascents. The code has no site preference beyond scan order.

All 30 pivot searches and their compact replays closed. At p2 the first partition suffices. At p3 one pair differs by three sites and two pairs by one. All 24 p4–p11 pairs differ only at original site 5. A subsequent [order check](A19-B19/chai-orders.tsv) moved site 5 last or shuffled all columns and rebuilt shuffled cold source trees. All 16 runs again selected that original site. This is a benchmark-specific observation.

The [identity check](A19-B19/chai-identity.tsv) explains the structure. Write the two partitions as (A+s, B) and (A, B+s), with s the moving site. For these 40 cases d(A+s)=d(B+s)=n and d(A)=d(B)=n−1. Consequently on **every** optimum

    c(s) = c(A+s) − c(A) = (n−1) − (n−2) = 1.

The two smaller projections each give zero proper bridge clades. The two larger ones yield n/2 and n/2−1 cuts, sharing exactly the split at s, with n/2 tips away from the reference. For example, p11 seed 3771 uses left masks 0xaccccd2d39 and 0xaccccd2d29. Each determines a different half of the hierarchy and their union fixes the whole tree. A useful next test on unrelated data is to seek pairs whose price differences prove a cheap moving block, then prioritize complementary bridge cuts. This identity requires separate tightness on both partitions. Merely seeing equal scores on partial domains is insufficient.

## Independent checks and replay

The [independent audit](../tests/topology_family/a19_chai_audit.py) matches literal FASTA, reference and names, recovers bridges from breadth-first cuts by edge incidence parity, counts small spanning trees by rational elimination, and enumerates connected edge subsets. It closes the live choices, enumerates residual bipartitions and prices every resolution with four-state Sankoff. It compares rooted and unrooted Newicks after grading. Every native run has canonical verification. Each primary, pivot, compact and permutation Chai result has a physical witness, independently verified and passed through displayed count and verify-count. The separate [pivot receipts](A19-B19/chai-pivot-witnesses.tsv) agree with the original winners. Counting one displayed witness alone would leave completeness open.

The [26 controls](A19-B19/chai-controls.tsv) include distinct reference, duplicate observations, tied stars through 65 tips, all four bases, column 64, disconnected and incomplete projections, incompatible cuts, malformed and stale masks, mutation of floor, clade, option, resolution and sample, and work and memory stops. The graph with 3,456 spanning trees exceeds the enumeration cap and admits no extra inferred cut. Its independent unrestricted solution agrees at score 7 and 11,847 trees.

A separate [label diagnostic](A19-B19/chai-prefix.tsv) streams binary prefixes through projected row restrictions. It tests terminal-separating deletions by low links and independently deletes up to 16 nonterminal separators per graph. At p11 both the 40 templates and the 48 seed-3771 proposals leave 6,138 full labels, 4,094 compulsory by terminal membership or separation. Their induced graph is binary. The three-mask bridge core exceeds the 16,384 prefix cap after 30 completed columns. The core first exceeds this cap on p8. Compact topology certificates can constrain the label graph much less. No label separator supplies a topology cut in the solver.

[Primary metrics](A19-B19/chai-metrics.tsv) include generation, verification, displayed counts and compact replays, plus the two ordinary controls. They total 564 commands, 10,174,075,888 work units, at most 9,384,991 managed bytes, and 167.867 summed native seconds. [Pivot metrics](A19-B19/chai-pivot-metrics.tsv) total 240 commands, 4,376,013,731 units, 9,376,431 peak bytes and 60.737 seconds. [Permutation metrics](A19-B19/chai-order-metrics.tsv) total 64 commands, 2,382,117,702 units, 10,504,309 peak bytes and 54.816 seconds. These times exclude offline checks and reflect a variable shared host. Compare work on matched cases. At p11 across three seeds the pivot producers used 1,168.5 million units versus 2,165.7 million for discovery without pivots. Repricing their compact cores used 254.8 versus 280.6 million. Timings are excluded from the deterministic hashes.

The native command accepts 2–64 original concrete columns and at most 32 per block. Use a fresh output directory and choose an optional pivot search or a supplied mask file. The latter is a tab-separated left_hex and right_hex header, followed by complementary lowercase 0x masks with bit zero for the first site. Use the same input and flags for verification.

```bash
scope=../ogi-phylo-results/larch3-A19-scope.heWTVg5s
work=$(mktemp -d)
args=(--source "$scope/chai/p11/founder.pb" --equal-partitions --pivot-partitions --seed 3771)
"$tool" optimal-topologies "${args[@]}" --out "$work/proof"
"$tool" verify-topologies "${args[@]}" --result "$work/proof"

# Offline full panel, then optional order and identity controls
tests/topology_family/a19_chai.sh "$tool" "$scope" "$work/panel"
tests/topology_family/a19_chai_order.sh "$tool" "$scope" "$work/panel"
```

The [primary manifest](A19-B19/chai.sha256) binds the stable summaries and 1,850 raw files through artifacts.sha256. The [order manifest](A19-B19/chai-orders.sha256) covers another 160 files and both order summaries. The [archive](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/chai/) retains staged binaries and hashes, development controls, protocol, full results and timings. The Python drivers and independent checks are offline research tools. The native feature is opt-in and requires no new library.

Both drivers completed a fresh regeneration using the pivot-capable binary for every arm. The [primary replay log](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/chai/reproduction.log) and [order replay log](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/chai/reproduction-orders.log) match every stable digest. The p11 example above also reproduced its receipt with default resource limits.
