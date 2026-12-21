# d6 · Resolve the interior before testing the attachment

[Research plan](strassen-A14-A15.md) · [A13 cross-box experiment](A13-cross.md) · [Weighted masks](A13-weighted.md) · [Exact numerators](strassen/d6-uppers.tsv)

**The new exploratory upper bound on the number of optimal named trees is 6.722464 × 10⁻¹³ of the A12 residual.** This is a factor of **16,672,447** below the strongest A13 pilot on the same ledger. About 1.6971 × 10⁸² trees remain in the upper bound. The certified score is still 853. The count is open. The extra steps below run in Python and depend on A13 coverage and response checks. They await native replay.

## First reproduce the handoff

The 216 boxes share a required 95-tip clade $U$. The 40 other tips and the fixed reference supply the priced responses of A13. In boxes 4 and 7 respectively, classes 10 and 9 each cost 302 before the stem and have 18,243,225 realizations. A single coherent rival from class 3 costs 301. For a fixed $U$ tree, with root masks $M_s$, the target $A$ must save at least one against the rival $B$ to tie.

$$
\sum_s \left([M_s\cap B_s=\varnothing]-[M_s\cap A_s=\varnothing]\right) \ge 1 .
$$

Write $E_1,\ldots,E_4$ for the following **exact** root-mask events in one-based coordinates.

| Site | Allowed root masks |
|---|---|
| 735 | A |
| 891 | AG |
| 1170 | A or AT |
| 1692 | A or AG |

The Strassen handoff proposed asking where the required five-tip $K=$ `0x34108000000` attaches. Let $H$ require $K$ immediately under the root of $U$, equivalently add the clade $U\setminus K$. Computing per-site domains on the required hierarchy while relaxing internal bans gives three checks.

1. If all four events fail, the sum of the 34 independent maxima of the saving is zero.
2. Placement $H$ forces $E_4$.
3. Under $H$ with the first three events absent, the sum of maxima is again zero.

Both zeros are strict failures of the required saving. The cover is therefore $E_1\cup E_2\cup E_3\cup(E_4\setminus H)$. Subtract $|H|$ **only from the fourth summand**. A placed tree satisfying an earlier event remains covered. Restoring bans when counting gives $|H|/|U\text{ trees}|=0.012301118379$. The target fraction falls from 6.354271% to 5.124160%. On the full panel this reproduces the handoff's 2.254% relative reduction.

## New step · evaluate many disjoint regions inside U

A placement can be informative even when most resolutions of the attached subtree could never win. Test that cheaper condition first.

* Within each box take the inclusion-maximal required subclades $W$ of 3–16 tips in $U$ whose local hierarchies have at most ten children at every node. The bounds limit computation. There are 1,981 occurrences over 17 named clades. Required clades form a hierarchy, so the selected regions are disjoint.
* Resolve each region by a named-subset chart respecting required and forbidden clades. Enumerate each unordered binary split once. For each **whole vector** of raw Fitch masks keep minimum internal cost and sum all tied named counts. Constant columns in $W$ are identical across resolutions. A costlier tree with the same vector loses in every exterior.
* For comparisons only, intersect each mask with the site palette of all observations outside $W$, including the reference. If empty, add one to the cost and use that entire palette. Any exterior Fitch mask is a nonempty subset of this palette, hence the transformation preserves the extension cost. Retain all raw ties at the cheapest normalized price.
* A normalized target $(c,p)$ loses everywhere if a feasible rival $(d,q)$ satisfies $c-d>\#\{s:p_s\setminus q_s\ne\varnothing\}$. Every site where the target saves a change must have a private state. This upper bound allows unrelated choices of exterior masks across sites. The rival itself is one legal topology. Keep equality.
* Carry the **raw** root masks of each surviving tie into the next Fitch join. Normalized masks preserve the specified comparison on one edge. They can give a wrong answer to a later root-event query.

The substitution fixes the entire exterior. Any ban crossing a required clade is already impossible. Every other ban belongs to one interior or to the contracted exterior on whole units. Thus if $N$ counts unfiltered trees on $U$, $n_W$ legal local resolutions and $k_W$ local survivors, the filtered count is exactly $N\prod_W(k_W/n_W)$ for this necessary test. This is a product of disjoint choices. Multiplying overlapping or nested ratios would lack this justification.

In boxes 3, 4, 6 and 7, four factors alone explain a 14,758,767-fold reduction.

| Tips | Legal shapes | Left by the test |
|---:|---:|---:|
| 4 | 15 | 9 |
| 8 | 10,395 | 1,995 |
| 14 | 6,081,075 | 675 |
| 12 | 400,680 | 2,124 |

[All factors by box](strassen/d6-regions.tsv) · [Filtered event counts](strassen/d6-events.tsv)

## Compose the two sides

Reinsert each region as a weighted leaf with its raw root-mask histogram for the queried site. Apply the A13 weighted recurrence on the remaining hierarchy, with its bans. Classes 1 and 2 have equal-cost rivals 3 and 4 respectively, differing only by C versus CT at site 166. The $U$ palette is CT. The target needs C in the root mask to escape strict loss. Use this fixed condition in every relevant box. In 4 and 7 count the four events on filtered trees. Recount $H$ with the complement required. It leaves every region intact, so contraction still applies.

| Method | Upper fraction of the same ledger |
|---|---:|
| Native A13 | 7.991745 × 10⁻⁵ |
| A13 pooled hierarchy and pair tests | 4.365776 × 10⁻⁵ |
| A13 strongest pilot | 1.120799 × 10⁻⁵ |
| A13 pilot with handoff placement | 1.095538 × 10⁻⁵ |
| New regional test alone | 7.234833 × 10⁻⁸ |
| Native A13 plus regions | 5.245390 × 10⁻¹² |
| A13 pooled hierarchy and pair tests plus regions | 2.862995 × 10⁻¹² |
| Then site 166 | 1.992370 × 10⁻¹² |
| Then four-event cover | 6.893624 × 10⁻¹³ |
| Then placement | **6.722464 × 10⁻¹³** |

The last four lines rebuild the counts on the filtered domain. The earlier unfiltered pilot is a comparator. We do not scale it by a global survival fraction. A cross-box rival can disqualify an unrestricted optimum even if it violates the target box's constraints. Such a proof cannot increase a box's score floor or remove all trees under an arbitrary ceiling.

## Reproduce

From the repository root, after [A13 verification](A13-B13.md) and [cross-box analysis](A13-cross.md), using the two archived tables in `junction/final` pinned by digest.

```bash
set -eu
data=../ogi-phylo-results
r="$data/larch3-r21.e5SIe8JE"
a="$data/larch3-A13-B13.Qmik1IPg"
out=$(mktemp -d)
python3 -B tests/topology_family/strassen_regions.py "$r" "$a/run/all" "$out"
python3 -B tests/topology_family/strassen_placement.py "$r" "$a/run/all" "$a/junction/final" "$out"
for f in d6-{regions,events,uppers}.tsv; do
  cmp "$out/$f" "publication/strassen/$f"
done
python3 -B tests/topology_family/strassen_regions_check.py "$r" "$a/run/all" \
  "$out/d6-regions.tsv" --events "$out/d6-events.tsv"
```

The [independent regional calculation](../tests/topology_family/strassen_regions_check.py) uses byte-vector states, literal small trees with Sankoff costs through seven tips, and a separate count of the contracted exterior. It checks all 216 rows and the event counts. It shares the A13 inputs and weighted ban recurrence with [the composition](../tests/topology_family/strassen_placement.py). The [regional pilot](../tests/topology_family/strassen_regions.py) stores counts and marginals. A native optimum DAG will also need explicit tied split provenance and replayable replacement witnesses.
