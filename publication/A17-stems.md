# A17 · Conditional attachment probes on d6

[A16 baseline](A16-stems.md) · [Native search](../src/topology_family_stems.hpp) · [Continuation counts](../src/topology_family_probe.hpp) · [Totals](A17-B17/d6-stems.tsv) · [Menus](A17-B17/d6-stem-boxes.tsv) · [Controls](A17-B17/d6-stem-controls.tsv) · [Common orders](A17-B17/d6-stem-orders.tsv)

**All 154 nonsingleton menus require T alone at site 166.** The previous observation for 16 expensive menus extends to the rest of the panel, including box 125. We can choose eligible children of the cut and condition their order before pricing the whole resolution. Every surviving menu still has its exact identification minimum of zero or one named question. The probe experiment changes the cost of constructing those questions. The separate `--capacity` calculation determines the improved count ceiling.

## How to derive the condition

A16 computes a difference of two coherent attachment prices on the retained interior family. After folding coordinates with a constant contribution to the difference, some pairs depend on just one observation. For such a pair $i,j$ write $D_{ij}=c_{ij}+d_{ij}(m)$. A simultaneous separator within the menu has to satisfy $D_{ij}\ne 0$ at the same root mask $m$ for every unequal pair of this kind. Intersect their allowed sets, using the exact marginal support obtained with all effective bans.

There are 226 such retained comparisons. In addition to IDs 1 versus 3 and 2 versus 4, boxes retaining six IDs include 1 versus 4 and 2 versus 3. Site 636 is fixed to G. At 166 every one of these 226 differences is 0 on C, 1 on T and 0 on CT. Thus the first moment and the second moment both count precisely the T-only resolutions. In box 8 the T-only event is absent and IDs 1–4 agree throughout. Boxes 4 and 7 each have just one ID. All 78 previous equalities and 718 separations are preserved.

## Construct a witness with a small conditional chart

Use the original retained regional grammar in a box. Choose a named derivation in each block, resolve the other required junctions, and shuffle the immediate children of the 95-tip cut. Reserve six children for the final joins. Prefer a CT carrier, then two T carriers. Give priority to carriers containing T and break ties on the first attempt using the sum of reciprocal response frequencies on varying pattern groups. The search revisits this priority on one attempt in three. Resolve the other children as one prefix. A forbidden clade invalidates that attempt.

Let $S$ index the reserved children still to be attached, $m$ be the current binary Fitch mask, and $b_i$ the mask of child $i$. The current named clade is the cut minus the union of the children in $S$. A banned clade has zero count. Otherwise use

$$
 C(\varnothing,m)=[m=\mathrm{T}],\qquad
 C(S,m)=\sum_{i\in S}C(S\setminus\{i\},\mathrm{Fitch}(m,b_i)).
$$

Changing the terminal test to 1 counts all legal orders. The table uses at most 64 subsets and three nonempty masks, with an upper bound of 720 on any entry. It counts orders of this fixed suffix on one fixed prefix. It makes no claim to count the entire family, and never needs to treat signed inclusion–exclusion terms as probabilities. Walk only continuations with positive count, computing all pattern responses along the path and testing prices on the completed resolution. Each child keeps a single coherent profile throughout. A full scalar replay checks the winning differences before publication. Search failure remains unresolved.

## Work and interpretation

| Filter | A16 draws | A17 draws | A16 prices | A17 prices | A16 stem work | A17 stem work |
|---|---:|---:|---:|---:|---:|---:|
| Palette | 14,768 | 158 | 13,507 | 507 | 1,497,496,985 | 541,843,540 |
| Rerooted | 22,781 | 157 | 20,935 | 434 | 1,510,535,057 | 490,356,853 |

An A16 draw attempts one complete resolution. An A17 draw constructs the prefix and a family of tail resolutions. **Prices** count complete candidate vectors tested, excluding rejected prefixes and including every completed candidate through the first separator. Their counts fell 96.2% and 97.9% respectively. Four palette prefixes and three rerooted prefixes were rejected. In each mode exactly one valid chart per nonsingleton box sufficed. In box 125 the first draw has 600 legal orders. All 600 satisfy the event. Price vector six separates the three groups.

**Stem work** fell 63.8% and 67.5%. There are two contributions. An earlier build used the same conditional search while preserving the original marginal and replay routines. Its work was 1,387,737,939 and 1,333,063,750. The remaining saving comes from reusing calculations. The [archived pilot](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/stems/pilot/) and final runs have identical named probes, moment tables and count ledgers. Whole-command counters include the separate capacity experiment and the small cost of retaining the histograms upstream.

The attachment moments are unchanged byte for byte. The new implementation reuses 757 of 2,227 exact marginals already computed on the same filtered hierarchy at 166 and, where available, 735, 891, 1170 and 1692. Temporary placement queries and relaxed domains never enter this cache. It builds the exposed alphabet only for requested joint tables. The last scalar replay scans the stored variable columns of each chosen regional profile in order and takes invariant states from an already unpacked named tip. The total measured work includes both the search and the moment audit. No omitted moment or weaker agreement test contributes to the saving.

Across the final charts the palette filter has 92,952 legal orders and 89,164 reaching T alone. The rerooted filter has 92,928 and 88,468. In 141 of 154 menus per mode **all** legal suffix orders hit the target. For example, two T-only children and any number of CT children suffice to force T at the root of a comb from every initial binary state. Even where some orders missed the event, none of those orders came before the first separator. The same traversal without the conditional table thus prices exactly the same number of completed vectors on both panels.

To test the selection of children separately, freeze the successful child subtrees and compare four offline choices on each identical bank. Shuffle chooses the first six in a common seeded permutation. Rarity uses inverse frequency on raw differing sites. Carriers favors CT, two T children, and then T-compatible states. Combined applies the carrier priorities followed by rarity. Each arm retries up to 16 times only when the prefix itself is illegal. We inspect all 720 orders of the resulting six children. The native arm has its own seeds and scores grouped varying patterns. These controls are retrospective and reuse child subtrees selected during the search.

| Held child bank | Palette menus solved | Rerooted menus solved | Four-function menus solved per mode |
|---|---:|---:|---:|
| Shuffle | 72/154 | 72/154 | 5/16 |
| Rarity | 38/154 | 40/154 | 16/16 |
| Carriers | 103/154 | 103/154 | 7/16 |
| Combined | 154/154 | 154/154 | 16/16 |
| Native | 154/154 | 154/154 | 16/16 |

The two priorities are complementary. Rarity solves the previously expensive four-function cases while failing most other menus. Carrier selection succeeds more broadly. In the rarity arm, explicitly conditioning the order reduces price tests from 68,031 to 1,857 in palette and from 67,106 to 2,570 in rerooted. Unsolved menus stay in those totals. Once both priorities are present, very few orders need pricing. This is evidence for choosing the children jointly and measuring the added benefit of the table separately.

### Shared orders across menus

The first winning permutation has rank 1, 2, 3 or 10 in the full traversal, including illegal orders. The first 24 permutations all agree on the first two joins. Thus the original search could fix those joins and vary only the last four on these prefixes. For a stronger test, put the 154 menus of each panel in rows, common priority permutations in columns and mark every legal separator. Remove dominated columns and branch on the least-covered remaining row. Iterative budgets starting at one prove the minimum number of templates sufficient for all menus, conditional on those child banks. The reported order minimizes the number of template uses for the selected cover, with ties broken lexicographically.

**Two templates suffice and one is impossible within the 720 common priority permutations.** Ranks 9 and 10 are `542130` and `542103`. Thus on these banks the first four joins can also be fixed, and swapping the last two children suffices. Of the 308 menu and filter instances, 157 work only with rank 9 of this pair, 140 only with rank 10, and 11 with both. Among four-function menus, rank 9 works in all 16 per filter and rank 10 works in one. Box 125 needs rank 10 of this pair in each filter. Trying rank 9 first uses 448 template attempts on the joint panel.

The priority digits refer to **different named children in different menus**. These two rules were discovered from the observed answers. They leave the previous minimum of one actual question per nonsingleton menu intact. For a prospective test, freeze the two orders on a new set of retained grammars and charge fallback to the full conditional chart whenever both fail.

The moment audit accounts for 92.3% of palette stem work and 93.3% of rerooted stem work. A follow-up could retain the full pooled comparison for deciding substitutions, then certify known equalities from the two supports, use the named separator directly for inequalities and request higher moments only for unresolved survivors. The comparison above keeps the complete A16 audit throughout.

## Check the receipts

Use the sibling R21, A13 and A16 archives. The driver invokes the producer and canonical verifier with `--regions --distinguish --overlaps --exact-marks --capacity --witnesses --condition-probes`, with and without `--reroot`. Native execution requires no Python.

```bash
set -eu
out=$(mktemp -d)
tests/topology_family/a17_stems.sh /path/to/larch3 "$out"
for file in d6-stems.tsv d6-stem-boxes.tsv d6-stem-controls.tsv d6-stem-orders.tsv; do
  cmp "$out/$file" "publication/A17-B17/$file"
done
```

[Independent replay](../tests/topology_family/a17_stems.py) checks the A16 moment premise, validates full named resolutions against the retained regional grammars, recomputes prices, reconstructs the T-only condition, follows the retained first-rule backpointers, and enumerates every final suffix ordering including those rejected by the gate. Pass `--full` to the Python audit to rerun the A16 arithmetic and grammar checks in addition to checking their pinned premises. The [small native oracle](../tests/topology_family/a17_stems.cpp) enumerates 19,656 combinations of suffix labels, initial state, target and ban policy for lengths one to six.

`stem-conditions.tsv` records the mask support as a bit set indexed by raw masks, so 256 means the singleton set containing mask 8. The mass column counts the exact event on the whole retained family. The legal and admissible columns count suffix orders in the search. The direct column counts legal orders through the first hit in the same traversal, and tested counts the completed conditional price queries. The suffix column gives named children in winning attachment order, with their original priority digits in the order column. The traversal tries larger digits first. None of these receipts authorizes dropping a different named exterior.
