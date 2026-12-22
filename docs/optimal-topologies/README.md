# All globally optimal topologies in Larch3

20 December 2026 · Research evaluation against [R21](../../publication/R21.md) at `c4449d8a`

**Recommendation — start a separate research lineage.** The one-edge method works on d9 once we strengthen the proofs of which clades are compulsory. It gives [a complete topology DAG](results/d9.json) with **three binary trees at 1,770**. Two different scaling problems remain. We need to reduce the search before constructing the DAG, and we need to represent families that are too large to list even as child pairs. The second problem is already provable on d5.

**Native follow-up.** [A1 and B1](../../publication/A1-B1.md) now reproduce this result from the original founder, replay the complete family and count its projected topologies in the research build. The public branch and release commands are unchanged. This page records the original evaluation.

[A2 and B2](../../publication/A2-B2.md) recover all 162 optima on d8, prove the 17 shared clades on d9 before final enumeration and count certified subsets on d7 and d5.

[A3 and B3](../../publication/A3-B3.md) complete d7 with a 21,870-tree DAG and d5 with two symbolic hierarchies. They also identify necessary clades for any improvement on d10.

[A4 and B4](../../publication/A4-B4.md) prove 64 required d7 clades with native repacking. They verify the d7 and d8 families by scoring six unresolved hierarchies each and identify six clades forbidden by the d10 improvement hypothesis.

[A5 and B5](../../publication/A5-B5.md) build optimal grammars directly in the chart. The d7 run preserves all 21,870 trees with 62% less metered work. Joint conditional bounds require 15 clades and forbid nine for a d10 improvement.

[A6 and B6](../../publication/A6-B6.md) enforce forbidden clades in both charts and reuse verified plans. Paired probes rule out two more clades for a d10 improvement. Fourteen conditional families remain open at 628.

[A7 and B7](../../publication/A7-B7.md) reprice each conditional hierarchy and split the largest remaining charts. Two independent bounds eliminate all three known losing families on d7 and d8. The d6 run identifies four large junctions where all available binary questions are settled.

[A8 and B8](../../publication/A8-B8.md) exclude all four stalled d6 families using triangle inequalities. Pricing both sides of clade questions halves the largest d2 chart and removes 70% of the remaining d10 candidates for score 628. The d10 interval remains 628–629.

[A9 and B9](../../publication/A9-B9.md) intersect forced clade decisions, recount and repeat. Conditional pairs shrink the largest d2 chart by a further factor of 7.5 across the panel. Repricing closes d10 families 160 and 289, leaving 123 open families at 628. The d10 interval remains 628–629.

[A10 and B10](../../publication/A10-B10.md) carry the joint exclusions into a native disjoint partition. This yields six more required d2 clades and a 36-fold smaller maximum chart. Testing both answers at one site excludes d10 families 154 and 158. The interval stays at 628–629.

[A11 and B11](../../publication/A11-B11.md) resume each surviving A10 box directly. Testing every pair in two d2 boxes establishes two more shared clade decisions. On d10, testing 525/2 first closes three families at 628. Early stopping preserves the fixed run's survivors using 11% less work. The interval stays at 628–629.

[A12 and B12](../../publication/A12-B12.md) prove three new shared d2 decisions by targeting the last counterexamples. On d6, 45 of 50 subtree responses minimize cost for at least one parent sequence. This bounds the number of global optima by 11.2011% of the surviving candidate count. On d10, balanced order removes 53.64% of candidates in two tests per target. Promoting both historical questions removes 0.06% over the same prefix. The final families coincide and the interval stays at 628–629.

[A13 and B13](../../publication/A13-B13.md) preserve tied Fitch response grammars and couple them to the adjoining hierarchy. On d6, at most 0.007992% of the candidates can be globally optimal. On d2, a pair sweep proves four further clade decisions. On d10, joint absence cuts leave 0.1106% of the conditional candidates. The interval stays at 628–629.

[A14 and B14](../../publication/A14-B14.md) filter disjoint interiors on d6 and identify common regional requirements on d2. They also build the finite seven-founder d10 grammar and test which named subtrees can be exchanged freely.

[A15 and B15](../../publication/A15-B15.md) use shared one-change splits on d6 and exact exterior contractions on d2. The respective upper bounds on the number of global optima fall by factors of 152,992,464 and 189,270 from A14. An [expanded d10 grammar](../../publication/A15-founders.md) contains 4.978072476 × 10¹⁰⁰ named trees at 629. The global interval remains 628–629.

[A16 and B16](../../publication/A16-B16.md) tighten the d6 optimum-count upper to 4.211516 × 10⁷² and the d2 lower to 5.700090 × 10⁵⁸. A [121-founder grammar](../../publication/A16-pool.md) certifies a finite family of 1.276999 × 10¹²² named score-629 trees on d10. The global score interval is 628–629.

[A17 and B17](../../publication/A17-B17.md) tighten the native optimum-count upper bounds on [d2](../../publication/A17-d2.md) and [d6](../../publication/A17-capacity.md) to 8.566979 × 10¹⁷⁵ and 1.569362 × 10⁷². The [joint d10 grammar](../../publication/A17-expansion.md) reaches 1.643694 × 10¹²² named trees at 629. No single rooted NNI on these trees scores 628. The [unrestricted interval](../../publication/A17-transfer.md) remains 628–629. [Retention experiments](../../publication/T17-retention.md) measure how strongly a stored split can matter later.

[A18 and B18](../../publication/A18-B18.md) verify optimum-count upper bounds of 2.450767 × 10¹⁶¹ on [d2](../../publication/A18-d2.md) and 5.623048 × 10⁶⁹ on [d6](../../publication/A18-capacity.md). The [larger d10 grammar](../../publication/A18-pool.md) contains 3.353064 × 10¹²² named trees at 629. The [signed multistate ledger](../../publication/A18-transfer.md) reduces potential score-628 candidates by a factor of 11.22. The [storage experiment](../../publication/T18-memory.md) carries score-saving productions through moving plateaus.

## Exactly what gets counted

The supplied `partitioned-parsimony` package keeps the **leaf names**. “Unlabeled” applies to internal vertices. We count unordered rooted binary topologies, once per distinct set of named clades. Swapping the two children or choosing another optimal ancestral assignment adds nothing. Identical sequences under different names remain distinct leaves. Forgetting the leaf names would define a different output.

Larch3 scores every edge, including the edge from its fixed unary ancestor (UA) to the free root. To use the package, add a separate reference tip first, solve in unrooted mode, then orient away from that tip. Strip the synthetic tip and drawing wrapper from the output while keeping the attachment cost. This gives a bijection with the intended rooted trees. Keep all original named tips, even when they match the UA. See [native UA handling](../../src/topology_certify_attainment.cpp#L118) and [the final chart merge](../../src/topology_certify_refinement.cpp#L395).

A small test exposes the distinction. Three named leaves with state `1` cost zero without an anchor, **one** with a UA in state `0`, and **two** with the package's `--root 0`, which fixes the branching vertex. The last option changes the problem.

We assume unit changes, unambiguous columns and a single topology shared by all columns. The deliverable is a topology family and its total minimum. A user who needs an ancestral assignment can obtain one by rescoring a selected tree.

## What the archive contributes

* **Proof of a split.** Orient a two-state pattern away from the reference. If its support A is missing as a clade, gathering A into one subtree saves at least its multiplicity W. The package bounds harm to all other sites by L using a common rearrangement. Only **W > L** forces A in every optimum. The unrooted rows `00, 01, 10, 11` give two tied splits at equality.
* **One edge per region.** The compulsory sets are nested or disjoint. Treat immediate subclades and uncovered leaves as units. For a fixed subtree and site, the cost conditional on the outside parent state x is the internal minimum plus one if x is outside the root's Fitch set. The joining edge makes that formula exact.
* **One joint profile per candidate topology.** For each nonempty subset of units, store the minimum cost for each attainable vector of live Fitch sets. Intersect sets on a merge, or take the union and pay the site weight on an empty intersection. Once every exterior observation is the reference at a site, pay its final attachment and retire it. Add topology-independent costs exactly once. Optimizing each site on a separate tree gives only a lower bound.
* **All ties.** Keep every minimizing child pair for the same subset and profile. At the top include every minimum after charging the UA. A second pass can regenerate just the choices reachable from the optimal root. One node offers a choice of pairs, and both children of the selected pair are used. Merging solely by descendant set can combine incompatible choices. Canonical unordered splits and a deterministic profile per tree make the alternatives disjoint. With one per leaf, the count at a node is the sum over its pairs of the product of child counts.

All ten [supplied tests](../../../ogi-phylo-results/larch3-optimal-topologies.SUvFjYYZ/tests.log) passed, including 120 exhaustive comparisons. On the eight-tip example I reproduced score 19, six trees and 23 nodes with 65 table entries versus 2,799 in the flat search. The key decision is local cost 11 with no attachment cost versus 10 plus two. The 14-tip example returned 3,010,770 trees in 294 nodes at score four.

## The d9 experiment

[Inputs and plan](results/plans.tsv) · [Proof rounds and score histogram](results/d9-audit.json) · [DAG](results/d9.json) · [All three Newicks](results/d9.nwk)

**Why the score proof alone is insufficient.** [The usual certification cutoff](../../src/larch3_topology_certify.cpp#L542) is the witness score U minus one. The [R21 d9 proof](../../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d9/solution/certificate/proof.txt) used 12 split records at 1,769. Nine had an omission floor of exactly 1,770. That suffices to rule out an improvement. It leaves equality possible. Reusing the 2,025-refinement search as a coverage proof would be unjustified.

**What I changed.** I used the verified R21 witness to set U = 1,770 and supplied a stronger hierarchy to the package's original direct region solver. [The experiment](evaluate.py) derives it from the observations and U. It does not import clades from the witness topology. The audit separates these omission proofs from the package's exchange certificates.

1. For the current hierarchy, compute a lower bound independently per site. For a region entered from state x, consider each palette S containing x. The connected skeleton down to the child stems needs at least `|S| - 1` changes. Add, for each child, its minimum conditional cost over states in S. The stems belong to the children, so these costs are disjoint. Minimize over palettes and evaluate the top at the reference. A leaf pays mismatch. Unobserved states can be mapped to the reference without increasing cost.
2. Sum the weighted floors and constant costs to get B. Take the unforced binary patterns still at floor one. Connect two supports if they overlap and neither contains the other. Any tree omits a vertex cover of this graph, and each omitted pattern costs at least its weight above B.
3. For each vertex v, omission costs at least **B + weight(v) + minimum weighted cover of the graph without v**. Compute cover costs recursively by selecting one vertex or all its neighbors. Impose v only if this bound **exceeds U**. Repeat until stable. The strict comparison protects every tie.

| Required on entry | Widest region | B | Cover | Combined floor | Newly required |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 20 | 1,582 | 167 | 1,749 | 5 |
| 5 | 12 | 1,707 | 49 | 1,756 | 1 |
| 6 | 9 | 1,724 | 37 | 1,761 | 5 |
| 11 | 4 | 1,764 | 1 | 1,765 | 0 |

Starting from no clades proves that every tree scoring at most 1,770 is covered. Starting from the package's four strict exchange clades gives the same 11. Two final exclusions clear U by just one. The combined floor 1,765 alone does not close the score. The exact search does.

The hierarchy has 12 regions. Three have three children, two have four, and the rest are binary. There are exactly **3³ × 15² = 6,075** refinements. The package computed 203 table entries and at most 25 local profiles. The maximum boundary grew from 28 to 65 compressed columns even as the arity fell from 13 to four. This is why the planner should report both widths and the realized profile counts.

In a single direct-mode comparison with a 1 GiB address-space cap and a 60-second timeout, the [stock run](../../../ogi-phylo-results/larch3-optimal-topologies.SUvFjYYZ/original-direct.log) ran out of memory after 42 seconds. [The stronger plan](../../../ogi-phylo-results/larch3-optimal-topologies.SUvFjYYZ/extended-direct.log) finished in 2.07 seconds with peak RSS about 31 MiB, including omission testing. Both used the same loaded rows. These are local observations excluding input extraction and independent checking.

**Cross-check.** [An independent enumerator](oracle.py) inserts each immediate child block on every edge or above the local root. It evaluated all 6,075 distinct resolutions by four-state Sankoff on all 15,584 original columns, combining only identical literal columns. It uses no Fitch profiles, site retirement or archive traceback. It recovered exactly the same named clade sets. Three trees scored 1,770, nine scored 1,771 and 15 scored 1,772 **within the hierarchy**. Only coverage at or below U is proved outside this enumeration.

**What actually varies.** Let C be the same 18-tip subtree in all three trees. R is `reference_sequence` and S is `unambiguous_root_seq`. Both are real named leaves matching the reference.

| First pair joined | Result |
| --- | --- |
| R and S | `(C,(R,S))` |
| C and R | `((C,R),S)` |
| C and S | `((C,S),R)` |

The normalized DAG has **41 nodes and 23 child pairs**. Its 20 leaf names are in bit order in `mask_order`. The top has three alternatives. All other internal nodes have one. The three trees resolve the single top trifurcation of the R21 witness. If normalized multifurcations are admitted, that trifurcation adds exactly one more optimum. Every binary refinement of an optimal polytomy is optimal by copying its state. Degree four would give at least 15 resolutions and two trifurcations at least nine. The only possible single trifurcation is the contraction shared by these three trees.

## Feasibility across d1–d10

These are the package's original exchange-only plans on the [ten founders](../../publication/benchmark-r20-release.tsv), before any additional forcing. The two pattern widths are separate maxima and can occur in different regions. The last column is the largest group of immediate child blocks after contracting zero-change internal edges of one R21 witness. The [full table](results/plans.tsv) gives exact resolution counts for those witnesses.

| Case | Names | R21 lower–tree | Forced | Max children | Local patterns | Boundary patterns | Witness group |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| d1 | 244 | 11,036–11,870 | 9 | 235 | 2,768 | 24 | 6 |
| d2 | 195 | 493–493 | 5 | 189 | 164 | 0 | 10 |
| d3 | 794 | 8,019–9,364 | 1 | 793 | 2,204 | 1 | 42 |
| d4 | 1,023 | 11,061–14,227 | 2 | 1,020 | 1,402 | 1 | 23 |
| d5 | 197 | 392–392 | 39 | 118 | 37 | 1 | 31 |
| d6 | 135 | 853–853 | 12 | 120 | 252 | 2 | 9 |
| d7 | 105 | 4,247–4,247 | 8 | 96 | 860 | 6 | 4 |
| d8 | 51 | 2,217–2,217 | 7 | 43 | 334 | 30 | 3 |
| d9 | 20 | 1,770–1,770 | 4 | 13 | 109 | 28 | 3 |
| d10 | 297 | 628–629 | 8 | 288 | 172 | 0 | 17 |

**Search size.** A b-child region allocates 2^b subset slots in the reference implementation and direct search considers order 3^b splits before multiplying by profile populations. Even d8 has 2^43 slots. Theoretical profile counts grow up to 3^k for k binary patterns and 15^k for four-state patterns. A small outgoing boundary can hide a very large local table.

The package accelerates selected equal-rank, profile and cost groups with Walsh–Hadamard transforms. Filtering XOR outputs by the required population count enforces disjointness. Its dense path caps varying bits at 20 and region width at 62. This optimization helps only some products. Prove a decomposition and measure group sizes before implementing it natively.

**Output size.** Even a hypothetical instant optimizer faces a separate problem on d5. The certified 392 witness has a [group at node 129](../../../ogi-phylo-results/larch3-optimal-topologies.SUvFjYYZ/resolution/output/components.tsv) with **31 child blocks spanning 40 names**. Every rooted binary arrangement of those blocks can copy the common internal state and attain 392.

* In the archive's explicit representation every node has a fixed descendant set. Every nonempty subset of those blocks occurs as a clade in some optimum. This one group alone requires at least **2,147,483,647 distinct sets**.
* Every unordered split of every such subset is possible. Assign each block to left, right or outside, exclude empty sides and divide by two. This gives `(3^31 - 2 × 2^31 + 1) / 2` = **308,834,550,658,326 child pairs**. At eight bytes per pair, the pair array alone would occupy 2.47 PB.
* Multiplying `(2b − 3)!!` over the contracted groups of this witness gives about **2.58 × 10^119** distinct optimal binary trees. This is a lower bound on the full family. The same calculation gives at least 405 on d7 and nine on d8. For d1, d3, d4 and d10 it establishes families feasible at the current upper bound only.

This obstruction applies specifically to listing all alternatives with fixed descendant sets. A symbolic node meaning “all binary refinements of these disjoint blocks” can represent the d5 group in linear space. Its count is `(2b − 3)!!` times the product of child counts. A proof must establish that all expansions are valid in their exterior context. Distinct symbolic alternatives must be disjoint or have an exact union procedure. One contracted witness alone supplies no coverage proof.

## Parallel work and decision gates

| Lineage | First milestone | Evidence needed to advance |
| --- | --- | --- |
| Global topology DAG | Native one-edge chart and separate verifier on tiny examples and d9 | Exact named tree-set equality, score 1,770 and three trees on d9. Reject dropped or duplicated alternatives even with an edited count. |
| Certification | Recompute compulsory clades at inclusive U. Use d9 as a control, then measure d8 and d7. Continue the separate d10 score proof at 628 versus 629. | Replayed omission bounds, residual region arities and profile budgets. A proof targeting 628 cannot by itself authorize pruning ties at 629. |
| Compact output | Symbolic unrestricted refinements and exact counts, starting with d5 | Match explicit enumeration on small groups, then count the d5 witness family without expanding subsets. Demonstrate membership, overlap handling and bounded sampling. |
| Optimization | Use diverse resolutions and verified conditional choices as seeds on the four open instances | Report rescored improvements and diversity against fixed budgets. Keep the existing best tree and label the family as feasible until the score closes. |

**First native implementation.** Extend the [refinement chart](../../src/topology_certify_refinement.cpp#L329), which already merges bit-sliced joint profiles over unordered splits and accounts for the unary reference. Its current equal-cost path discards alternatives, its root remembers one join, and [compaction](../../src/topology_certify_refinement.cpp#L426) recycles storage. Regenerate all minimizing joins in a second pass with stable output IDs. Preserve tied roots. Report any skipped region, including the current [arity limit of 16](../../src/topology_certify_refinement.hpp#L7). Reuse [libogi natural arithmetic](../../src/dag_count_exact.cpp#L57) for exact counts. No new runtime dependency is needed for this route.

Give the topology family its own interface. [Source charts](../../include/larch3/dag_fitch_chart.hpp#L156) optimize over the supplied history DAG. [History merge](../../src/merge.cpp#L734) uses partitions and genomes, and independent [child slots](../../src/graph.cpp#L590) can lose the correlation between paired choices. Physical derivations may count the same topology repeatedly. Keep conversions explicit. The [small coverage code](../../src/larch3_coverage.hpp#L8) is useful for independent named-set tests.

**Completeness is an additional claim.** Bind the original reference, observation identities, objective and U witness. Replay every forced clade at the proper threshold or via a strict exchange proof. Independently recompute the minimum for each needed subset and profile and check set equality of every reachable node's minimizing child pairs, including the root. Validate orientation, descendant masks, reachability, uniqueness and counts. A valid score certificate plus individually optimal output trees can still omit a tied tree. Distinguish a complete optimal family, a verified subset at a proven optimum, and a feasible family at an open upper bound. Any exhausted budget must identify which claims remain unverified.

**Longer-term separator research.** The package's `docs/separators.tex` shows why two independent one-edge messages fail. The two-port residual table can be `[[0,1],[1,0]]` even though both marginals are zero. A generalization needs joint conditional costs on all ports, explicit connectivity, unique edge charging, a coverage argument and duplicate control.

One useful consequence of the exchange proof is that an optimal binary marker using s changes satisfies `(s − 1)W ≤ L`. The same rearrangement would save that much across its equivalent copies. Where `W ≤ L < 2W`, a support can be one clade, two disjoint clades, or a clade minus a nested clade, allowing the full named set at the UA stem. This bounds changes, without guaranteeing a small set of possible decompositions. Across all ten plans, 56 additional supports pass this weaker test. Only ten contain more than two leaves, none more than four. Two singleton changes already suffice for any two-leaf support. This particular extension has low priority on these data.

## Reproduce the evaluation

The [research script](evaluate.py) uses the supplied Python solver and the repository's [independent readers](../../tests/topology_certify/replay.py). It checks the solver digest, founder and witness digests, names, observations, reference and R21 replay records. It reads previously verified receipts. Rerunning native R21 proof verification is a separate step. The direct experiment works with the standard library on this machine. The package's full test suite also exercises NumPy.

Run from the research repository root with the original founder directories and R21 archive in the sibling results directory. A [local copy of the input archive](../../../ogi-phylo-results/larch3-optimal-topologies.SUvFjYYZ/partitioned-parsimony.tar.gz) is retained with the experiment logs.

```sh
set -eu
work=$(mktemp -d)
input=/tmp/partitioned-parsimony.tar.gz
echo "443fe37613b72e4fb8cb785cca0d90817374be57941cce4b1c71c924b577162d  $input" | sha256sum -c -
tar -xzf "$input" -C "$work"
package="$work/partitioned-parsimony"
(cd "$package" && sha256sum -c SHA256SUMS)
r21=../ogi-phylo-results/larch3-r21.e5SIe8JE
python3 -B docs/optimal-topologies/evaluate.py "$package" "$r21" "$work/output"
diff -ru docs/optimal-topologies/results "$work/output"
```

The check compares the table, DAG, named Newicks and audit. Successful repeated runs produced byte-identical d9 outputs. The pilot injects independently proved clades into a temporary in-memory copy of the solver's planning interface. The original package is unchanged. The JSON is a research example, with proof details in its companion audit. The [native verifier](../../publication/A1-B1.md#individual-commands) reads the A1 result format.
