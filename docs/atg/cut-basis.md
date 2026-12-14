# Test the split before enumerating its spanning trees

**On the d10 six-column pivot, one or two required cuts exclude every one of the 315 family–scope combinations.** The new test used 983 distinct graphic rank computations across 45 families. The original native symbolic run examined 146,409 spanning shapes. These are different work units. This replaces a subproof at the historical cutoff 603. It does not exclude 604.

[Historical derivation](../../../ogi-phylo-results/topology-d10-remaining-proof.h07YktQK/REPORT.md) · [Native fixture](../../../ogi-phylo-results/topology-native-port.XbBPZMJT/d10-symbolic-fixture.txt) · [Native metrics](../../../ogi-phylo-results/topology-native-port.XbBPZMJT/d10-symbolic-native.log) · [New calculation](cut_basis.py) · [Selected cuts](cut-basis.txt)

## A one-cut obstruction by inspection

In the largest family the duplicated vertex is code 2389. Under required cut `0x800010080`, names at bit positions 7 and 16 carry 1361, and position 35 carries 2369. All remaining names, including the fixed reference, are outside. The vertex codes are the packed projected words in the fixture.

* Outside vertex 1105 has just one possible neighbor, inside vertex 1361. Their edge is compulsory.
* Inside vertex 2369 can attach only to 2373 or 2385, both pinned outside.

The split requires that **all edges crossing between opposite labels meet one common vertex**, after allowing that vertex to carry both labels. The two obligations have disjoint endpoints. Placement of 274 names including the reference on the two copies of 2389 cannot help. This disposes of **all 60,200** trees in this family.

The [original account](../../../ogi-phylo-results/topology-d10-remaining-proof.h07YktQK/wide/REPORT.md) reported 52,360 vetoes by a larger cut and the remaining 7,840 by this one. It stopped at the first successful veto. Replaying the original independent enumerator on the smaller cut alone gave [60,200 vetoes](../../../ogi-phylo-results/atg-replay.XaMECliN/d10-audit-just-one.json). Always test short subsets of successful explanations before deciding that a joint rule is needed.

## Why the general exclusion works

Fix an occurrence graph for a candidate projected score. Treat two occurrences of the same genotype as different vertices. A realizing tree can be subdivided into unit changes and its constant regions contracted. The result is a spanning tree on those occurrences. Each required named split was displayed by an edge before contraction.

* If the split edge is contracted, its constant region is the single exceptional vertex. All other vertices lie wholly on one side. Every edge away from the exceptional vertex stays within a side.
* If the split survives, choose either endpoint of the crossing edge as exceptional. If the original edge was subdivided, choose a separating edge on the path. Again, deleting the chosen vertex leaves no edge between opposite labels.

Enumerate the exceptional vertex and the admissible side choices for unpinned occurrences. Fixed names force their vertex's side. A fixed vertex with names on both sides must be exceptional. Give the exceptional vertex both colors, which only relaxes restrictions. For repeated words, each named color must be available on some copy. Empty copies are allowed. Keep exactly the potential edges whose endpoint color sets intersect.

An allowed graph has a spanning tree exactly when its graphic rank is $|V|-1$. For two cuts **intersect** one edge mask from each cut before testing rank. A valid tree must be a common basis. Even allowing repeated names to pick copies independently across cuts cannot lose a real solution. If every intersection has deficient rank, the case is impossible. A surviving mask intersection can still fail common placement or forbidden cuts. Fall back to the existing checker there. Taking the union of the masks first loses the single-exception condition.

This is the finite counterpart of thinking in terms of bases in [ATG's exterior-power calculation](https://github.com/openai/math/blob/0a7d702ba75db81ba09de7600adeefcd637588c1/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex#L7399-L7486). Here the basis is an actual graphic basis and the necessary condition follows from elementary connectivity. No determinant approximation is used.

## Coverage of the archived proof

At score 13 the pivot has 14 occurrences and 13 distinct projected observations. We use the archived minimum-score normalization to observed alleles. At a fixed topology, replacing unused alleles cannot raise a minimum. This assumption must be rechecked for arbitrary exact-cost or constrained-state arms. There are 32 possibilities with one additional distinct neighbor and 13 with a repeat. The script reconstructs all of them and verifies the total spanning count by exact Laplacian cofactors. It consumes only required masks from the seven historical scopes, ignoring all forbidden masks.

| Stage | Result |
|---|---|
| Common cuts of seven scopes | A single shared cut excludes 40 families. A shared pair excludes another. |
| Four remaining families | Three admit single-cut exclusions in every individual scope. The fourth admits two-cut exclusions in every scope. |
| Whole calculation | 301 cases have a single-cut proof, 14 have a two-cut proof. No cases remain. |
| Controls | The 2389 graph has 24 edges. The 29 allowed masks for the decisive cut have rank at most 12. Rank 13 is required. |

The result depends on the archived proof of the case cover and its required cuts. It does not derive those premises from the Source. The [historical hard 47-edge factor](../../../ogi-phylo-results/topology-d10-remaining-proof.h07YktQK/wide/REPORT.md) is a distinct block with projected survivors. Any proposed generalization must retain those survivors.

```sh
python3 -B docs/atg/cut_basis.py
out=$(mktemp -d)
(cd ../ogi-phylo-results/topology-d10-remaining-proof.h07YktQK/wide &&
 python3 -B probe_pivot_tree_first.py ../arrangement-price-plus.json "$out/one.json" --kernel 0x800010080)
```

## Next implementation

Put this between complete [occurrence construction](../../src/topology_certify_near_floor.cpp) and [symbolic spanning search](../../src/topology_certify_near_floor_symbolic.cpp). Start with low-degree vertices and small cuts. Share graph rank by edge mask but bind cut evidence to its family, original coordinates and cutoff. Reject a case only after a complete menu fails. Unfinished generation leaves it open. Require a receipt containing family identity and the small list of necessary cuts. A checker can regenerate the side assignments and return a component separator for every disconnected intersection. Meter the number of unpinned vertices, assignments and rank calls. The cost grows exponentially with unpinned occurrences.

For survivors with a prescribed cost budget per original, color each unit edge by its changed site. For any set of sites $S$, the number of tree edges in $S$ cannot exceed the graphic rank of the edges colored in $S$. Equivalently, at least $\operatorname{cc}(E\setminus E_S)-1$ changes must be paid in $S$. Count isolated vertices in the component count. Test these cheap inequalities on the already filtered masks against the same original-cost vector. Deduct no unconditional debit from an incomplete family catalogue. This latter extension is untested.
