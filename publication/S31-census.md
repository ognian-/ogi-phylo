# S31 · How little data can break an all-optima search?

Four named tips suffice to trap a walk at a strict local minimum with a **unique** better topology. Five suffice for a connected set of optima whose observed branching rules also generate losers. Seven suffice even if **every pair of whole branching rules** in the loser has a common optimal witness.

The obstruction scales. For every integer $q\ge1$, the exact least number of tips for a loser to pass all co-occurrence tests on at most $q$ rules is **$2q+3$**. A binary alignment attains it with every row distinct, including the ancestor. The entire optimal set can still be counted and indexed without enumerating all trees. This distinction matters when using an optimal family to propose new trees, verify coverage, or report its size.

[Minimum witnesses by condition](A31-B31/s31-min-claims.tsv) · [Literal scores, neighbors and supporting winners](A31-B31/s31-census-witnesses.json) · [Generator and index](../tests/topology_family/s31_census_path.py) · [Walk panel](A31-B31/s31-census-walk.tsv)

## What is counted

Count named, unordered rooted binary topologies. The branching root is free. The incoming edge from the fixed unary ancestor (UA) is charged at the same unit cost as every other edge. Each site has unambiguous A/C/G/T observations, with an independent choice of internal states. A tree counts once even if multiple assignments attain the minimum. Equal rows keep their separate names.

A **rule** is an unordered pair of daughter tip sets. Their union specifies the parent. Pooling takes the union of rules from all winning trees and permits any recursive assembly from that union. A proper clade has at least two tips and excludes the full set. Neighbors are rooted nearest-neighbor interchanges (NNIs). Each changes one proper clade. A component uses only NNIs between winners.

The [machine-readable table](A31-B31/s31-min-claims.tsv) minimizes the triple **(tips, total sites, maximum alphabet used at one site)** lexicographically. The UA participates in the alphabet. Repeated sites cost their full multiplicity. We include columns with topology-independent scores, such as singleton markers, because they can distinguish otherwise identical rows. Each condition has five versions. In `all` there is no restriction. In `distinct` every observation including the UA differs. In `twins` two tips agree but none matches the UA. In `ancestor` the tips are mutually distinct and one agrees with the UA. In `both` both equalities occur, possibly in the same class.

The table below gives the unrestricted minima with binary and DNA alphabet caps. For these predicates a ternary cap gives the same unrestricted minima as DNA.

| Predicate | Test for failure | Binary | DNA |
|---|---|---|---|
| `clades` | Union of winning proper clades admits a loser | 4,2,2 | 4,2,2 |
| `pooled` | Union of winning rules admits a loser | 5,2,2 | 5,2,2 |
| `islands` | More than one component | 4,4,2 | 4,3,3 |
| `separate` | Multiple winners, all isolated | 4,4,2 | 4,3,3 |
| `combined` | Both `islands` and `pooled` | 5,3,2 | 5,2,3 |
| `connected_pool` | One component and `pooled` | 5,2,2 | 5,2,2 |
| `island_pool` | `combined` and pooling within some component enlarges that component | 5,4,2 | 5,3,3 |
| `pairs` | Pooled loser whose every pair of positive proper clades co-occurs in a winner | 5,3,2 | 5,3,2 |
| `two_rules` | Pooled loser whose every pair of rules co-occurs in a winner | 7,3,2 | 7,2,3 |
| `strict_trap` | A suboptimal tree with every neighbor strictly worse | 4,5,2 | 4,4,3 |
| `unique_trap` | `strict_trap` with a unique global optimum | 4,5,2 | 4,4,3 |

### Examples to test directly

In each example the UA is all A. Masks are decimal, with bit zero for the first named tip. The [encoding](../tests/topology_family/u29_region.py) lists internal masks in preorder with the smaller child mask first.

* **An uphill move is necessary.** On `AAAC CAAA CCCA GCCC` the unique best tree `15,14,12` costs 6. The tree `15,6,9` costs 7 and all four neighbors cost 8. The binary version needs five sites.
* **A connected plateau can hide an incompatible combination.** On `AAC ACA CAA CAC CCA` there are 22 winners at 5 in one component. Pooling gives 24 trees. Both extra trees pass every positive clade-pair check. Changing the tips to `AAC ACA CAC CCA CCC` gives six isolated winners at 5 and 12 pooled trees.
* **Separating the components can still leave errors.** On `AACA ACAA CACC CCAC CCCA` there are eight winners at 7, in components of sizes 4, 1, 1, 1 and 1. Two donors from the size-four component support every rule of `31,30,28,24`, which costs 8.
* **Even entire rule pairs can agree.** On `AC AG CA CC CG GA GC` there are 1,860 winners at 7 in one component, among 10,395 trees. Pooling admits 4,432. Clade-pair checks reduce that to 2,634, whole-rule pairs to 1,928. The loser `127,126,22,18,104,40` costs 8. The [witness file](A31-B31/s31-census-witnesses.json) gives a donor for each of its 15 rule pairs.
* **No duplicates or third state are needed.** With all seven non-AAA binary words of length three in lexicographic order, the 852 winners form one component. Pooling admits 2,208, clade-pair checks leave 1,344 and rule-pair checks leave 1,068. Tree `127,126,124,108,100,96` costs 8. Three distinct one-NNI repairs reach 7 with disjoint sets of altered rules.

## Scope of the census

The [exploratory pilot](../../ogi-phylo-results/larch3-minimal-pilot.HnWA6NNd/README.md) examined the two-site five-tip case. Here the disjoint layers include **932,388 canonical alignments** representing **137,871,648 tip-named character multisets**. We evaluate all **251,995,248** alignment–topology combinations on the canonical representatives. The separate guarded extension below and the walk panel are outside those totals.

| Tips | All sites through width, DNA | Further widths, binary | Canonical | Tip-named |
|---|---|---|---|---|
| 3 | 5 | — | 3,291 | 15,503 |
| 4 | 5 | 6–8 | 216,543 | 4,534,937 |
| 5 | 4 | 5–6 | 551,205 | 56,429,120 |
| 6 | 3 | 4–5 | 157,287 | 72,624,123 |
| 7 | 2 | 3 | 4,062 | 4,267,965 |

Of the canonical inputs, 120,457 overgenerate under rule pooling, 105,043 have disconnected winners, and 30,908 have both. The 13,860,641 correct trees grow to 15,294,477 under pooling. On 17,286 inputs clade-pair checks still admit a pooled loser. On 77 inputs even rule-pair checks fail. There are 26,826 inputs with a strict trap, including 10,313 with a unique optimum. These totals describe the finite layers and their chosen symmetry convention. They carry no frequency interpretation for natural alignments.

### Enumeration and cross-checks

[The enumerator](../tests/topology_family/s31_census.py) represents a column as a set partition of the UA and tips. Renaming colors independently at each site gives a restricted-growth word beginning with 0. The UA stays fixed. Sort the multiset of columns by the size of the UA class, the sorted sizes of the other classes, then the word. Simultaneously permute tips across all sites. For each shape, retain only the lexicographically least sorted multiset under the stabilizer of the earlier shapes. An improving permutation of a sorted prefix continues to improve it when larger columns are appended. Multiplicities are unrestricted.

The weight for restoring names is $n!/|\mathrm{Stab}|$. Both measures still identify site permutations and independent site color renamings. For $N$ possible words and width $w$, the weights must sum to $\binom{N+w-1}{w}$. For the unweighted count, the enumerator also computes the Burnside sum over the actual cycles of the column action.

[The independent check](../tests/topology_family/s31_census_verify.py) uses conjugacy classes of tip and color permutations. For a tip permutation $p$ including a fixed UA and a color cap $k$, the number of fixed partitions is

$$
f(p)=\frac1{k!}\sum_{h\in S_k}\prod_{\ell\in\mathrm{cycles}(p)}
\left|\mathrm{Fix}(h^\ell)\right|.
$$

Here each cycle contributes its length $\ell$, with repetition. To count fixed multisets use $H_0=1$ and $wH_w=\sum_{j=1}^w f(p^j)H_{w-j}$, then average over tip permutations. Dividing $H(z)$ by $H(z^2)$ counts multisets with no repeated columns by separating the odd multiplicities. An independent Stirling-number inversion over equal-row partitions checks all four equality strata with tip names restored.

[The scorer](../tests/topology_family/s31_census_core.py) generates trees by disjoint root splits, each with a designated smallest bit on one side. It sums Fitch site scores using one byte per tree, with a checked $nw<127$ bound for comparisons. It computes the exact minimum set, the NNI graph and its strict local sinks. Grammar sizes use sums of products of daughter counts. Pair tests enumerate the candidate assemblies and query co-occurrences in the original minima. A second implementation uses leaf insertion, Sankoff scoring, one-clade deletion signatures and explicit set membership on the extreme witnesses.

[Layer counts](A31-B31/s31-census-orbits.tsv) · [All strata](A31-B31/s31-census-summary.tsv) · [Totals by alphabet cap](A31-B31/s31-census-totals.tsv). The cap totals are nested, so sum the disjoint layers for whole-study totals. The active-only measure keeps alignments in which every column has two or more nonsingleton classes. It recovers the pilot's 10,585 named five-tip DNA pairs, 1,335 pooling failures and 60 disconnected cases, all 60 overgenerating.

## Proving the minima

A finite scan in width alone would leave open every larger width at a smaller tip count. The following exclusions apply at **all widths**.

* At most three tips give a complete NNI graph and at most one proper clade. Neither disconnected winners nor a strict suboptimal sink nor an error from clade pooling can occur.
* At most four tips, pooling complete rules is exact. A mismatch needs an interior with at least three tips and a choice of two exteriors, requiring at least two additional tips.
* For an arbitrary $q$, consider the internal vertices of a candidate binary tree with their connecting edges. They form a tree on $n-1$ vertices. Each edge represents a proper clade. The smaller side of the vertex bipartition meets every edge and has size at most $\lfloor(n-1)/2\rfloor$. The rules at those vertices reveal every proper clade, either as parent or as daughter. These clades determine the candidate. At $n\le 2q+2$ at most $q$ co-occurring rules therefore suffice to force a winning candidate. This gives the lower bound seven for `two_rules`.

### What equal rows change

The [guard audit](../tests/topology_family/s31_min_guard.py) checks [47 multiplicity shapes](A31-B31/s31-min-guards.tsv) at four through six tips, recording the UA class first. Write $e=0$ for `all` or `distinct`, $e=1$ for `twins` or `ancestor`, $e=2$ for `both`. Repetition raises the tip floor to $4+e$ for disconnected winners and strict traps, and $5+e$ for `pairs`. At $e=2$ it also raises the `clades` floor to five and the `combined` and `island_pool` floors to six.

Keep the UA and one representative from every other distinct row class. Restriction and suppression of degree-two vertices cannot increase any site score. Conversely, expand a compressed tree by attaching duplicate leaves at their representative, with copies of the UA attached along its incoming edge. This preserves the score. Thus the minima agree. Every expanded winner restricts to a winner for **every** representative choice and pays zero extra at **every** used character.

1. For a character $c$, let $V_c$ be the full trees with zero extra for that character on every such restriction. Every possible winner of an alignment using $c$ lies in $V_c$. The audit checks each relevant tree outside $V_c$ against the union of projected terms from $V_c$. For four tips with at most three row classes it always lacks a proper clade. For five or six tips with at most five classes it always lacks a rule or a proper-clade pair. The latter test covers six tips only under `both`. A candidate passing the respective test against the actual winners must therefore pay zero extra on all columns. Its compressed restriction is winning too. With at most five classes including the UA there are at most two required proper clades on the restriction. Lift those to clades of the candidate, find a winner with that pair, then restrict it to recover the same compressed tree. With at most three classes the compressed tree is unique.
2. With at most four distinct rows including the UA, all compressed character prices are constant across resolutions except the three quartet splits. Each such split has prices 1,2,2 in some order. The reduced winners are the supported splits with largest multiplicity, or every resolution when none occurs. Vary the support of all columns and every possible tied maximum. Intersect the corresponding $V_c$ sets and require the reduced winners on all restrictions. This exhausts full optimum sets for arbitrary multiplicities. All 341 sets across the tested four- and five-tip shapes were connected.
3. For each proposed strict trap in these same shapes, a direct comparison of all possible site prices either finds a neighbor never more expensive, or checks each compressed rival. In that second check, either the candidate already costs no more than the rival on every character, or a full neighbor does. Summing with any nonnegative multiplicities rules out a strictly trapped loser.

For each of 11 events, three alphabet caps and five row conditions, the [165 claimed minima](A31-B31/s31-min-claims.tsv) meet the corresponding tip floor. At that tip count all shorter widths were exhausted through the requested cap and all smaller alphabets at the attaining width were exhausted. The [first hits in the main layers](A31-B31/s31-census-first.tsv) differ in two entries. At six tips with both kinds of repeated row, a supplemental search fixed equalities on the UA and a pair of non-UA tips and enumerated 316,251 four-site multisets on the five remaining positions. It found 72 unique-optimum traps. One has tips `AAAA ACCC ACCC AACG CCGA CGGG` with UA `AAAA`, optimum 8 and a sink at 9. For this supplemental witness only the shorter DNA widths and binary width four are needed for minimality.

## A sharp obstruction for every order of rule testing

Fix $q\ge1$, put $m=q+1$, and name the $2m+1$ tips in order. The [path generator](../tests/topology_family/s31_census_path.py) uses one alternating site and $q$ binary markers. The UA is all A.

* The alternating site reads C,A,C,A,…,C. Call tips $2i-1,2i$ module $i$. There is one extra C tip at the far end.
* Marker $j$ is C precisely on tips $2j+1$ through $2m+1$, for $1\le j<m$. Use $r\ge1$ identical unit-weight copies of **each** marker.
* Optionally add one singleton column with C only on tip 2 and one with C only on the last tip. This adds exactly two changes and distinguishes every row including the UA. Let $b=2$ with these columns, otherwise $b=0$.

### Optimum and compulsory separators

View the UA as a labeled terminal of the unrooted tree. A marker costs one iff its C suffix is a clade. Each absent suffix costs at least two per copy. If $d$ suffix clades are absent, cut at the $q-d$ displayed suffixes. The nested cuts leave $m-d$ segments. Each contains at least one full module. Pick its C-to-A path in each segment. These paths are edge-disjoint, forcing at least $m-d$ changes at the alternating site. Thus

$$
\mathrm{score} \ge m+rq+b+(r-1)d.
$$

When every separator is displayed, each module has two ports and two named tips. Its three possible quartet resolutions are **L**, passing the C then A tip from left to right, **G**, passing A then C, and **X**, the pair as a cherry. Along the alternating site each module needs one change between its two tips. At that one-change price, equal port colors are possible on all three resolutions. The transition A to C is possible only at G, and C to A only at L. Port colors have to agree across the cuts at equality.

An explicit upper witness is **G followed by $q$ copies of L**. Transition at the first module, keep C thereafter, and charge each marker once. This attains $m+rq+b$ for every $r$. For $r\ge2$ all separators are compulsory at the optimum. The winners are exactly the module words containing a G, so the count is $3^m-2^m$. They are connected by NNIs since we can turn any other module into G while preserving an existing G. The pooled grammar permits all $3^m$ words because any local choice occurs in a winner with a G elsewhere.

### Why $q$ tests fail

Every word using only L and X costs exactly one extra. The lower bound follows from the missing A-to-C transition and the upper bound by keeping A through the modules and paying one change at the last tip. Switching any single module to G is an NNI and gives a winner. Across the $m=q+1$ possible repairs, the removed and added rules are disjoint between repairs. Each repair changes two internal rules within its own module and leaves all interfaces unchanged.

Hence for every selection of at most $q$ candidate rules there is a winner containing them all. Even if the tests ask for presence **or absence** of individual rules or clades, one repair still agrees with all the answers, because any such question distinguishes at most one repair from the loser. The argument works also at $r=1$, where additional winners exist. Combined with the bipartition lower bound, the minimum tip count is sharp. The result concerns testing a candidate by co-occurrence of bounded-size subsets. It makes no impossibility claim about algorithms that retain extra states, inspect the alignment, or combine global constraints.

[Changed rules by module](A31-B31/s31-census-rule-tests.tsv) · [Priced controls to 127 tips](A31-B31/s31-census-paths.tsv)

## Exact construction with one copy per marker

At $r=1$, omitting a separator may save one change on the alternating site and pay exactly one extra on the missing marker. Keeping only the separated words would lose optimal trees. The following construction also handles this case, including direct access by rank.

At equality each absent marker costs exactly two. Each segment has exactly one alternating-site change, with no change across a displayed cut. Replace its two exterior parts by left and right ports. For a marker internal to the segment, the exterior at each port has a single marker state, A on the left and C on the right. Contracting such a part to a leaf preserves the minimum. The alternating-site port states will instead be matched across consecutive segments.

Record the **set** of feasible ordered port-color pairs at the one-change price for each segment topology. A segment of length one has the three relations described by L, G and X. For length $s\ge2$ the complete inventory is as follows.

| Feasible relation | Number of distinct relations | Topologies per relation |
|---|---|---|
| One ordered pair | 4 | $8s-13$ |
| Both choices of entry with one fixed exit | 2 | 1 |
| Both choices of exit with one fixed entry | 2 | 1 |

**Counting at fixed port colors.** The one alternating-site change separates an A side and a C side, joined by a bridge. Each side contains one tip per module and whichever ports have its color. At every internal marker both marker values appear on both sides. A score of two therefore requires one change on each side and none on the bridge. Root the sides at the bridge. If the bridge has marker state C, the prefix through that cut must form a clade in both sides. With bridge state A, the suffix must be a clade on both. An earlier suffix and a later prefix would cross. There is a pivot $k$ from 0 to $s-1$, with prefix clades at cuts 1 through $k$ and suffix clades at the remaining cuts.

On each side nesting fixes the entire order inside the prefix and suffix blocks, with the appropriate entry or exit port included. The remaining units are those nonempty blocks and the tip of module $k+1$. For an interior pivot each side has three resolutions, giving nine products. At either endpoint only the side with the relevant port has three resolutions, giving three products. Adjacent pivots share exactly one product because both complementary clades must be present at their common cut. Nonadjacent pivots cannot overlap. The result is $6+9(s-2)-(s-1)=8s-11$ topologies for fixed port colors.

**Removing multiple assignments.** If the left port can change color with the right color fixed, the two separating edges differ only by the left port. That port must attach on the bridge between the two cores. Every internal marker has already used its two changes in the cores, so the bridge has the left port's marker value A. All suffix clades are forced, giving one tree per fixed right color. The mirror argument gives one per fixed left color. The pairs AC and CA cannot both be feasible since their splits cross. The pairs AA and CC would require both ports between the cores, forcing a third marker change between ports. Each fixed pair therefore loses exactly two shared trees to the two-element classes. This proves the inventory.

**Counting and indexing.** Start with possible entry set {A}. For each segment apply its relation to the current set of possible colors, discarding the empty set. Accept if the final set contains C. The boundaries are exactly the displayed markers, so the segmentation is unique. Propagating the set counts a topology once even when many internal assignments work. For a remaining length, choose a first segment length, relation, local named resolution and admissible suffix. Each choice gets a consecutive interval of ranks, whose length is its suffix count. To invert, take the first displayed suffix, collapse it to the right port and look up the segment.

For a faster count write $A,C,D$ for the generating functions in the number of modules, starting from {A}, {C}, or both colors. Put $h=z^2/(1-z)$ and $p=4z^2(1+z)/(1-z)^2$. The inventory gives

$$
A=2zA+(z+h)D+p(A+C),\quad C=1+2zC+(z+h)D+p(A+C),
$$
$$
D=1+(3z+2h)D+(2p-h)(A+C).
$$

Solving gives

$$
A(z)=\frac{z+z^2+z^3-4z^4}{1-9z+21z^2-23z^3+28z^4-20z^5}.
$$

The coefficient of $z^{q+1}$ counts the weak-marker optima. `fast_count` reduces a monomial modulo the degree-five characteristic polynomial by squaring. This takes logarithmically many integer operations, with integer sizes growing with the output.

| Tips | $q$ | One marker copy | Two or more |
|---|---|---|---|
| 5 | 1 | 10 | 5 |
| 7 | 2 | 70 | 19 |
| 9 | 3 | 439 | 65 |
| 15 | 6 | 98,496 | 2,059 |
| 27 | 12 | 4,798,466,043 | 1,581,131 |
| 63 | 30 | 553,749,750,989,291,033,294,776 | 617,671,248,800,299 |

[Literal enumeration](A31-B31/s31-census-path-audit.tsv) checks the full named sets through nine tips. [The independent native comparison](A31-B31/s31-higher.tsv) agrees on all 98,496 names at 15 tips. The [path audit](../tests/topology_family/s31_census_path_check.py) checks concrete segment relations through length six, all ranks through $q=3$, and deterministic [rank samples](A31-B31/s31-census-ranks.tsv) on larger cases. It compares the transfer calculation to the fast count through $q=256$ and the scalar recurrence through [selected orders up to 4,096](A31-B31/s31-census-recurrence.tsv). These large values are exact counts for the constructed family. They do not imply that a general-purpose solver can enumerate arbitrary alignments at those sizes.

## Automated minimization and the walk panel

[The minimizer](../tests/topology_family/s31_min.py) holds the UA fixed as a named row. It tries deleting each tip, deleting one physical column, merging two symbols within a column and dividing the normalized column multiplicities by their common divisor. After rescoring all trees, retain only moves preserving the predicate and requested row condition. Choose the smallest next instance by tips, width, maximum colors, summed colors and row strings. Stop when every move fails.

[The 670 edit tests](A31-B31/s31-min-edits.tsv) give [40 visited states](A31-B31/s31-min-steps.tsv) on ten inputs. Eight finishes match the certified minimum dimensions. The other two are [local minima](A31-B31/s31-min-results.tsv). In particular, a four-tip binary trap at width five cannot introduce a third color under these edits. A smaller ternary trap at width four exists under the same DNA cap. A second example stops at five ternary sites for disconnected winners, while three suffice. Exhausting the immediate edits alone proves neither global claim.

The [input protocol](../tests/topology_family/s31_census.txt) fixed the synthetic panel before the census. The 16 ordinary cases are diagnostics, including four examples from the pilot, eight structural witnesses and four planted pairs with private columns. With one or more indicator sites per block, restriction gives a lower bound equal to the sum of the two private minima plus the indicator costs. Displaying both blocks and attaching arbitrary winning interiors attains it. The [complete enumeration](A31-B31/s31-census-histogram.tsv) checks the product sets directly. For example, the ten-tip double cycle has 36 isolated winners and 144 rule-pooled trees.

For the 12 held cases take seven, eight or nine tips with (sites, alphabet) equal to (6,2), (8,3), (10,4) or (12,4). Keep every independent random draw including repeated rows. Use a separate seeded sequence of uniform edge insertions for the start. Deleting the last tip inverts each insertion, so this gives a uniform named rooted binary topology. The [panel](A31-B31/s31-census-walk.tsv) gives input rows and starts through column `start`. The remaining columns are offline labels. Only the diagnostic cases use designed starts or selected examples.

| Split | Inputs | Trees scored | Winning trees | Components | Pooled trees | Inputs with disconnected winners | Inputs overgenerated |
|---|---|---|---|---|---|---|---|
| Ordinary | 16 | 38,649,420 | 154 | 92 | 336 | 11 | 10 |
| Held | 12 | 8,690,220 | 117 | 38 | 294 | 3 | 4 |

For example, the held case `random-9-8` starts at 34. Its 34 winners at 29 form 15 components, and rule pooling permits 170 trees. A search that finds a best score still needs a separate coverage check to report all optima.

## Reproduction

Use the repository Python modules and the Python standard library. The [archive](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/synthetic/) contains the 932,388-row orbit ledger and all 271 winning trees for the walk. The [checksums](A31-B31/s31-census-receipts.sha256) bind both and the compact tables. From the repository root, run

~~~bash
t=tests/topology_family
data=../ogi-phylo-results
out=$data/larch3-A31-B31.hrSfmI5A/synthetic
bash "$t/s31_census.sh" --check "$out" "$data"
~~~

The check reads the archive, verifies hashes and reproduces the independent totals, witness scores, guarded exclusions, reductions, walk starts, winner checks and symbolic path tests. Full generation also repeats the orbit scan, exhaustive walk histograms, extra four-site search and unrestricted path enumerations. It requires an empty output directory.

~~~bash
bash "$t/s31_census.sh" /tmp/s31-census-fresh "$data"
~~~

For a custom reduction use 3–7 named tips and positive width $w$ with $nw<127$. Pass a new destination. The input must already exhibit the requested predicate.

~~~bash
python3 -B "$t/s31_min.py" "$out" --event unique_trap --bound 4 \
    --ua AAAAA --tips AAACC AACAC CCACA CCCAA --dest /tmp/s31-local
~~~

For a weak-marker example and a random-access check, run

~~~bash
PYTHONPATH="$t" python3 -B - <<'PY'
from s31_census_path import Family, fast_count, path, topology
from s31_census_core import price
rows = path(6, copies=1, distinct=True)
family = Family(6, copies=1)
assert family.count == fast_count(6, 1) == 98496
tree = family.unrank(173)
assert family.rank(tree) == 173
assert price(rows, tree) == price(rows, topology("GLLLLLL")) == 15
assert price(rows, topology("LLLLLLL")) == 16
PY
~~~
