# A14 · Counting root events on the filtered d6 cut

[Native recurrence](../src/topology_family_events.cpp) · [Literal controls](../tests/topology_family/a14_events.cpp) · [Starting pilot](strassen-d6.md) · [Additional placement counts](A14-B14/d6-extra-events.tsv)

## Exact single-site multiplicities

The native calculation takes the required hierarchy, effective bans, one column and optionally a list of disjoint required subtrees. Each listed subtree supplies the multiplicity of each **raw** Fitch mask among its retained named trees. Those counts already account for interior bans. The regional test uses one topology for all sites. Only after that test can a single-site histogram be used for a marginal event.

At each required junction the children have independent choices because all crossing bans are impossible and each effective exterior ban concerns a union of whole children. Represent a child by a sum of variables for its possible root masks, weighted by their multiplicities. A product gives coefficients for multisets of deterministic masks. Its weights include all assignments to the named children.

* In the unconstrained multiset recurrence pin one named child of the least frequent type to the left of the top split. Enumerate how many of every other type to take, including the remaining children of that type. Products of binomial coefficients restore the possible named assignments to the two sides. Multiply the two child counts, intersect non-disjoint masks and take the union on a mismatch. A homogeneous multiset has just the double factorial number of rooted binary resolutions.
* To enforce bans, group inclusion–exclusion by the maximal selected forbidden clades. With a pivot omitted from the maximal set, recurse on the remaining possible maxima. With it present, subtract the product of its own root distribution and the polynomial of all disjoint remaining choices. Inside a pivot the calculation must again see **every** strictly nested ban. A ban already omitted as a possible maximum can still be selected inside another.
* Cache only the unconstrained multiset recurrence across columns and boxes. Signed terms, addresses and replacement weights live within the current calculation. Check that the resulting distribution is nonnegative. Setting every observation to A gives an independent cardinality query.

The implementation admits up to 63 immediate children and 63 distinct effective bans per evaluated junction. Both dimensions are checked before using a single machine word as a local set. Free deterministic coefficients count at most $123!!<2^{343}$ resolutions and use checked six-word arithmetic. Signed polynomial weights and final totals use the existing bounded integer library. Resource failures return no exclusion.

## Checks

The [native test](../tests/topology_family/a14_events.cpp) directly enumerates named splits on six tips. It compares all 16 histogram bins, including the unused zero mask, across 67 columns and four constraint configurations. These include intersecting bans, nested bans, a contracted subtree with several masks and ambiguous observations. In a separate placement control ABC has A and the other three tips G. Among 45 trees containing ABC exactly nine have root AG. Requiring its complement keeps those nine, banning it removes all nine, and changing the observations invalidates the event. A crossed placement is rejected. Two-word tip masks and 63-child homogeneous and mixed junctions exercise large counts.

## Optional follow-up in boxes 4 and 7

This separate research test starts from the original [palette-filtered placement row](strassen/d6-uppers.tsv). It leaves all other boxes unchanged. It can therefore be compared to that exact row even when a native run uses a wider panel or different regional filter.

The original cover is $E_1\cup E_2\cup E_3\cup(E_4\setminus H)$ for sites 735, 891, 1170, 1692. Here $H$ is the five-tip immediate child. Try three other children of the 43-way junction. To place child $B$ immediately below the cut root, require its complement as well. These root choices are mutually exclusive.

| Immediate child in archived tip order | Observation | Permitted correction |
|---|---|---|
| `0x1000000000000000` | Forces $E_4$ outside $H$ | Remove its intersections with $E_1$ and $E_3$ from those two summands |
| `0x4000000` | Forces $E_2$ | Remove its intersection with $E_4$ from the fourth summand |
| `0x80400000000` | Prevents $E_1,E_2,E_3$. Maximum stem saving against class 3 is zero, one short of a tie | Remove its intersection with $E_4$ from the fourth summand |

For the first two placements, each removed contribution is covered by a different retained summand. In the first row one tree can belong to both removed intersections. It was charged in both summands and is still charged once under $E_4$. In the third row the substitution strictly improves every tree in the placement, independently of coverage.

Recomputing the [four intersections](A14-B14/d6-extra-events.tsv) on the filtered hierarchy removes a further **0.198311%** of the original full-panel placement upper bound. The remaining fraction of the A12 ledger is **6.70913262 × 10⁻¹³**. This optional calculation uses the same archived A13 premises as the earlier pilot. It makes no claim about scores or the number of feasible trees at other ceilings.

## Reproduce the optional test

Run from the checkout after the [A13 cross-box replay](A13-cross.md) and [original regional audit](strassen-d6.md). The first run of the multiset recurrence on site 1170 may take several minutes.

```bash
set -eu
data=../ogi-phylo-results
a="$data/larch3-A13-B13.Qmik1IPg"
out=$(mktemp -d)
python3 -B tests/topology_family/a14_events.py "$data/larch3-r21.e5SIe8JE" \
  "$a/run/all" "$a/junction/final" "$out"
cmp "$out/d6-extra-events.tsv" publication/A14-B14/d6-extra-events.tsv
```
