# A14 · Which d6 exterior can still tie after the interior changes?

[Results](A14-B14.md) · [Earlier placement argument](strassen-d6.md) · [Regional grammar](A14-regions.md) · [Weighted event counts](A14-events.md) · [Exact numerators](A14-B14/d6-nested.tsv)

The new upper bound on the number of named optimum trees is **1.786178 × 10⁸¹**, or **7.075329 × 10⁻¹⁴** of the A12 residual. The count is open. The certified score remains 853. Every stage uses the same 216 disjoint boxes and denominator, about 2.524516 × 10⁹⁴ trees. Each numerical improvement below needs a fresh count on the surviving family.

## Why the two sides can be composed

All boxes require the same 95-tip clade $U$. Its complement has 40 tips and the fixed reference. For a fixed exterior the additional cost of attaching the cut is its price plus a unit for each disjoint pair of stem masks. That test must use one exterior across the entire alignment. A strict improvement on the same named cut gives a feasible tree even when it changes the box. Such a comparison can eliminate a global optimum candidate. It says nothing about the best score achievable inside the original box alone.

1. [Rebuild the exterior](../src/topology_family_junction.cpp) from the A13 constraints, retaining every tied combination of local profile and surrounding resolution. Verify that each sum of multiplicities agrees with the A13 junction count. Group across boxes by price and full normalized mask vector. The 60 keys reduce to 18 under strict substitution by a single rival. Keep the original box for each multiplicity.
2. Use a common price convention. Of 2,365 columns, 2,130 are constant on the exterior including the reference. These have identical effects across all exterior alternatives for a fixed interior. Native `pool.tsv` uses zero for them. The archived normalized prices are higher by four because four of the omitted letters are absent throughout $U$. The audit reconstructs this constant from the leaves. An interior relaxation in one box can charge a different amount. Adding that box-specific term to a pooled price would invalidate the comparison.
3. [Test the attachment](../src/topology_family_cross.cpp). Of 34 distinguishing columns, 31 patterns remain after simultaneous letter relabelling on the named tips of $U$. Add the penalties for all copies. Bound the largest advantage of the target over one rival using each pattern's possible root states. On a two-letter pattern, Fitch combination is clamped signed addition. If an oriented pair of letters never occurs, the sum of those two signs is nonpositive at every tip. Adding and clamping preserves that inequality. A matching of disjoint pattern pairs therefore supplies additive losses from the separate maxima. Stop when the accumulated loss proves strict defeat. Also test each individual root value against each rival. Equality always survives.
4. [Resolve the interior](../src/topology_family_nested.cpp). Select maximal disjoint required subtrees inside $U$ with 3–16 tips and at most ten children per junction. Keep raw joint masks and tied named productions. Compare two relaxations of the states that can arrive at each subtree, first using the exterior letter palette, then using the required hierarchy rerooted at that attachment. The 1,981 requests share 28 charts with 317,704 states and 3,590,120 binary productions. The rerooted calculation needs 145 distinct exterior views. Recompute the histograms on each new surviving family. Check the unfiltered product against the original box count, including all effective bans.
5. For each of the seven surviving exterior classes count each necessary marginal event on the retained interior. Take the smallest valid bound. For classes 9 and 10 prove afresh that class 3 wins outside the union of the four events at 735, 891, 1170 and 1692. This succeeds for **176 class occurrences in 152 boxes**. In boxes 4 and 7 only, prove that the immediate placement of the five-tip clade `0x34108000000` implies the fourth event and still loses when the other three fail. Subtract the placement once from the sum of the four event counts. This replaces the fourth event by its difference with the placement. Overlap with any other event stays covered.
6. Multiply the resulting bound by that exterior's named multiplicity in its box. Sum over classes and disjoint boxes. We never multiply marginal pass rates for the same cut. A surviving assignment of masks need not be jointly realizable.

## Measured effects

| Stage | Palette, fraction of A12 | Rerooted, fraction of A12 |
|---|---:|---:|
| A13 native without interior filter | 7.991745 × 10⁻⁵ | 7.991745 × 10⁻⁵ |
| A13 strongest pilot | 1.120799 × 10⁻⁵ | 1.120799 × 10⁻⁵ |
| Interior alone | 7.234833 × 10⁻⁸ | 7.124048 × 10⁻⁹ |
| Interior with combined exterior tests | 2.862995 × 10⁻¹² | 3.106815 × 10⁻¹³ |
| Add site 166 for classes 1 and 2 | 1.992370 × 10⁻¹² | 2.168060 × 10⁻¹³ |
| Four events and placement in 4 and 7 | 6.722464 × 10⁻¹³ | 7.827094 × 10⁻¹⁴ |
| All checked covers and marginal minima | 6.378475 × 10⁻¹³ | **7.075329 × 10⁻¹⁴** |

The earlier Strassen result is the penultimate palette row. Extending the cover and taking all marginal minima reduces it by 5.12%. The final rerooted result is 9.50 times tighter than that earlier pilot. The [additional placement experiment](A14-events.md) uses the earlier palette family. Its reduction has been kept separate.

| Mode | Producer work | Peak managed bytes | Verifier work | Peak managed bytes |
|---|---:|---:|---:|---:|
| Palette | 6,762,294,201 | 166,328,044 | 6,818,910,001 | 201,130,412 |
| Rerooted | 7,323,763,770 | 166,328,044 | 7,381,474,175 | 202,542,727 |

The [box totals](A14-B14/d6-boxes.tsv) now concentrate 80.55% of the upper bound in 3 and 6. The [class decomposition](A14-B14/d6-components.tsv) attributes 68.79% to class 4 in box 3 and class 3 in box 6 together. The original targets in 4 and 7 account for 10.57% together. A15 should look for a common distinguishing continuation in 3 and 6 before refining the old placement argument.

## Reproduction and limits

Use a verified A13 continuation, the same source and certificate, and a fresh working directory.

```bash
set -eu
tool=/path/to/larch3
t=tests/topology_family
data=../ogi-phylo-results
out=$(mktemp -d)
"$t/a14_nested.sh" "$tool" "$out"
"$t/a14_nested_replay.sh" "$tool" "$out/reroot"
check=(python3 -B "$t/a14_regions.py" "$data/larch3-r21.e5SIe8JE" "$data/larch3-A13-B13.Qmik1IPg/run/all/plan-d6")
"${check[@]}" "$out/palette" --case d6 --events
"${check[@]}" "$out/reroot" --case d6 --reroot --events
python3 -B "$t/a14_nested.py" "$data" "$out" "$out/check"
for f in "$out/check"/*.tsv; do cmp "$f" "publication/A14-B14/${f##*/}"; done
```

The native `--regions` option implements this d6 experiment with frozen event sites, class hypotheses and placement. It requires the common junction, at most 192 leaves and at most 64 distinguishing patterns. The event calculation uses at most 63 children and 63 distinct effective bans per junction. Exterior multiplicities use checked 64-bit products before multiplication by arbitrary-precision interior counts. A failed hypothesis or resource stop interrupts the command. Verification regenerates every table from the pinned input. The [additional composition audit](../tests/topology_family/a14_nested.py) compares the 1,366 pooled occurrences to the historical tests, checks the price convention, proves the event implications and recomputes all 15 totals for both modes.
