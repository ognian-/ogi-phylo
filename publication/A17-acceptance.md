# A17/B17 · which receiving contexts changed?

[Independent counts](A17-B17/d10-accept.tsv) · [Temporal intersections](A17-B17/d10-accept-transitions.tsv) · [NNI search](A17-B17/d10-accept-scout.tsv) · [Unions](A17-B17/d10-accept-unions.tsv) · [Prior small experiment](B16-context.md)

**A large increase in the number of accepted trees can leave every existing acceptance class intact.** When we grew the union menu U to the pooled menu P, none of U's 251,001 classes split or merged. Yet 246,711 gained accepting exteriors. Among all occurrences of proper internal clades in the newly accepted trees, **93.95%** were subtrees already accepted elsewhere in U. Counting changes of class alone misses most of this movement.

These are finite d10 families conditional on the named split menus, reference edge, 297 named tips and price 629. The global interval remains 628–629. All counts below refer to distinct named rooted binary trees. Growing these families provides neither a global coverage claim nor evidence that 628 is excluded.

## Comparing the languages

D is the two-founder control from B16. H and F denote the 105 historical and 16 fresh founder panels. P denotes all 121 founders pooled before the two rounds. U is the native unrestricted reprice of the union of H and F's emitted split sets. B1, B2 and B3 add cumulative batches to U selected retrospectively with P. T is a separate 65,536-draw contact experiment starting at U. S starts at P with a different intervention described below. C reprices the menus of P and T together. J reprices the menus of S and T together.

| Transition | Old classes split | New classes combining old classes | New classes with no old subtree | Shared local pairs gaining exteriors |
|---|---:|---:|---:|---:|
| D wave 1 → splice | 233 | 0 | 8,028 | 3,147 |
| D splice → reprice | 0 | 1,353 | 0 | 11,142 |
| H wave 1 → splice | 1,037 | 0 | 21,931 | 7,030 |
| H splice → reprice | 0 | 4,691 | 0 | 28,787 |
| F wave 1 → splice | 2,363 | 0 | 44,229 | 13,371 |
| F splice → reprice | 0 | 12,009 | 0 | 57,018 |
| P wave 1 → splice | 3,411 | 0 | 58,098 | 17,831 |
| P splice → reprice | 0 | 15,329 | 0 | 75,265 |
| H → U | 1 | 0 | 86,934 | 162,445 |
| F → U | 3 | 0 | 80,620 | 169,279 |
| U → B1 | 0 | 0 | 0 | 243,886 |
| B1 → B2 | 0 | 0 | 0 | 245,298 |
| B2 → B3 | 0 | 0 | 7,187 | 232,567 |
| U → T | 0 | 0 | 1,413 | 244,117 |
| P → S | 0 | 0 | 8,192 | 237,236 |

The first two rows reproduce every [B16 column](A16-B16/b16-evolution.tsv). P's splice distinguishes up to five descendants of an old class. Repricing can identify up to six old classes in one new class. The split and merge counts are counts of classes. Several can lie at a single clade. Conversely H and F are incomparable, with one split, three mergers and 36,776 shared pairs with both gained and lost exteriors. The exact H/F intersection agrees with [A16](A16-B16/d10-pool-overlap.tsv). B3 matches P byte for byte including its quotient and supports.

### A smaller constructive recognizer

The [independent C++ audit](../tests/topology_family/a17_accept.cpp) starts from raw state grammars. It recomputes every child partition, conditional Fitch set and internal price over the 312 active columns, the reference-edge score at every root, and all inside and outside counts. Distinct states of one clade must have distinct responses including price. Repeated products and unreachable states fail the audit.

For each raw state at clade A store a sorted row of pairs **(raw sibling state, parent acceptance class)** for every incoming product. Work from roots to leaves. All accepting roots have the same empty exterior. At a fixed clade, identical rows are necessary and sufficient for identical complete accepting exteriors. The immediate sibling has a unique raw state. Its parent clade is determined by the two child clades. Every row entry has a witness because both its sibling and parent are live. If an entry differs, use a tree in that sibling state and a separating parent exterior, proceeding inductively. Rows are compared in full. Singleton clades need no comparison.

Every quotient product must lift to the full Cartesian product of the two raw child classes. The audit checks its multiplicity against that product and verifies identical outside weights within each class. It emits the quotient, reloads it and checks every clade support against the original. The quotient recognizes the finite accepted language. A class can contain several Fitch responses, so the raw responses are still needed to price a newly proposed contact.

On P this takes 473,555 live states and 39,624,968 raw products to **258,188 classes and 3,741,422 products**. Only 35 states beyond one per named clade remain. The quotient TSV occupies 77,564,416 bytes. A straight binary add/product evaluation uses 7,224,953 gates, including the root sum. The [native rectangle comparison](A17-B17/b17-rectangles.tsv) keeps response identities. Its grouped support file agrees byte for byte with the quotient audit. Constructing the quotient visits 72,475,176 incoming entries on nonsingleton state groups. The [memory and time](A17-B17/d10-accept-cost.tsv) include parsing, response checks, sorting, writing and reloading the quotient. The research build is separate from Larch3, and these measurements do not establish an end-to-end speedup.

### Measuring exterior change exactly

Synchronize the two quotients by identical named clades and unordered child partitions. Each synchronized state has two counts. Its inside count is the number of shared named subtrees. Its reverse count is the number of shared accepting exteriors. A nonzero inside count identifies a local intersection even when its shared exterior count vanishes. The root inside count is the whole-tree intersection. Each original class's nonempty images and preimages give the split and merger statistics.

For shared local pair $s$, let $I_s$ count its subtrees, $O_s$ its common exteriors and $O'_s$ the new class's exteriors. Summing $I_s(O'_s-O_s)$ marks old local trees accepted in new exteriors. The complementary marks come from entirely new subtrees. The sum of both is checked against **295 times the number of added trees**. The analogous identity is checked for removed trees, along with the synchronized support identity. These percentages concern marked occurrences and do not assign a unique cause to each added tree.

## Prices for one split and for bundles

Give each new named split weight z and each old split weight one. Evaluate the new quotient with truncated polynomials through degree two, using the ordinary count to recover the tail. A split can appear at most once in a named tree. The reverse pass at zero gives the individual derivatives, whose sum must equal the first coefficient. In a fully repriced inclusion at a common optimum, a derivative counts precisely the new optima available after adding that one split. On restricted splice grammars it describes membership in the observed language. The zero-degree increment detects changed permissions without any new named split. This accounts for every added tree in the four splice-to-reprice steps.

| Transition | New named splits | Positive alone | Added trees | One split | Two splits | Three or more |
|---|---:|---:|---:|---:|---:|---:|
| U → P | 174,222 | 146,478 | 6.89655 × 10¹²¹ | 60.791% | 26.122% | 13.087% |
| U → B1 | 7,324 | 7,324 | 3.36998 × 10¹²¹ | 76.362% | 19.179% | 4.459% |
| B1 → B2 | 139,154 | 139,154 | 3.16687 × 10¹²¹ | 83.819% | 14.099% | 2.082% |
| B2 → B3 | 27,744 | 1 | 3.59700 × 10¹²⁰ | 0.404% | 92.540% | 7.056% |
| U → T | 25,805 | 22,938 | 1.83580 × 10¹²¹ | 83.218% | 14.613% | 2.169% |
| P → S | 16,384 | 0 | 1.66670 × 10¹¹⁹ | 0% | 99.973% | 0.027% |

Of the 27,744 originally nonsingleton purchases, exactly one becomes useful alone after buying the first two batches. Its tiny standalone share and the overwhelming pair contribution give a concrete panel on which to test joint nomination.

## A prospective pair intervention at P

The [scout](../tests/topology_family/a17_accept_nni.cpp) visits every production below a nonroot raw state p. Choose its first incoming product in increasing parent and child identifier order. Recursively choosing the same kind of incoming product up to the reference edge fixes one coherent exterior. Check its score of 629 before testing both NNI orientations between p's children and its immediate sibling. This covers one exterior per state. It does not exhaust all NNI moves of the family.

There were **79,249,842 attempts**, 78,096,216 neutral and none improving. Of the neutral attempts, 610,963 introduced 31,027 distinct previously unseen clades. These are counts of attempts and clades. Retain the first 8,192 distinct new clades in descending pivot state order, sorted child order, and left then right orientation. The search emits a complete witness. Independent Sankoff, a Fitch traceback and a protobuf round trip check its score and topology.

Each retained offer introduces one new child clade with exactly one incoming and one outgoing split. All other clades in its two products were already present. Consequently either split alone has zero gain and each pair has an explicit witness. Native repricing of P with these pairs yields S at **1.278665524 × 10¹²²**, up 0.1305%. This modest increase is valuable as a control with guaranteed complementarity. Selection by first encounter leaves the ranking question open.

### An old-menu prediction for a new package

For a witnessed offer replacing a grouping at $p$ with three existing components $x,y,z$, let $I$ count the old accepted subtrees at a clade and $H$ its marked support. A score available before the reprice is

\[
  \widehat G = \frac{H(p)}{I(p)} I(x) I(y) I(z).
\]

When all four old clades have one accepting class and the new package preserves the boundary classes, this is the exact gain. Every old accepting exterior can be combined with every old choice at each component. The newly introduced clade forces both splits, preventing duplicate attribution. Multiple old classes make the support ratio an average. Subsequent refinement or merger can also invalidate the product. The price of a single witness establishes feasibility at 629 but does not establish stability.

In S the only new classes occur at the purchased clades, and every old class has exactly one image. At a single-class boundary this proves the required stability. In particular any old-split-only exterior for the new package also works with an old subtree at p. Full repricing of P then guarantees that exterior was counted in P. The same argument applies to old-split-only interiors at x, y and z.

A separate pass marks each purchased middle clade and evaluates its inside and outside counts with all other purchases disabled. The sum of the 8,192 resulting standalone gains agrees exactly with the degree-two count above. On the **7,778 packages with one old class at each boundary**, the old-menu product predicts every gain exactly. These packages account for 97.58% of the standalone total.

[Ranking all 8,192 packages](A17-B17/d10-accept-ranking.tsv) gives the following shares of that full standalone total. Inside uses the three child counts, outside uses the support ratio, and joint multiplies the two. Ties keep encounter order. The oracle ranks by measured gains.

| Purchases | Encounter order | Inside | Outside | Joint | Oracle |
|---|---:|---:|---:|---:|---:|
| 16 | 12.825% | 20.939% | 0.026% | **67.716%** | 67.716% |
| 128 | 17.492% | 22.373% | 0.073% | **81.083%** | 81.206% |

This is a retrospective ranking on a menu of already witnessed neutral offers. It measures the part attributable to one package at a time. It does not predict whether an untested move will be neutral, whether the same ranking generalizes to other founders, or how much extra volume comes from buying multiple packages together.

## Combining the interventions

T contains **1.708556072 × 10¹²¹** trees outside P despite being smaller. The exact set union of P and T has 1.447854430 × 10¹²² trees. Repricing the union of their splits gives C with **1.641484053 × 10¹²²**. The extra trees require combinations beyond the literal union.

Repricing the union of S and T gives J with **1.643694360 × 10¹²²** named trees at 629. The literal union contains only 1.449521130 × 10¹²². The independent [one-move study](A17-expansion.md) addresses single NNI coverage separately. The same independent Fitch and support checks reduce J from 505,223 states and 41,249,271 products to 267,343 classes and 3,783,457 products. The synchronized root intersections establish both S ⊆ J and C ⊆ J.

A temporal difference matters even for the paired offers. On P, all 16,384 individual splits had zero gain. After T is combined with P, 166 are already available, **454 of the remaining 16,218 have positive standalone gain**, and 94.264% of the trees newly accepted from C to J still need exactly two new splits. See the [native work and replay costs](A17-B17/d10-accept-native.tsv).

## Replay

Run the [driver](../tests/topology_family/a17_accept.sh) after the expansion replay has produced union, batch1 through batch3, target and combined. It reads the pinned A16 archive, generates the NNI menus and calls native production and verification. The independent oracles require Python, a C++20 compiler and GMP with its C++ headers. They are outside the native build.

```bash
tests/topology_family/a17_accept.sh /path/to/larch3 ../ogi-phylo-results /path/to/expansion new-acceptance
```

[Archive](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/acceptance/) · [Grammar, quotient and support hashes](A17-B17/d10-accept-hashes.tsv) · [Malformed inputs](A17-B17/d10-accept-controls.tsv) · [Intersection costs](A17-B17/d10-accept-compare-cost.tsv). Measurements were collected in stages on a shared host. The driver was checked in stages. A second clean invocation of the complete sequence was not run.

A useful next test would apply the old-menu ranking to a new founder panel, then measure when the class stability assumption fails. Include the price of constructing the old inside and outside counts. Recompute the marginals after each batch, and report both literal union and repriced recombination.
