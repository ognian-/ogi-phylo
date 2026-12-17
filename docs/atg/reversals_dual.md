# Site 543 needs twelve changes on every remaining E3 assignment

**Any d10 tree costing 628 must spend at least four units of increase relative to the verified 629 site vector.** The previous [exact enumeration](futures_branch.md) ruled out E through two and left exactly three candidate cost vectors at E equal to three. Every one assigns an absolute cost of 11 to site 543. Each now has a witness of twelve pairwise disjoint paths that each require a change there. The global interval remains **628–629**. Larger site-cost distances and the existence of a tree realizing a surviving vector remain open.

[Final replay](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/release/e3-final.log) · [Portable checker](reversals_dual_verify.py) · [36 paths in three lists](reversals_dual_witness.json) · [49 projected supports](reversals_dual_subset.json) · [Results and interval register](reversals_results.md)

## Why the path argument works

Let x be a proposed vector of excesses over singleton floors. For any unit projection U with verified excess lower bound b, the sum of x on U is at least b. Call U tight when these quantities agree. At any coordinate with zero excess the one-site projection is tight too.

1. **Equal words on a tight projection force a constant path.** Restrict a realizing tree, including its fixed reference, to U. Its projected cost attains the unconditional floor. Contract the connected regions of identical projected words. If two observations of the same word now occupy different vertices, identify those vertices. A connected graph remains, with at least one cycle and only positive-cost edges, counting parallel edges. A spanning tree strictly reduces cost. Reattach named observations and the reference at their labels with zero-cost edges, and suppress or refine vertices as needed without increasing cost. This contradicts the verified floor. Hence the original path was constant at every coordinate in U.
2. **Different supports can certify the two halves of one separation.** For each site j, union all endpoint equalities from tight supports containing j. A chain of constant-j paths is connected and includes the unique tree path between its endpoints. No assumption is made about endpoints in different union classes. A path from a to b forced constant at letter A is disjoint from any path from u to v forced constant at a different letter at that site. The two constant-path deductions may have come from unrelated supports.
3. **The separating site can change along a chain.** Fix a to b. Union every pair of endpoints with a certified path avoiding a to b by the preceding rule, allowing a different separating coordinate at each link. If c and d are connected in this union, the tree path c to d avoids a to b. The argument works in either direction.
4. **Pack changes.** At site 543 the two endpoints of every nominated path have different observed letters. Each path consumes at least one edge change. Every one of the 66 pairwise separations per assignment is checked. Disjoint paths force at least twelve changes.

This uses the shared topology across sites. The conclusion does not depend on a predicted internal genome, a floating-point solution, or the topology of the incumbent. Only the definition of E uses the reference score vector. The proof checks 198 path separations in all. An independent [explicit chain reconstruction](reversals_signal_verify.py) used 29, 27 and 28 supports respectively, including singleton projections. The checker reads the debit for each selected non-singleton support directly from the native-verified receipts. Terminal IDs are zero-based, reference first, then observations in sorted key order. All coordinates in the witness files are zero-based. The site numbers in the prose are one-based.

The implication at a fixed site has a useful general form. If a family of d paths with heterogeneous endpoints is certified disjoint whenever all supports U in a finite set are tight, then the absolute cost at the site plus d times the sum of support slacks is at least d. Integrality pays the inequality when any support is slack. The coefficient can be reduced using the site's singleton floor. This yields a route to future unconditional cuts once a signed path verifier is available. The present result uses exact external checking after native premise verification.

## Finding and transferring the witnesses

Discovery used 4,524 distinct eligible non-singleton supports from the three previous receipts. The three vectors made 1,542, 2,089 and 1,985 of these tight. We tested additional conditional equalities from forced bridge edges and enumerated possible mergers of equal-letter regions. A region in a globally optimal assignment must contain an observation or the reference. Otherwise recoloring that entire region to a neighboring letter saves at least one. With absolute cost c, a site therefore needs exactly c+1 observed regions. Intersection graphs of the regions of two convex partitions are forests. Testing completions against many such partitions helped steer the search. A capped search contributes a merger only after exhaustion of the candidate set. The 312 variable site partitions had 252, 282 and 274 complete assignments inferred in this pass. These exploratory partitions are unnecessary for the proof.

For discovery, index each pair of terminals by a partition of the terminals reachable off that pair's path. Start with disjoint label classes and propagate by path concatenation and symmetry. The resulting graph joins provably disjoint heterogeneous paths. A clique search with greedy coloring bounds found all three candidate packs in 78 process seconds including all other tested sites. The simpler rule above suffices to check them. The discovery graph and clique search are outside the certificate.

A separate [signed pair screen](futures_dual.md) priced the 124 E4 survivors, including three beyond the previous restricted sample. It spent 21,874,066 pair tests and 112 process seconds. Fourteen cycle pairs and one single projection excluded 66. The [branch study](reversals_branch.md) reissued a native v6 receipt and independently enumerated the remaining 58.

The three E3 packs together contain 29 distinct pairs. For each fresh assignment, rebuild the equalities using only the new issued receipt and singleton floors. Recompute the disjointness graph on these fixed pairs. Require a clique strictly exceeding the assignment's absolute site cost. A divide-and-conquer scan carries common tight supports down each range of assignments, adding branch-specific equalities without rescanning all supports. The control allows any sufficiently large subset of any single E3 pack.

| Layer | Vectors tested | Any single pack | Recombine all 29 | Added exclusions |
|---|---:|---:|---:|---:|
| E4 | 58 | 30 | 30 | 0 |
| E5 | 337 | 137 | 139 | 2 |
| E6 | 1,120 | 404 | 419 | 15 |
| E7 | 1,765 | 587 | 615 | 28 |
| E8 | 354 | 5 | 11 | 6 |

The higher panel is a selected sample of 3,576 vectors remaining after the linear screen. Recombination excluded 1,184, adding 51 beyond the three separate families. This tests transfer on the same instance and gives no exhaustive result for those layers. The E4 hits overlap the other path study. Counts must not be added across studies. The [transfer log](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/dual/transfer.log) records 19.1 process seconds including setup for all layers. Exact candidate paths are in live.json and remaining.json beside that log. The transfer kernel is advisory. Only the 198 E3 separations above and the branch study's independently checked paths are used for domain claims.

## Portable check

Run at repository root with the archived analysis environment. The command replays all three earlier receipts and the complete E through three enumeration, then checks the 198 separations. It does not import the new compiled search or transfer kernels.

~~~bash
set -eu
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
export PATH=/tmp/larch-atg/env/bin:$PATH
A=$(realpath ../ogi-phylo-results)
export F=$A/atg-futures.nXwQj86H J=$A/atg-reversals.kWiz1OWq
tmp=$(mktemp -d)
tar xzf "$F/release/larch3-d10-e3.tar.gz" -C "$tmp"
(cd "$tmp/d10-e3" && sha256sum --quiet -c SHA256SUMS)
python -B docs/atg/reversals_dual_verify.py "$tmp/d10-e3" "$J/release/final/bin/larch3"
python -B docs/atg/reversals_dual_test.py -v
~~~

For research reproduction use the same environment and the previous archives. The transfer run needs the new branch study's frozen panels and issued receipt. The proof discovery step exports simple direct chains and identifies six separations requiring the additional coordinate-level path unions. The portable check reconstructs all of them from the reduced support menu.

~~~bash
export R=$A/atg-repairs.F9LZ0XcE W=$A/atg-cursors.dIplKHsI S=$A/atg-stitches.OhN7cZKH
export Z=$(mktemp -d)
P=docs/atg
ln -s "$F/dual/cache.npz" "$Z/cache.npz"
for part in paths bridge merge pack transfer; do
    g++ -std=c++20 -O3 -march=native -shared -fPIC "$P/reversals_dual_$part.cpp" -o "$Z/$part.so"
done
for part in premises pack proof transfer controls; do
    python -B "$P/reversals_dual_$part.py"
done
python -B "$P/futures_dual_prices.py" "$Z" "$W" "$S/dual/pairs.so" e4 "$J/branch/full.points" "$J/branch/full.1.points" --mode balanced --seed 9327 --size 290 --rounds 86 --both
~~~
