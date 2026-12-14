# What can stored DAG labels tell us about donors?

**Keep one incoming edge with the local construction.** In the d1–d10 same-tree panel, 714 internal nodes have more than one legal tuple of outgoing edges. At 48 of them, some legal tuple was absent from the archived input trees. At 423, some legal pairing of an incoming edge and a tuple was absent. Across 4,138 absent pairings, 3,271 (79%) use an outgoing tuple seen with a different parent. There is substantial room to study how a construction transfers between contexts.

Every counted pairing is **already legal in its final Source**. A completed coherent chart already prices the whole language. The counts motivate how to propose *new* donor edits, or how to order unfinished work. They establish neither a score improvement nor predictive power for stored labels.

## What survives merging

A [native graph](../../include/larch3/graph.hpp#L38) stores a compact genome per node and a clade slot per edge. The [merger](../../src/merge.cpp#L734) identifies an internal node by kind, exact partition of named leaves into child slots and exact genome. A leaf has a sample key with checked genome. The [extension mapper](../../src/dag_fitch_chart_extension.cpp#L121) compares the partitions and uses full genome comparison after a hash match. A leaf cover alone is insufficient. Here 389 partitions have multiple stored genomes, accounting for 848 internal nodes.

[Edge interning](../../src/merge.cpp#L1109) collapses duplicate parent–child arcs, keeping a minimum weight and an occurrence counter. [Snapshot emission](../../src/merge.cpp#L3411) renumbers IDs and writes genome differences. Neither object supplies joint donor counts. For example, two donors choosing \((a,c),(b,d)\) at the same labeled parent leave the same local alternatives and marginal counts as \((a,d),(b,c)\). No function of those marginals can distinguish the histories. An incoming edge also leaves the choices at the other parent slots unknown.

The [chart](../../src/dag_fitch_chart.cpp#L1107) combines one alternative per slot and coalesces equal complete response profiles. [Traceback](../../src/larch3_native_dag_chart.cpp#L51) checks the selected physical parse, freely reassigns states, then verifies the resulting score. One optimal backpointer cannot recover the input donors, and a reoptimized genome may differ from the stored label of the selected node. Use [source edge maps](../../include/larch3/dag_fitch_chart.hpp#L296) for that relation.

## Reproduction and denominators

Run `python3 -B docs/atg/label_audit.py` from the repository root. The [audit](label_audit.py) uses `../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/suite-v2/d*/larch`. It reads `run/LEDGER.jsonl`, starts with the initial Source TREE, follows only accepted `offer-result` records and their `result.selected[*].witness` files, and checks the generation chain against `cold/PLAN.json`. All 98 input trees and ten final Sources passed their SHA-256 checks. All 25,713 distinct final edges agree with the union of mapped input edges. The script checks exact names, consistent incoming genomic paths, full named partitions and concrete labels. It targets this archived schema. A multi-allelic record needs separate treatment because [ordinary merge projection](../../src/merge_projection.hpp#L64) selects the first allele.

For each internal physical node other than UA, let \(P\) be its incoming edges, \(G_j\) its slots and \(C=\prod_j |G_j|\). Count legal outgoing tuples as \(C\) and legal one-parent combinations as \(|P|C\). Count each observed local tuple or pair only once at that node, even when several donors select it. No count is multiplied by the number of descendant derivations. The two right columns report nodes with at least one unobserved tuple or pair. All four columns use the **same nodes with \(C>1\)**. Of the 9,996 internal nodes, 7,700 have one incoming and one outgoing tuple. Another 1,582 have multiple incoming edges but one outgoing tuple. Every combination at those excluded nodes was observed.

| Dataset | Input trees | Nodes with choices | Outgoing seen / legal | With parent seen / legal | Gaps outgoing | Gaps with parent |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11 | 29 | 86 / 89 | 104 / 192 | 2 | 13 |
| d2 | 14 | 88 | 285 / 342 | 360 / 1,052 | 7 | 47 |
| d3 | 11 | 178 | 569 / 626 | 683 / 1,668 | 14 | 116 |
| d4 | 11 | 255 | 740 / 848 | 872 / 2,338 | 12 | 146 |
| d5 | 3 | 14 | 34 / 36 | 34 / 80 | 1 | 11 |
| d6 | 13 | 54 | 159 / 174 | 186 / 373 | 5 | 29 |
| d7 | 9 | 15 | 41 / 41 | 43 / 63 | 0 | 5 |
| d8 | 9 | 6 | 18 / 18 | 18 / 18 | 0 | 0 |
| d9 | 2 | 2 | 4 / 4 | 4 / 6 | 0 | 1 |
| d10 | 15 | 73 | 208 / 261 | 257 / 909 | 7 | 55 |
| **Total** | **98** | **714** | **2,144 / 2,439** | **2,561 / 6,699** | **48** | **423** |

These are endpoint observations conditional on admission. Unchanged, rejected, unrecorded intermediate and never-offered trees are outside the sample. Missing means unseen in these inputs. A selected endpoint need not be a strict improvement. A generic premerged Source without an input trace has unknown historical co-occurrence.

## Does an optimum require an unseen combination?

**No on all ten Sources.** A local star comprises the incoming edge and one outgoing edge per child slot of an internal node. For each Source the script recomputes three exact minima with freely reassigned internal states, unit substitutions and fixed UA reference. The free chart permits all legal combinations. The outgoing chart requires each outgoing tuple to occur in an input. The joint chart requires each star to occur in an input. Supporting input IDs may differ across adjacent stars.

The [sparse profile recurrence](sparse_replay.py) shares the physical parse across all sites. Condition each internal row on its incoming parent. For equal complete response profiles retain the least cost and, on ties, both extrema of the number of unsupported stars. Sum child counts and increment once for an unsupported star. At UA charge the reference edge, then take extrema over all optimal rows. Each unrestricted minimum matches the archived chart. The extrema describe individual optimal parses, without counting derivations or identifying which witness was exported.

| Source | Free TOTAL | Outgoing TOTAL | Joint TOTAL | Min and max unsupported stars in free optima |
|---|---:|---:|---:|---:|
| d1 | 11,870 | 11,870 | 11,870 | 0–7 |
| d2 | 493 | 493 | 493 | 0–28 |
| d3 | 9,364 | 9,364 | 9,364 | 0–60 |
| d4 | 14,229 | 14,229 | 14,229 | 0–73 |
| d5 | 392 | 392 | 392 | 0–11 |
| d6 | 853 | 853 | 853 | 0–15 |
| d7 | 4,247 | 4,247 | 4,247 | 0–1 |
| d8 | 2,217 | 2,217 | 2,217 | 0–0 |
| d9 | 1,770 | 1,770 | 1,770 | 0–0 |
| d10 | 629 | 629 | 629 | 0–21 |
| Hamming union | 59,420 | 59,420 | 59,420 | 0–599 |

d9 has a missing parent combination that no optimum uses. d4 admits both an optimum with full local support and one containing 73 unsupported stars. This suggests an inexpensive tie-break to expose different neutral witnesses. Any later benefit needs a prospective test.

### A dependency across multiple stars

The [Hamming experiment](../../../ogi-phylo-results/startmat-hamming-one.js9vnYuf/REPORT.md) uses exactly the two inputs in [the union plan](../../../ogi-phylo-results/startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/PLAN.json), a historical TREE scoring 59,422 and a graft DAG scoring 59,426. Here support means the star is legal in either input language. For the graft DAG we have no evidence that one concrete donor ever selected it. The script checks the union against [the final Source](../../../ogi-phylo-results/startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/FINAL.json) and its recorded optimum.

**A locally supported 59,420 optimum needs at least two switches between inputs, and two suffice.** Color each star with a supporting input. Count one switch whenever adjacent internal stars use different colors. Their connecting edge must occur in both inputs. UA can choose a supporting color freely and leaves incur no charge. Include the parent's color in the joint chart row and pass the chosen color to every child. Minimizing (TOTAL, switches) lexicographically yields (59,420, 2). The count applies to locally supported optimal parses, with no inference about the historical sequence of moves, distances between switches or number of SPR edits. All scores concern the specified grammar. They establish no global lower bound.

A useful search test is to rank *pairs* of exchanges across shared edges, including locally neutral exchanges, and compare the best scores at budgets of zero, one and two switches. Use this Hamming case as a positive control for dependence across stars. For an already solved union, test the proposed ranking on extensions that add new language.

## A bounded experiment

1. **Collect the tuples before coalescing.** Use sealed [grammar union traces](../GRAMMAR-UNION.md#L31) as the reference. The [writer](../../src/larch3_grammar_union_trace.cpp#L229) already has donor and old-edge projections. For a cheaper path, intern a donor's incoming and outgoing IDs while [adding it](../../src/merge.cpp#L940), then publish the sparse counts only after [successful adoption](../../tools/larch3_shared/owner.py#L335). Remap through the checked extension. Keep donor ID, generation, role, score delta and neutral/strict status. For a DAG donor, count only explicit witnessed parses. Buffer only touched ports and their parents, marking lost or truncated history unknown.
2. **Compare label and opportunity at the same interface.** For one fixed local tuple and incoming edge, keep the four per-site conditional costs \(F_i(s)\) for state \(s\) at that node, including a consistent outside context and charging the incoming edge once. Record the minimizing mask and \(F_i(g_i)-\min_s F_i(s)\) for the historical base \(g_i\). If alternatives elsewhere were minimized independently per site, mark these as relaxed features. For repeated observation classes retain a four-bin count of the *stored* bases over member columns. Equal leaf observations do not imply equal historical internal labels. Cache deviations from the reference histogram and use the exact weight only once.
3. **Propose a missing combination outside the solved menu.** For a neutral donor restricted to its original sibling context, try transplanting its interior into a compatible *new* sibling refinement where its preferred states resolve high penalties at other sites. Also test a different exterior and a control that changes only the interior. Prove coverage and structural validity, check whether the proposed production adds language, and evaluate joint benefit against the current Source and each individual addition. Keep stored-label agreement as a ranking feature only.
4. **Hold out future generations.** Compare per-site costs alone, plus physical labels, plus historical tuple counts, and both together. Shuffle labels within identical partitions and shuffle context assignments preserving edge frequencies. d8 has no missing one-parent combination despite ten multi-genome partitions. d5 has gaps but zero multi-genome partitions. Include both controls. Match candidate and elapsed budgets, measuring new checked whole gains, neutral precursors leading to later gains, incremental chart work and extraction cost. Omit a donor and replay to test necessity.
