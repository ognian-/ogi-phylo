# Counting legal root masks on the d6 cut

[Native experiment](A13-B13.md) · [Cross-box replay](A13-cross.md) · [Weighted replay](../tests/topology_family/a13_weighted.py) · [Exact integer results](A13-B13/d6-weighted.tsv)

**How many legal trees on the 95-tip side can still support a given 40-tip response?** Counting a single necessary root mask at site 166 explains nearly the entire improvement from this test. Applied after the cross-box hierarchy and pair tests, weighting reduces the upper bound on the number of optimal d6 trees by another 30.28%, or 61.91% relative to native A13.

These are exploratory Python results conditional on the verified d6 family and [cross-box analysis](A13-cross.md). The score remains 853. The bound concerns named optimal tree topologies only. The original feasible-tree ledger is unchanged and the exact optimum count remains open.

| Cross-box tests | Full 95-tip multiplicity | Count site 166 | Best single-pattern bound per box and response |
|---|---:|---:|---:|
| Required hierarchy | 6.511550738123 × 10⁻⁵ | 3.867507790252 × 10⁻⁵ | 3.867461328192 × 10⁻⁵ |
| Required hierarchy and biallelic pairs | 4.365776046901 × 10⁻⁵ | 3.043877573790 × 10⁻⁵ | 3.043877573790 × 10⁻⁵ |

All fractions use the A12 residual as denominator. The two rightmost entries in the second row differ by a relative 1.65 × 10⁻¹⁴. The exact integers in the [table](A13-B13/d6-weighted.tsv) distinguish them. The 7 surviving response classes and 157 boxes of the combined test stay the same.

## Where the savings come from

Box 3 has two surviving 40-tip responses. Both cost 301 and their only discriminating difference is site 166. Class 2 prefers C and has 12,162,150 named realizations. Class 4 allows C or T and has 6,081,075. Class 4 ties class 2 whenever the 95-tip root allows C. If the root offers only T, class 4 strictly beats class 2.

There are 13 C and 82 T tips on this side at site 166. Among legal binary refinements of the 95 tips in box 3, only 8.5483% yield a root containing C. Multiply class 2 by this exact restricted count and class 4 by the full count. Distinct responses can tie, so their named tree counts still add. A discarded class-2 tree has a strictly cheaper replacement at the same 95-tip resolution.

## Derive necessary masks

Use the 18 pooled responses and 31 discriminating patterns from the cross-box replay. Each pattern groups sites agreeing up to a permutation of their observed states. Write `cᵢ` for the normalized cost of response i, `pᵢ(g,m)` for its stem charge over all sites in pattern g when the cut mask is m, and `Dg` for the reachable masks on the required hierarchy, relaxing bans.

For target i and rival j define

    Δg(m) = pⱼ(g,m) − pᵢ(g,m)
    Ag    = max over m in Dg of Δg(m)
    slack = cⱼ − cᵢ + Σg Ag

Negative slack removes the response in the hierarchy test. Otherwise a mask m at g is impossible for an optimum of class i if `Ag − Δg(m) > slack`. Even the most favorable assignment at all remaining patterns loses strictly to j. Equality preserves ties. Intersect the necessary mask sets over all rivals.

The replay finds 669 proper restrictions on 347 (box, response) pairs. The fixed-pattern column selects the largest total saving across all patterns on this panel, an exploratory choice. Site 166 is pattern 2 in first-discriminating-site order. It captures 99.998% of the weighted reduction using the hierarchy alone. The last column takes the smallest count over all necessary single-pattern restrictions for each response separately. Using a product of marginal fractions would require independence that has not been established. The pair ablation applies the same necessary masks to classes surviving the separate pair test. It leaves stronger implications of conditioning pair tests on a fixed mask for future work.

## Count the 95-tip side exactly at one pattern

The replay computes 222 distinct distributions keyed by the pattern, required hierarchy and effective bans. At each required node, every child supplies a polynomial with one term per possible root mask. Its coefficient counts legal named refinements producing that mask. Multiply these polynomials to group children by their multiset of masks, keeping multiplicities.

For a deterministic multiset with type counts nᵢ, enumerate every left submultiset kᵢ containing one designated child of the first type and leaving a nonempty right side. Multiply by `binom(n₁−1,k₁−1) ∏ᵢ>₁ binom(nᵢ,kᵢ)` to restore assignments of names to sides. Join the two root masks by Fitch intersection when possible and union otherwise. The designated child removes left-right duplicates. If all masks agree, every binary resolution gives that mask.

To enforce forbidden clades, extend the [inclusion-exclusion recurrence](../tests/topology_family/intersections.py) from counts to mask polynomials. Group each nonempty selection of bans by its maximal blocks. Crossing selections contribute zero. Each maximal block contributes a minus sign and one collapsed child whose distribution includes all nested bans by the same recurrence. A pivot splits the sum into selections without that maximal block and selections with it. In the latter branch only disjoint blocks remain outside. A pivot excluded as a maximal block may still be nested inside a larger selected block.

Each query checks that the mask counts sum to the independently verified 95-tip multiplicity and that all positive masks belong to the relaxed hierarchy domain. Six controls compare every mask count to all 945 rooted binary trees on six named tips, including nested, overlapping and disjoint bans.

## Reproduce

Run the [native verification](A13-B13.md) and [cross-box replay](A13-cross.md) first. Use the same `out` directory as that replay. The weighted diagnostic reads its keys, sites and box tables, checks the per-box subtotals against the native ledger, then reconstructs the necessary masks. The compressed inputs are premises, so retain the original audit with them.

```bash
set -eu
archive=../ogi-phylo-results/larch3-r21.e5SIe8JE
run=../ogi-phylo-results/larch3-A13-B13.Qmik1IPg/run
python3 -B tests/topology_family/a13_weighted.py "$archive" "$run/all" "$out" "$out/weighted"
cmp "$out/weighted/d6-weighted.tsv" publication/A13-B13/d6-weighted.tsv
```

The replay also emits `d6-weighted-events.tsv` with each allowed mask set and the exact unrestricted and retained counts. Masks use the first-observed allele order on the 95 tips. At site 166 the masks 1, 2 and 3 mean C, T and C/T.
