# A13 d6 · Can an alternative in another box rule out an optimum?

[Native campaign](A13-B13.md) · [Exploratory counts](A13-B13/d6-cross.tsv) · [Replay](../tests/topology_family/a13_cross.py)

**On d6, combining the hierarchy of the remaining 95 tips with constraints on pairs of patterns lowers the native upper bound on the number of optimal trees by 45.37%.** This is a separate Python diagnostic. The native verifier checks the first row. The additional tests use the same named trees and certified optimum. The score and the count of trees admitted by the original boxes are unchanged. The exact optimum count remains open.

| Exclusion rule | Distinct remaining responses | Boxes with a possible optimum | Fraction of the A12 residual |
|---|---:|---:|---:|
| A13 native, within each box | 60 | 216 | 7.991745 × 10⁻⁵ |
| Pool responses across boxes | 18 | 196 | 7.965727 × 10⁻⁵ |
| Pool and enforce reachable root masks per pattern | 9 | 165 | 6.511551 × 10⁻⁵ |
| Pool and enforce compatible mask pairs | 11 | 196 | 7.959443 × 10⁻⁵ |
| Pool and apply both tests | 7 | 157 | 4.365776 × 10⁻⁵ |

Pooling alone removes all 20 boxes using the 12-child local chart but only 0.326% of the native count upper bound. Enforcing the hierarchy gives an 18.52% reduction from native. Checking pairs in the absence of the hierarchy adds only 0.079% to the reduction relative to pooling. **With the hierarchy, the same pair test removes another 32.95% of the remaining upper bound.** Boxes 4 and 7 each lose three of four classes and 62.50% of their native surviving multiplicity. Together with boxes 3 and 6 they explain 94.08% of the final row.

## Why substitution works

All 216 boxes require the same 95-tip clade. Remove its stem, retaining the fixed ancestral sequence as a named terminal on the 40-tip side. A concrete resolution of that side supplies a whole vector of Fitch sets and a cost. At each site restrict the set to the observed states of the 95 tips. If the intersection is empty, charge one change now and replace that set by the entire observed palette. This preserves the extension cost for every possible tree on the 95 tips.

A response `a` with normalized cost `cₐ` and sets `Aᵢ` contributes

    cₐ + Σᵢ [Aᵢ ∩ Mᵢ = ∅]

for fixed root masks `Mᵢ` on the 95-tip side. Its internal cost on those 95 tips cancels in any comparison. A strictly cheaper substitution from another box yields a valid tree on the same named tips. It can violate decisions in the original box because the comparison is with the **unrestricted global minimum**. Every substitution uses one coherent resolution across all sites. The conclusion applies to optimum membership only. It would be invalid to use this rule to count all feasible trees below an arbitrary ceiling, or to raise a box-specific score lower bound.

To pool, first discard `a` if some `b` satisfies `cₐ − cᵦ > # {i : Aᵢ ∖ Bᵢ ≠ ∅}`. This is the native strict dominance test over a larger set of rivals. Then refine it separately for each box.

## Retain the 95-tip hierarchy

Only 34 sites discriminate the remaining responses. They give 31 distinct patterns on the 95 tips up to relabelling of nucleotides. Copies relate by the same permutation for **every** binary resolution, so evaluate all copies against a single mask in canonical coordinates. Let `pₐ(g,m)` be the total number of mismatches across copies of pattern `g` against canonical mask `m`.

At each required clade, compute the possible Fitch masks for every pattern. Recursively split the multiset of child domains in all ways, designating one child on the left. Combine the two masks by intersection when nonempty and by union otherwise. Equal domains are interchangeable for reachability. This recurrence covers every binary resolution by considering its root split. The code checks it against literal insertion of named tips on small cases. Bans inside the 95 tips are ignored for reachability, which can only enlarge the domain. The independent count keeps all bans.

For pattern domains `Dg`, a rival excludes `a` exactly when it passes this sufficient strict test

    cₐ − cᵦ > Σg max(m ∈ Dg) (pᵦ(g,m) − pₐ(g,m)).

The right side bounds the greatest saving on stem changes that `a` can achieve against `b`. Signed differences matter. Equality keeps all ties. For each box multiply the surviving 40-tip multiplicities by its full legal 95-tip count, then sum across the original disjoint boxes. Pooling rivals never pools multiplicities.

For example, responses 12 and 8 in the sorted pool differ at just sites 166 and 315. Response 12 costs one more. At 166 its T is contained in the rival's C/T. At 315 it offers C/T against C. The only T among the 95 tips at 315 is LC1233441. In boxes 4 and 7 that leaf belongs to a required four-tip clade with three C tips. Every resolution of the four retains C, and combining with the remaining C subtrees forces the root mask to C alone. The extra T cannot save a change. The rival wins strictly.

## Why testing more rivals alone stalls

The 94 distinct required hierarchies produce 44 distinct vectors of pattern domains. Keeping effective bans as well gives 95 projected sets of constraints. Under the hierarchy test alone, the replay finds **one assignment of pattern masks** for each of the 92 projections with survivors. Every remaining response represented there simultaneously ties for minimum against the entire pool. The script checks all assigned masks and recomputes every cost. These assignments permit different binary resolutions for different patterns. Their existence gives no 95-tip witness tree. It explains why searching harder for simultaneous inequalities among these rivals in these same domains cannot eliminate more classes.

## Extract a shared constraint from a missing pair of alleles

For two biallelic patterns choose one allele in each and suppose no tip carries both. Encode the chosen singleton by +1, the other by −1 and the union by 0. On each leaf the encodings obey `x ≤ −y`. A Fitch join clamps the sum of its children's encodings to the interval [−1, 1]. This function is monotone and odd. Therefore `x ≤ −y` still holds at every parent when both patterns use the same tree. In particular a singleton +1 at one root forces −1 at the other. The code checks all orientations and compares against literal named trees.

The 31 patterns yield 342 constrained pairs. For each target and rival, compute the loss in their maximum stem saving from enforcing one pair's relations. Give the pair an edge of this weight. Any matching gives a sum of losses that must be paid because no pattern is charged twice. The diagnostic subtracts the maximum matching weight from the independent advantage before applying the same strict exclusion test. The pairing control allows every nonempty root mask in each pattern's observed palette. The combined test uses the reachable domains from each box.

In boxes 4 and 7 consider class 8 at cost 302 against class 3 at 301. Independent reachable masks offer class 8 at most two savings, at sites 1626 and 1665. For 1626, the saving requires a T singleton at the root. No tip with T there has A at 1692. Thus the saving forces a G singleton at 1692, losing one change because class 8 offers only A there and class 3 offers A/G. The same argument applies to T at 1665 and A at 891. These two pairs are disjoint. Both possible savings cancel, so class 3 wins strictly. The hierarchy is important because it first removes other opportunities to compensate the difference.

The [weighted diagnostic](A13-weighted.md) then counts how many legal 95-tip trees can give a necessary mask on one discriminating pattern. A stronger test could impose a shared resolution on small blocks of those patterns. Start with boxes 3, 4, 6 and 7. For native use, replay must bind the common cut and observation order, account for work and memory, and preserve the original count whenever the new test is unavailable.

## A14 lead · One of four rare events must happen

This [exploratory pilot](../tests/topology_family/a13_disjunction.py) follows the weighted replay. The targets were selected after inspecting the previous results. It changes only the contributions from boxes 4 and 7. Their 95-tip constraints are identical, including effective bans. The combined test leaves class 10 in box 4 and class 9 in box 7, each with 18,243,225 resolutions of the 40-tip side. No single-pattern requirement in the weighted diagnostic reduces either contribution.

Both classes cost 302 before the stem, one more than class 3. To tie or win, each needs to save at least one change on the stem against that rival. At least one of the following **root Fitch masks on the 95-tip side** must occur.

| Original site | Exact mask or masks | Fraction of legal 95-tip trees |
|---|---|---:|
| 735 | A | ≈0.00662 |
| 891 | A/G | ≈0.01246 |
| 1170 | A or A/T | ≈0.01879 |
| 1692 | A or A/G | ≈0.02567 |

If all four events fail, sites 891 and 1692 each lose one change. Sites 735 and 1170 save zero. Only sites 696 and 1455 could still save one change each. The total saving is at most zero. The pilot checks this strict exclusion directly over all 34 discriminating sites, allowing separate resolutions and ignoring bans for this step.

For counting, restore all bans. Compute each exact marginal count by the weighted recurrence. Let `N` be the legal 95-tip count and `S` the sum of those four event counts. **At most 6.3543%** of these 95-tip trees can participate in an optimum with either target. Overlap can only make the union smaller. The [exact counts](A13-B13/d6-disjunction.tsv) replace two unrestricted contributions in the weighted upper bound by subtracting `2 × 18,243,225 × (N − S)`. The resulting exploratory upper fraction of the full d6 residual is **1.120799 × 10⁻⁵**. This changes neither the score nor any native proof.

An A14 experiment could search for such disjunctions automatically. For a fixed rival, associate each candidate event with its exact marginal count and the loss of maximum stem saving when that event fails. Choose at most one event per pattern. Seek the smallest sum of counts whose losses exceed the rival's slack. This is a covering knapsack problem. Equality alone cannot exclude a tie.

## Reproduce

After [verifying the native campaign](A13-B13.md), run from the repository root. The script rechecks the d6 charts, grammar, dominance witnesses and box multiplicities with the independent response audit. It also writes `d6-cross-boxes.tsv`, `d6-cross-ties.tsv`, `d6-cross-sites.tsv` and `d6-cross-keys.tsv`. Classes are one-based in order of normalized cost then the complete mask vector. The keys file keeps the original DNA masks at the discriminating sites. Tie witnesses apply to the hierarchy test alone. Their nibbles use first-observed state order per pattern, with patterns ordered by first discriminating site.

```bash
set -eu
archive=../ogi-phylo-results/larch3-r21.e5SIe8JE
prior=../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm/run
run=../ogi-phylo-results/larch3-A13-B13.Qmik1IPg/run
out=$(mktemp -d)
python3 -B tests/topology_family/a13_cross.py "$archive" "$prior" "$run/all" "$out"
cmp "$out/d6-cross.tsv" publication/A13-B13/d6-cross.tsv
```

For the four-event pilot run the [weighted replay](A13-weighted.md#reproduce) in the same shell, then run

```bash
python3 -B tests/topology_family/a13_disjunction.py "$archive" "$run/all" "$out" "$out/weighted" "$out/pilot"
cmp "$out/pilot/d6-disjunction.tsv" publication/A13-B13/d6-disjunction.tsv
```
