# Ranking original sites from a proof and a literal tree

The [native guide](../../src/larch3_joint_guidance.cpp) answers a search question. On the supplied TREE, where are there repeated changes that the current proof leaves unexplained? A move can need several sites or transfer cost between blocks. A large priority promises no improvement. A zero priority leaves the move eligible.

## One disjoint partition per guide

The producer has already checked the TREE against the named observations and fixed reference UA. Recount each original coordinate's charged differences along all edges, including the UA edge. Require their sum to equal this TREE's TOTAL. A better upper endpoint attained by some other witness cannot substitute for that total. The singleton floor \(f_s\) is the number of distinct **nonreference** bases in the sparse leaf entries, since the UA supplies the reference. Then \(e_s=\mathrm{score}_s-f_s\) measures excess before any joint constraints.

Select the largest available floor in the table. On ties, prefer earlier rows. Partition selection uses the full applicable comparison value, while individual owners use only the local floors in the third column.

| Method | Value used for comparison | Disjoint owners |
| --- | --- | --- |
| `structure` | Sealed surplus lower if available, otherwise sealed intrinsic sum | Structural blocks with their intrinsic floors |
| `shells` | Complete shell lower | One retained projection, each complementary pair at singleton sum + 1 and triangle at singleton sum + 2 |
| `multiblock` | Available counted partition lower | Counted blocks, including any chart gain already present in each block's floor |
| `pairs` | Singleton total plus recorded disjoint pair count | Each incompatible pair at singleton sum + 1 |
| `complement` | Recorded two-domain lower | Retained and complementary domains, using sealed component pricing on the complementary side when available |
| `singleton` | Fallback | One owner per original coordinate |

Unclaimed coordinates always get individual singleton owners. The shell and older complement sets may differ. The guide reads only the selected partition. In particular, it never allocates a weighted or hybrid optimum, a conditional cutoff exclusion or a relaxation's extra total to individual sites. Overlap between selected owners is an error.

## Local pressure from rank and clause rows

For an owner \(B\) with absolute floor \(L_B\), compute

\[
D_B=\sum_{s\in B} e_s,\qquad
r_B=\sum_{s\in B}\mathrm{score}_s-
\max\!\left(L_B,\sum_{s\in B} f_s\right).
\]

A rank row \(x_B+x_C\ge k\) asks \(B\) to retain at least \(\max(0,k-r_C)\) units of excess **if C stays at its current payment**. A clause \(x_B\ge a\lor x_C\ge b\) asks for \(a\) when \(r_C<b\). Apply both directions and use the maximum request at each owner, starting from \(h_B=0\). A counted split conflict acts as a unit rank. The same burden may appear in many rows, so adding the requests would overcount it. A negative residual or \(h_B>r_B\) rejects the guide.

For \(D_B>0\), rank each member by

\[
p_s=\min\!\left(2^{32}-1,\left\lceil
 1024\,e_s\,\frac{r_B-h_B/2}{D_B}
\right\rceil\right).
\]

Use zero for \(D_B=0\). The half discount is a search heuristic. Even a binding conflict can become profitable if another owner changes at the same time. The factor 1024 preserves fractional ordering using integer arithmetic. The implementation splits the numerator into two unsigned 128-bit products and divides before scaling. These numbers serve only to order candidate work. They never enter a parsimony score, proof receipt or stopping certificate.

## Optional v5 residual prices

After building a guide, the caller can apply residual prices once from a separately verified v5 receipt with the same observation identity. Entry \(s-1\) must describe original site \(s\). The caller handles the identity check because an array of prices alone cannot establish that two analyses used the same observations.

For unsigned price \(q_s\) and common positive denominator \(d\), the guide replaces each priority by

\[
 p'_s=\left\lceil p_s\,\frac{d+\min(q_s,d)}{2d}\right\rceil .
\]

A zero price halves the priority, rounding up. A price at or above the denominator leaves it intact. For example, a priority of 1366 becomes 683, 1025 or 1366 at ratios 0, 1/2 or 1. This keeps every previously positive site in play. The adjustment changes no owner, floor or certificate. The implementation uses unsigned 128-bit arithmetic and charges one work unit per original site before writing any priority. Invalid array dimensions, a missing array, a zero denominator or a work stop leave the unadjusted guide intact.

## Checks and reporting

`covered` includes every original coordinate, including constants. `positive` counts nonzero priorities. `groups` counts disjoint owners, including fallback singletons. A work, deadline or allocation stop during initial construction clears the guide. The caller owns the priority buffer independently of the temporary scoring workspace.

The [fixture](../../tests/topology_certify/joint_guidance.cpp) has a fixed-UA change, a constant column, a three-state column and an incompatible pair. Their tree has TOTAL 16. The three-site block scores 9 against singleton sum 3 and floor 5. Each site has excess 2, hence priority 1366. In the conflicting pair, the first site has zero excess and the second has one. Under a structural rank, the second gets 512 even if a duplicate clause is present. With the pair itself as a disjoint owner, the joint floor is tight and both priorities are zero. The test also exercises all six methods, both genome storage modes, ownership errors, inconsistent totals, one-short work and independent memory limits.

Run `ctest --test-dir BUILD -R '^TopologyCertify_joint_guidance$' --output-on-failure` in a configured test build. This test checks arithmetic and isolation. Search gains require a matched guided versus unguided experiment under the same budgets.
