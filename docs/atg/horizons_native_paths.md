# Replaying path inequalities in Larch3

The [native verifier](../../src/topology_certify_paths.cpp) can verify support-dependent inequalities from terminal pairs and earlier projection receipts. Its input specifies the price target and paths, never a trusted coefficient vector or tree. The [producer](horizons_paths.md) and [branch study](horizons_branch.md) cover discovery and selection. Reuse applies to any tree on the verified observations, including derivations absent from the source grammar.

## What one row proves

Let \(f_j\) be the number of distinct observed letters at site \(j\) including the fixed reference, minus one. Write \(x_j=c_j-f_j\). An earlier unit projection with integer excess floor \(b_U\) has nonnegative integer slack \(z_U=\sum_{i\in U}x_i-b_U\). For a singleton, \(b_U=0\). A list of \(d>f_j\) disjoint terminal pairs differing at \(j\) and a dependency set \(M_U\) of pair indices per support can certify

\[
x_j+\sum_U\min(B,|M_U|)\,z_U\ge B,\qquad B=d-f_j.
\]

When a projection is tight, every path joining equal observed words on it must be constant on that projection. Contract zero edges, identify disconnected copies of the same word and take a spanning tree. Disconnected copies would permit deleting a positive edge, contradicting the verified projection floor. Preserve terminal labels by reattaching zero-length copies, including the reference. This uses the free internal assignment and unrestricted topology objective.

For any pair of paths the checker uses only supports marking at least one of the two. It joins constant segments at each coordinate by shared terminals. If one path is constant, segments constant at a different letter of that coordinate avoid the entire path. An avoiding chain can change separating coordinate between segments. A connected subgraph of a tree contains the path joining its endpoints. Proving avoidance in either direction therefore suffices.

Discard all paths marked by any support of positive slack. All surviving pairs have a valid avoidance proof because every premise they used is tight. Each surviving path requires a distinct mutation at \(j\). Positive slack is at least one. Its charge covers the number of discarded paths, up to \(B\), where nonnegative site excess already suffices. This proves the inequality even when many premises fail simultaneously.

## Wire format and checks

* A hybrid `kind=p` row uses `index` for the one-based target. Sorted unique supports precede the paths. `0:r` selects zero-based weight row r, an integral projection of 2–32 sorted sites with unit factors. `1:s` selects a one-based singleton.
* Encode pair \((u,v)\) as `(2+u):v`. Terminal 0 is the fixed ancestral reference. Ranked leaf r is terminal r+1. All endpoints must be different and in range.
* An optional suffix has one `0:mask` per support with at least one bit set. Bit k names the zero-based path k. Masked packs admit up to 64 paths. With no suffix every support marks all paths.
* The metered decoder builds equality classes on the touched columns using packed words and disjoint sets. Masked checks rebuild the needed closure per pair. Unmasked checks share a single closure. The independent [Python audit](horizons_audit.py) uses sets of terminal bits and fixed-point closure. Both expand the same site coefficients and right side.
* The [CLI tests](../../tests/topology_certify/path_packing_cli.py) include nonzero payments, both proof formats, corrupt dependencies, unsupported pairs, wrong prices, invalid terminals, overdraw and a work cutoff. The [arithmetic tests](horizons_audit_test.py) check price expansion, a chain using two separating sites and rebasing leaf indices.

## Scope of the d10 receipt

[Issuance](horizons_issue.py) inserts 92 rows ahead of the historical integer and branch rows. It rebases leaf references and retains all old payments. The 467 leaves assign zero additional mass to the new rows. They can now be checked and reused separately. The version 6 receipt verifies **628–629** in 10,191,098,762 work units and 35,093,959 peak bytes. The incumbent owner still costs 6,876,122,513. A smaller conditional search space alone cannot displace it.

The [combined offline verifier](horizons_layers.py) verifies this receipt, reconstructs the reference site vector from a physical 629 tree, repeats the enumeration and checks [class arguments](horizons_growth.md) for all six surviving vectors. The result requires E ≥ 5 for any 628 tree relative to this anchor. The additional enumeration and recursive arguments are separate from native `topology_verify`. See the [replay commands](horizons_results.md#verification).
