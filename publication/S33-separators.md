# S33 · Optional separators at large junctions

On a star with 1,023 marker arms and 2,048 named tips, **36.806% of all optimal trees omit every marker at once**. The expected number of displayed markers is just 0.99927. The same number of tips, markers and sites on a balanced tree gives an all-missing fraction of $5.60\times10^{-482}$. Both results count physical topologies, uniformly over the optimum set.

The [standalone C++ index](../tests/topology_family/s33_separator.cpp) handles both inputs in six boundary states per bag. It never lists the connected sets of missing markers. The star has $2^{1023}+1023$ such sets, including singletons. Its full optimum count has 5,890 decimal digits. The index stores 4,093 positive ranges for its random-access order.

[Growth](A33-B33/s33-separator-growth.tsv) · [Integer counts](A33-B33/s33-separator-counts.tsv) · [Omission probabilities](A33-B33/s33-separator-tail.tsv) · [Point supports](A33-B33/s33-separator-clades.tsv) · [Direct comparisons](A33-B33/s33-separator-native.tsv) · [Reproduction](#reproduction)

## What is being solved?

Use the [S32 domain](S32-separators.md#domain-and-exact-optimum). The input is an unambiguous DNA alignment with a fixed unary ancestor (UA) and the position of one binary signal column. Names are tip positions, including when two rows coincide. The output ranges over rooted unordered binary trees with the UA edge charged. Multiple ancestral assignments for the same tree contribute once.

At the signal, call the UA color 0 and the other 1. In every other column with at most one nonsingleton color class, including the UA, charge the invariant cost of the number of colors minus one. Call their total $b$. Each remaining column must be binary. Its marker is the set of named tips opposite its own UA color. Distinct markers must be disjoint or nested. Equal markers have multiplicities $r_e$.

Order these sets and the set of all tips by immediate containment to obtain a tree $T$. A vertex owns the tips outside its children's sets. Each of the $m$ resulting bags must contain both signal colors among the named tips. A marker is displayed if its set is a clade. The root of $T$ has no marker.

For missing set $M$, marker cost is at least $\sum_e r_e+\sum_{e\in M}r_e$. Cutting the displayed edges gives $m-|M|$ pieces, each containing a path between opposite signal colors. These paths are edge-disjoint. Thus the score is at least

$$b+m+\sum_e r_e+\sum_{e\in M}(r_e-1).$$

Display all markers, join the two color classes once within each bag and connect the exterior branches on color 0. This attains $b+m+\sum_e r_e$. At equality each missing marker has one copy and costs two. Each piece pays one signal change internally. Every subset of the unit markers can be missing. Its multiplicity is the question.

## A law for the number of displayed arms

Give the root bag one tip of each color and attach $d$ child bags, each also a pair of opposite colors. Use one copy of each marker. Write $D(a)=(2a-3)!!$ for the number of rooted binary refinements of $a$ distinct units, with $D(1)=1$.

Suppose $h$ arms are hidden and $k=d-h$ displayed. Delete the $k$ displayed cherries temporarily. The remaining piece has $h+2$ fixed terminals of color 0 including the UA, and $h+1$ of color 1. One signal edge separates the two groups. Each hidden arm has its tips on opposite sides, so its marker is absent and pays two. Its singleton half on each side needs no further resolution. This gives $D(h+2)D(h+1)$ trees.

A displayed cherry can accept either exterior color. Reattach them in label order by subdividing any physical edge, treating the UA as a leaf. Deletion in reverse order recovers every insertion uniquely. Initially there are $4h+3$ edges. Each insertion adds two. The mass at $k$ displayed arms is therefore

$$
W_{d,k}=\binom{d}{h}D(h+2)D(h+1)\frac{D(d+h+2)}{D(2h+2)}.
$$

For $h\ge1$ the successive ratio is

$$
\frac{W_{d,k+1}}{W_{d,k}}=
\frac{1}{k+1}
\frac{h(4h-1)(4h+1)}{(2h-1)(2h+1)(2d+2h+1)}.
$$

The second factor is at most one. Replacing $d$ by $h$ in its denominator already leaves a difference of $4h^2-3h-1\ge0$. At fixed $k$ the factor tends to one as $d$ grows. Hence $W_{d,k}/W_{d,0}$ tends to $1/k!$ and is bounded by $1/k!$. Summing this dominated series gives **a Poisson(1) limit for the displayed count**. In particular the all-missing fraction tends to $1/e$.

| Arms | All missing | Exactly one displayed | Mean displayed |
|---:|---:|---:|---:|
| 3 | 42.203% | 39.791% | 0.78617 |
| 4 | 41.071% | 39.115% | 0.82968 |
| 16 | 37.927% | 36.998% | 0.95371 |
| 128 | 36.932% | 36.860% | 0.99415 |
| 1,023 | 36.806% | 36.797% | 0.99927 |

The [analytic check](../tests/topology_family/s33_separator_tail.py) reconstructs every coefficient by integer division. Its total and first moment agree with the general index's count and sum of marker supports.

## Six boundary states

Retain the [common pivot and tie rules](S32-separators.md#compiling-a-connected-set-of-omissions). Within a piece, root each color side at its single signal change. Each hidden marker must change exactly once on each side, since each contains both marker values. Its half away from the value on the joining edge must be a clade on both sides. The halves **containing** the joining-edge values intersect at a vertex of the piece, the pivot. Disjoint halves would force crossing complementary clades. The intersection property for connected subtrees then gives the common vertex.

Thus every hidden edge is directed away from that pivot. A pivot tie across an edge requires the two complementary halves to be the immediate root children on **both** color sides. Only one such edge is possible. Keep the pivot nearer the incoming vertex.

The new step is to transmit the direction through one local choice per bag. A displayed child presents one branch, or **port**, at its parent. A hidden child supplies a pair of branches or continues the search for the pivot.

| State | What crosses the boundary |
|---|---|
| $O_0,O_1$ | A displayed clade permitting only the indicated incoming color |
| $B$ | A displayed clade permitting either color |
| $H$ | Two branches, one per side, with the pivot above this subtree |
| $Q_0,Q_1$ | The pivot lies below this boundary. Consume a pair of exterior branches, keeping the distinguished color of the original entry |

The root accepts $O_0$ and $B$. The distinguished color in $Q_d$ fixes a convention for choosing the signal edge. Its counts agree for the two colors, but the decoding order can differ.

* In $H$ each hidden child contributes an $H$ pair. Displayed children can use $O_c$ or $B$ when attached on side $c$. Resolve the two local lists independently and return their roots.
* In $O_d$ or $Q_d$, either take the pivot here or select exactly one hidden child to continue in $Q_d$. In the second case resolve the other units and pass those two branches down. A displayed entry supplies a single exterior unit on side $d$. A $Q_d$ entry supplies one fixed unit on each side.
* In $B$ the pivot is here and the incoming port is the distinguished moving port, as explained below.

A marker of multiplicity greater than one can use only a displayed state. For a conditional count, delete the prohibited alternatives at any specified markers. An impossible condition returns zero members of the original optimum family. No new optimum above the original floor is sought.

### Choosing one signal edge per name

The feasible positions lie along the path between the subtrees spanning the fixed tips of each color. Fixing an exterior port's color keeps a prefix or suffix, and permitting both keeps the whole path. Thus the feasible positions form an interval. Each hidden marker already changes in each fixed-color subtree. It cannot change on the path or its port-only side branches. Consequently every movable port belongs at the same pivot, determined by its marker signature.

For an entry allowing only $d$, choose the position with the **smallest side $d$**. At a pivot this means neither child of the side-$d$ root consists entirely of transferable ports. Otherwise a single step could shrink that side or cross the entry, which would allow both entry colors. Count the incoming unit itself as transferable when the pivot is at the entry vertex. If an exterior parent pair has arrived in $Q_d$, its units are fixed.

If the entry permits both colors, there is exactly one adjacent pair of legal positions at which that port changes sides. The common vertex of those two edges joins the two fixed-color sides and a third branch containing the entry together with any other ports moving at that step. This identifies one $B$ derivation. No choice among all legal placements is counted again.

### Counting a junction

At a pivot, temporarily remove the $f$ displayed children in state $B$. Each can be restored by subdividing any local unrooted edge. Let $x,y$ count fixed units on the distinguished and opposite sides, respectively, including the entering units. In $B$ keep the entry separate from $x,y$. Put $R(m,f)=\prod_{i=0}^{f-1}(2m+2i-3)$ for insertion on a tree of $m$ terminals.

| Pivot state | Local weight |
|---|---|
| $O_d$ | $(D(x)-D(x-1))D(y)R(x+y,f)$ |
| $B$ | $D(x)D(y)R(x+y+1,f)$ |
| $Q_d$ | $D(x)D(y)R(x+y,f)-D(x-1)D(y-1)\prod_{i=0}^{f-1}(2(x+y+i)-6)$ |

In the first row the excluded configurations have the entry as a direct child, allowing it to move. In the last row the excluded tie must preserve three edges at every insertion, the central edge and both parent-facing branches. Away from the pivot, $H$ uses two independently rooted sides. Inserting a free port there has $2(x+y+i)-2$ choices because both stems are allowed. On the route to a lower pivot we assign child sides explicitly.

For random access the subtraction is split into **positive** alternatives. With $u$ units, $f$ transferable, requiring a fixed unit in each root child gives

$$
E(u,f)=D(u-f)\prod_{i=0}^{f-1}(2(u-f+i)-2).
$$

Insert the flexible leaves anywhere below the root, excluding the stem. A single fixed unit and no transfers counts once. With a parent pair, allow either an indirect parent on side $d$, or a direct parent there and an indirect one opposite. These are disjoint. The implementation splits the flexible ports among the two sides and, for $B$, the transfer group only when decoding or encoding a requested name.

### Products, support and rank

Each child has at most four contribution types per local operation. At a pivot these are a hidden pair, a fixed port of either color, or a flexible port. On the route to a lower pivot the special category selects the unique continuation instead. Multiply the linear factors, grouping equal occupancy counts. For identical factors, multinomial coefficients keep all named permutations. For different factors store prefix products. Positive terminal weights multiplied by the corresponding coefficients form disjoint rank intervals.

Reverse the products from the root to obtain an exterior multiplicity for each child state. The sum of inside times exterior over the three displayed states is that marker's support. The sum over all six must be the full number of names at every vertex.

To unrank, first select a positive interval. Undo its coefficient product from the last child backward. Choose labeled subsets at each root split by binomial ordinals and use mixed radices for independent resolutions. Orient every resulting edge away from the UA. To rank an external tree, read off the displayed markers, identify the legal signal interval in each piece and choose the nearest valid pivot. The first hidden branch lacking the required downward clades forces a move into that branch. The engine reconstructs the local decisions and checks that unranking reproduces the same physical tree.

## Native clade and whole-rule queries

On unrestricted two-tip-per-bag weak stars the [supplemental operation](../tests/topology_family/s33_separator_clades.hpp) asks for any clade or any unordered pair of its daughter masks. A clade prescribes a two-part split. A rule prescribes three parts, the two daughters and the exterior containing the UA.

Any arm crossing parts must be hidden, except for a singleton clade or the query for that arm's own cherry rule. Handle those directly. A hidden intact pair puts both colors in its part. At most one part can be mixed, as there is only one signal change after displayed cherries are pruned. Hence it suffices to try zero hidden intact arms or choose one part and the number hidden there. A binomial coefficient chooses their labels. This costs $O(d)$ summands.

* With at least two occupied parts, pure parts can be resolved freely. For one mixed part all pure parts must have the same color. Inside the mixed part, the opposite color must be a clade. With $x$ terminals of the common color and $y$ opposite, this gives $D(x+1)D(y)$.
* If only one part contains fixed terminals, put the attachment point on any edge of its fixed-color tree. This gives $(2(x+y)-3)D(x)D(y)$.
* Restore $f$ displayed cherries within an occupied part of size $a$ in $D(a+f)/D(a)$ ways. An entirely free part contributes $D(f)$.

[Every possible query](A33-B33/s33-separator-clades.tsv) through ten tips agreed with the S32 or direct solver's physical support, including zeros. On ten tips there are 388 positive clades among 1,023 possibilities and 3,069 positive rules among 28,501. For instance, the two root tips form a clade in only 105 of 241,596 winners. The two signal-1 tips with mask `5` occur together as a clade in 31,860. The specific daughter pair `5,50` has support 1,890. On each of four larger stars through 2,048 tips, 70 queries check identities including sums over all daughter splits of selected small masks. These larger tests do not enumerate all masks.

## Measurements and boundaries

| Input | Named tips | Largest piece in bags | Coefficient cells | Positive ranges | Optima | All weak markers absent |
|---|---:|---:|---:|---:|---:|---:|
| S32 path-7 | 17 | 8 | 177 | 151 | 595,443 | 53 |
| S32 radial-10 | 20 | 10 | 184 | 150 | 57,572,133 | 3,735 |
| Root star, degree 4 | 10 | 5 | 34 | 17 | 241,596 | 99,225 |
| Internal hub, degree 4 | 10 | 5 | 51 | 35 | 38,274 | 11,475 |
| Eight boundary ports | 24 | 12 | 362 | 204 | 105,407,748,118 | 38,677,095 |
| Root star, degree 1,023 | 2,048 | 1,024 | 8,186 | 4,093 | 5,890 digits | 5,890 digits |
| Internal hub, degree 1,023 | 2,048 | 1,024 | 12,279 | 8,187 | 5,887 digits | 5,886 digits |
| Balanced binary | 2,048 | 1,024 | 26,194 | 21,948 | 973 digits | 492 digits |
| Path | 2,048 | 1,024 | 28,615 | 24,523 | 800 digits | 8,179 |

Each 2,048-tip input has 1,024 columns and score 2,047. A coefficient cell is one prefix monomial of a heterogeneous product, or one final occupancy evaluated directly for identical factors. Ranges count positive intervals across compiled states. Neither counts bits in the integer weights or the cost of processing the alignment.

**Minima within this class.** A degree-four junction requires five bags and at least ten named tips. Both placements above achieve that bound and both exceed the S32 nine-unit pivot limit. The internal hub has one arm toward the UA and three descendant arms. The rest of the inputs in the [panel generator](../tests/topology_family/s33_separator_panel.py) cover asymmetric arm weights, repeated tips, an invariant nonbinary site and permutations of columns, letters and tip order. The five-tip rows `CA AA CC AC AC` with UA `AA` and first-column signal give 14 winners, including two that need a pivot below the entry. On four tips two complete bags allow only a pair at the lower end. A lower pivot then always ties with its parent. Thus five tips suffice and are necessary for the remote-pivot state to contribute.

Even degree three can produce eight ports. A connected component of $k$ vertices of degree at most three has at most $k+2$ outgoing branches plus its entry. Seven outgoing branches need at least five vertices and seven external bags. The [24-tip example](A33-B33/s33-separator-conditions.tsv) achieves this. Holding those seven edges displayed and the four interior ones hidden gives exactly 2,021,760 winners. The eight-port interface exceeds the previous seven-port allowance.

**A real refusal.** A heterogeneous product of $d$ children can have $O(d^3)$ final coefficients and $O(d^4)$ prefix cells. The [boundary series](A33-B33/s33-separator-boundary.tsv) uses two named tips of each color in every arm, plus one extra color-0 tip in a single arm. All four alternatives have positive weights and the child factors differ. The exact cell requirement is

$$6d + 2\binom{d+4}{4} + \binom{d+3}{3} + \binom{d+2}{3}.$$

There are six cells per leaf bag, two unrestricted four-category prefix products at the root and a third with at most one pivot continuation. At 61 arms this takes 1,435,821 cells. At 62 it needs 1,527,156 and the 1.5 million cap rejects the run. The signed count remains available for the latter, without a rank index. The [boundary check](../tests/topology_family/s33_separator_tail.py) sums over the number of hidden, moving and fixed ports and the possible continuation toward a lower pivot. It distinguishes the one exceptional arm from the exchangeable regular arms. The engine also caps positive ranges at 1.5 million, prefix additions at 24 million, tips at 2,048 and columns at 4,096. [Invalid and out-of-budget requests](A33-B33/s33-separator-invalid.tsv) fail explicitly.

## Independent checks

* Across all 74 [panels](A33-B33/s33-separator-growth.tsv), an [independent Python sum](../tests/topology_family/s33_separator_oracle.py) reconstructs the hierarchy from marker signatures. It counts every feasible signal position and subtracts adjacent feasible positions, leaving one per nonempty interval. It subtracts pivot ties separately. For a moving group of $f$ ports its signed factor is $-D(f)$. The intersection of incoming colors uses the positive count of transitions carrying the entry. Differentiating the sums checks all 7,037 marker supports. Exchangeable paired arms use the insertion law directly. All 40 S32 panels also agree with the archived separated, fully hidden and unrestricted counts and every marker support.
* [The small census](A33-B33/s33-separator-min.tsv) covers every rooted unlabelled tree shape through five bags, with one labeling per shape and every assignment of one or two marker copies. The 187 runs yield 859 complete display patterns. Every count agrees with the S32 connected-set calculation. Each conditional answer includes a decoded and rescored tree. [Partial conditions](A33-B33/s33-separator-conditions.tsv) include mixed presence and absence requests and an impossible forced omission of a doubled marker.
* [Whole-language checks](A33-B33/s33-separator-names.tsv) expand and independently rescore 547,213 names across 27 inputs, reject duplicates and check every marker frequency. Nine small cases also use exhaustive four-state Sankoff. Twenty-three sets match S32's sorted-name digests. Both ten-tip junctions match both fresh S31 `--direct` and `--direct --decompose` controls on every name, clade count and whole-rule count. All four completed the native verifier. Each control had limits of 2 billion work units, 768 MiB and 600 seconds.
* The main panels include 1,478 physical rank round trips across unrestricted and extreme conditions, each checked against the original observations by bit-parallel Fitch. At 2,048 tips this means three unrestricted ranks and one per extreme. Large-family coverage and score rely on the construction and lower bound above. Only small panels underwent full physical enumeration.
* On paired bags with all edges weak, there is also a closed check for the largest possible piece. Let $a_v$ be degree in $T$ and let $r$ be its root. With at least two bags the all-missing mass is
  $$
  D(a_r+1)D(a_r)\prod_{v\ne r}D(a_v)^2
  \left((2a_r+1)(2a_r-1)+\sum_{v\ne r}4a_v(a_v-1)\right).
  $$
  The prefactor is the mass with both complementary root splits fixed for any adjacent pivot tie. Each pivot releases one unit on each color side. Summing these multipliers and subtracting one tie per edge gives the formula.

[Clock pins](A33-B33/s33-separator-clock.sha256) cover [panel](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/separators/panel-clock.tsv) and [full-name](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/separators/names-clock.tsv) observations separately. These observations precede the supplemental point-query switch. Panel solver times include startup, parsing, compilation, marker supports, the indicated rank round trips and text output. The unrestricted 2,048-tip runs took 3.7 seconds on the balanced tree and 22.1 seconds on the root star. The latter prints thousands of very large decimal integers. Clock throttling varied during acquisition. Cell counts and exact results are the reproducible comparisons.

## Reproduction

The [driver](../tests/topology_family/s33_separators.sh) uses Bash, GNU utilities and Python with the standard library. The quick check verifies [deterministic pins](A33-B33/s33-separator-receipts.sha256), compares the published tables, and repeats signed counts and physical probe checks on 55 small panels. The deep audit rebuilds the native index and repeats the whole campaign in a temporary directory. Fresh acquisition takes an empty output directory. Both require C++20, GMP with C++ bindings and the frozen S31 executable from the results root. `S33_TOOL` can select a byte-identical copy.

~~~bash
data=../ogi-phylo-results
out=$data/larch3-A33-B33.E0k2xWC6/separators
t=tests/topology_family
bash "$t/s33_separators.sh" --check "$out" "$data"
bash "$t/s33_separators.sh" --audit "$out" "$data"
bash "$t/s33_separators.sh" /tmp/s33-separators-fresh "$data"
~~~

The native index itself only requires C++20 and GMP. Its [input files](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/separators/inputs/) start with the zero-based signal position, then one row for the UA followed by the named tips. The first named tip is bit 0. Masks are lowercase hexadecimal without a prefix. A physical tree is the comma-separated set of internal masks including the root. Ranks are zero-based decimal integers local to the selected family.

~~~bash
g++ -std=c++20 -O3 "$t/s33_separator.cpp" -lgmpxx -lgmp -o /tmp/s33
/tmp/s33 "$out/inputs/twin.txt" --tree 0 --rank 5,7,f
/tmp/s33 "$out/inputs/crown-4.txt" --clade 5 --rule 5,50
/tmp/s33 "$out/inputs/crown-4.txt" --present c --absent 30 --tree 0
/tmp/s33 "$out/inputs/binary-32.txt" --hidden --tree 0
~~~

`summary` gives the optimum score, family count, bags, maximum degree, largest weak component in bags, coefficient cells, positive ranges and prefix additions. Its last three integers partition the count into entry color 0 only with pivot here, entry color 0 only with pivot below, and both entry colors. Each `support` row gives a marker mask, its copy count, then the numbers of names with and without this marker. Each `tree` row gives the rank and all internal masks.

`--separated` forces all markers, `--hidden` omits all unit markers and `--all N` expands only when the family has at most $N$ names. Marker support and conditional ranks apply to the entire compiled class. Arbitrary clade and whole-rule queries are currently limited to unrestricted paired stars. [Archived outputs](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/separators/records/) preserve the chosen ranks and exact marker frequencies. This hosted research executable does not alter the production solver.
