# A15 · How many one-change sites can one d6 tree explain?

[Native count bound](../src/topology_family_marked.cpp) · [Attachment comparison](../src/topology_family_nested.cpp) · [Integer totals](A15-B15/d6-marked.tsv) · [All 216 boxes](A15-B15/d6-marked-boxes.tsv) · [Stem comparisons](A15-B15/d6-stems.tsv)

**At most 1.167494216102 × 10⁷³ named binary trees attain 853.** This improves the [A14 upper bound](A14-nested.md) by a factor of **152,992,464**. Both bounds concern the entire optimum family under the same d6 observations, tip convention and certified minimum. The number of optima and a grammar containing exactly those trees remain open.

| Rerooted exterior | Upper bound as a fraction of the A12 ledger | Gain over A14 |
|---|---:|---:|
| A14 placement | 7.075329 × 10⁻¹⁴ | 1 |
| [Refined event forest](A15-events.md) | 7.048450 × 10⁻¹⁴ | 1.00381 |
| Marked splits alone | 1.196310 × 10⁻¹⁷ | 5,914 |
| Marked splits with two-change exceptions | 4.624625628146 × 10⁻²² | 152,992,463.773 |
| Per-class minimum with the forest | **4.624625628101 × 10⁻²²** | **152,992,463.774** |

Each row retains A14 whenever it is stronger on a particular class. In the palette control the final bound is 2.161739 × 10⁻²⁰ of A12, a 29,506,226-fold gain over its own A14 result. The gap between these two controls shows how much the count still depends on the quality of the exterior and regional filters.

## Which exteriors are interchangeable?

Compare the 18 pooled responses in each of boxes 3 and 6 on the **same family of retained interiors**. For a fixed exterior, sum its base price and the stem mismatches over 34 distinguishing columns, grouped into 31 patterns by state relabeling. Other charges cancel between exteriors. The sums in `stem-prices.tsv` therefore have a shared offset from whole-tree scores.

For each pattern compute the exact histogram of root Fitch masks, weighting every retained named construction and enforcing the projected constraints. For a pair of exteriors sum the smallest and largest price differences on each histogram's support, including the base offset. If both endpoints vanish the prices agree everywhere. Separately, linearity gives the exact difference in total prices over all interiors. A nonzero difference proves there exists a separating continuation. Equal total prices alone would be inconclusive. Neither test assumes the masks of different patterns are independent.

Each box has **four equality proofs and 149 separations**. In particular classes 3 and 4 differ at site 636 by G versus AG. The interior root is forced to G, so attachment cannot distinguish them. The other equal pairs are 1/2, 9/10 and 13/14. The last differs at 1990. The comparison preserves distinct exterior multiplicities. Equality on this restricted interface does not justify identifying named trees or applying the result after enlarging the interface.

**Three explicit interiors suffice to witness all 149 separations.** The same [three named 95-tip trees](A15-B15/d6-stem-witnesses.tsv) work in both boxes under both filters. Their prices separate 130, 15 and four new pairs in sequence. Reading each class down these three rows gives 14 distinct price vectors, exactly the classes after the four equality proofs. These interiors are legal continuations. They need not occur in any global optimum.

The [witness search](../tests/topology_family/a15_stem_witness.py) checks that all selected regional rules are available in both arms. It resolves the remaining hierarchy using random joins or a comb ending with carriers of a rare color at a distinguishing site. Reject banned clades and reconstruct all Fitch responses from the final named clades alone. Of 512 trials there were 39 distinct separation patterns among legal examples. An exact set cover gives three witnesses on this sample. The minimum over all possible interiors remains unknown. Columns index pooled classes 1–18 in order. Each price includes the exterior base and stem penalties at stored coordinates, with the same omitted terms across the row.

## From a score ceiling to a necessary number of marks

For each of 552 surviving (box, exterior class) occurrences, contract the disjoint A14 regions on the 95-tip side of the cut into named terminals. Keep the product of their named counts, charge the minimum retained price of each region, and take the union of its retained root masks at each site. Also contract required cherries, charging their exact internal changes. Make the exterior a leaf with its own response and base cost. This relaxes every actual choice, even when the cheapest region cannot realize all the new masks together.

The required hierarchy now has at most 47 interior terminals and four internal junctions in these runs. Each junction resolves independently into a rooted binary tree, or equivalently an unrooted tree with an added parent port. For each column find the fewest colors hitting every terminal mask, including the exterior. Add that number minus one to the fixed charges to obtain a lower bound $B$.

For a column with a one-change floor, enumerate the two colors, fixing the exterior's side, and every assignment of ambiguous terminals between them. A one-change realization must display such a separating edge. Discard forbidden and crossing splits. Skip the column if a pendant or mandatory edge suffices, or if a color pair admits more than eight wildcard terminals. This cap skipped no column on the rerooted panel. Every remaining column incurs another change unless the tree displays an explanatory edge. With no legal edge, the extra charge is unavoidable.

Give an edge one mark for each explanation it can supply. Let $q$ count the charged columns and $W(T)$ the marks on a skeleton $T$. Counting several explanations of one site can only weaken the bound. A score of 853 requires

$$
W(T) \ge K = B + q - 853 .
$$

This couples many sites through their **shared displayed splits** without constructing a joint Fitch table.

## Bounding the tail by a small polynomial

Use $F(n)=(2n-3)!!$ for the number of rooted binary trees on $n$ named leaves, with $F(1)=1$. At each junction orient a split to its smaller side, breaking ties away from the parent. Chosen compatible sides form a nested or disjoint family. Temporarily drop the remaining bans. Compute upper bounds on the coefficients $M_r=\sum_T {W(T)\choose r}$ through degree nine.

In order of increasing side size, a marked side $X$ of weight $w_X$ receives the polynomial

$$
Q_X(z)=((1+z)^{w_X}-1)
\sum_{d=0}^{|X|-2} F(|X|-d)\,[t^d]
\prod_{Y\subsetneq X}\left(1+t^{|Y|-1}Q_Y(z)\right),
$$

where the product uses only marked sides at the same junction. Each selected maximal child $Y$ consumes $|Y|-1$ free slots. The remaining factor counts all resolutions at the parent after those children are contracted. Real siblings are disjoint. Allowing extra overlapping or nested siblings in the product adds nonnegative terms. Every true selection of marks is still represented through its actual containment forest.

At the virtual top use the junction's child count in place of $|X|$, include all marked sides, and omit the leading selection factor. The unrooted parent port accounts for the one-slot difference. Multiply the polynomials of all junctions. The constant term must equal the unrestricted skeleton count. For each $1\le r\le\min(9,K)$ the integer bound is $\lfloor M_r/{K\choose r}\rfloor$. Minimize over orders and the unmarked count. The implementation uses exact multiword numerators. Overflow in an edge multiplicity coefficient stops the computation. Saturating an oversized divisor weakens the bound safely.

## Exploit the cost of a third change

At the largest junction choose one representative terminal per child and the exterior. Keep only the two most frequent unambiguous colors, of sizes $a,b\ge5$. On this induced unrooted tree with $m=a+b$ leaves, at most two changes occur on exactly

$$
(2m-5)F(a)F(b)
$$

trees. Indeed, at least one color must form one or two pure pendant groups. Splitting color A into two rooted pieces and attaching those pieces among B leaves gives $F(a)F(b+1)$ trees, including the one-group case via its unique root split. Reverse the colors for $F(a+1)F(b)$. The overlap has three quartet gluings of the two pieces of each color, giving $3F(a)F(b)$. Subtraction yields the formula. Each deleted leaf can be reinserted on any edge, so all induced trees have the same number of extensions. Restore the other junctions as free factors.

Sort these exceptional volumes increasingly. Outside the union of the first $h$ exceptions, each selected column costs at least three. Its extra unit beyond the two already budgeted raises the required marks to $K+h$. Add the union bound on the exceptions to the new moment bound and minimize over prefixes and orders. No independence or disjointness of exceptional events is required.

In box 3 class 4, $B=774$, $q=84$, 36 columns are blocked and 85 distinct edges can pay marks. The first five exceptions use sites 1665, 813, 1035, 1482 and 2166. The threshold rises from five to ten. The best moment order is nine. Multiply by the retained interior multiplicities, take the minimum with the A14 and event bounds **on this class**, multiply by its exterior count and sum across disjoint classes and boxes.

## Replay and next target

The [campaign driver](benchmark-a15-b15.sh) uses `--regions --distinguish --overlaps` with and without `--reroot`. All 15 earlier stages match A14 in each run. The rerooted producer took 10,085,929,022 metered work units and 170,508,598 peak owned bytes. Verification took 10,144,449,985 units and 208,628,452 bytes. A seven-billion-unit limit produced no result. Editing `distinguish.tsv` failed canonical replay.

The [independent calculation](../tests/topology_family/a15_marked.py) reconstructs all splits and moments from the input observations and the previously checked A14 survivors. The [stem audit](../tests/topology_family/a15_stems.py) checks ungrouped columns. The [small oracle](../tests/topology_family/a15_marked_oracle.py) enumerates 11,464 unrooted trees on three through eight leaves, 246 binary characters and 222 weighted panels. The [report](../tests/topology_family/a15_d6_report.py) recomposes all totals. The [forest audit](A15-events.md) has its own controls.

Box **125** now contributes 41.41% of the upper bound. Boxes 4 and 7 each contribute 15.63%, then 3 and 6 each contribute 10.76%. Start by enforcing sibling disjointness selectively at 125 and testing joint two-change exceptions across its two junctions. Measure the effect on all five boxes before extending the polynomial degree.
