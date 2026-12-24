# S34 · Direct support through optional separators

A whole rule asks whether two specified clades are **immediate siblings**, and how many optimal trees use that join. On a four-tip alignment each daughter and their union occur among the winners, yet the join occurs zero times. On a single connected piece of omitted markers the same three positive marginals **do** guarantee a positive rule count. The distinction matters when pruning candidates by clade support.

The [standalone C++ index](../tests/topology_family/s34_separator.cpp) conditions the original optimum family on any one clade or whole rule together with marker locks. It returns an exact count, every marker's conditional support and random access to the matching physical trees. The new large tests reach 1,024 bags missing all 1,023 separators. For the heterogeneous fan refused by [S33](S33-separators.md) at 62 arms, the new index succeeds through **102 arms** before reaching its range cap at 103.

[Clade and rule queries](A34-B34/s34-separator-queries.tsv) · [Census](A34-B34/s34-separator-census.tsv) · [Small witnesses](A34-B34/s34-separator-minima.tsv) · [Large connected pieces](A34-B34/s34-separator-large.tsv) · [Exceptional arm](A34-B34/s34-separator-fan.tsv) · [Replay](#reproduction)

## Scope and score

We use the same [alignment class and optimality argument](S33-separators.md#what-is-being-solved). The output consists of rooted unordered binary trees on named tips. Identical observations retain their names. The fixed unary ancestor (UA) contributes its edge cost. We can treat the UA as a leaf and orient the other edges away from it. Count each physical tree once over all its possible optimal ancestral assignments.

One designated column is binary, with the UA's signal color called 0 and the other called 1. Discard the other columns with at most one nonsingleton state class including the UA, charging their constant costs of distinct states minus one. Their sum is $b$. Each remaining column must be binary. Its marker is the set of tips opposite its own UA color. Distinct markers are nested or disjoint, with copy counts $r_e$. Immediate containment with the full set gives a tree $T$ of $m$ bags. Each bag owns the named tips outside its children, including at least one tip of each signal color.

A marker is displayed if its tips form a clade. If $M$ is the set of omitted markers the score is at least
$$
b+m+\sum_e r_e+\sum_{e\in M}(r_e-1).
$$
Indeed, the displayed markers cut the tree into $m-|M|$ pieces, each requiring a signal change. Each omitted marker costs at least two per copy. Displaying every marker attains $b+m+\sum_e r_e$ by joining the two colors once per bag and using color 0 between bags. At this optimum every omitted marker has one copy, costs two and joins bags in a piece paying exactly one signal change. All counts below refer to that original score. An impossible filter yields zero names. It does not trigger reoptimization above this score.

## One query carried through the index

For a clade $A$ label the leaves by membership in $A$ and its complement. For a rule with disjoint nonempty daughters $A,B$ use three labels for $A,B$ and the remaining leaves including the UA. These labels describe the physical query, independently of the signal colors.

A binary tree realizes the query exactly when **each of its edges has a one-label side**. Indeed, the desired region splits form a compatible set. For two or three labels, an edge having multiple labels on each side splits some region on both sides while both sides contain leaves outside it. This crosses a required split. Conversely an edge crossing a required split has multiple labels on both sides. A full binary tree displays every split compatible with all its edges, since it is maximally resolved. For three parts the three incident branches therefore meet at one vertex. This tests immediate siblings as well as clade membership.

### Where to remember the labels

[S33's six states](S33-separators.md#six-boundary-states) describe a piece by the location of its pivot. Root the two signal sides at their unique change. Each omitted marker needs one change on each side. Its half away from the pivot must form a clade on each. There is a common pivot in $T$, with the nearer pivot retained on a tie. Children cut off by displayed markers appear as single branches. The choice of signal change follows S33's smallest feasible distinguished side when the incoming color is fixed, and the unique transition of the incoming branch when both colors are feasible.

* The three displayed states (entry only 0, only 1, or both) transmit a single physical branch. The label sets on the branch and its exterior are fixed by the observations and query. Drop the displayed option if both are mixed.
* A hidden child with its pivot above sends back **two** branches. Remember the ordered pair of label sets on them. A continuation toward a lower pivot takes two exterior branches, also indexed by their ordered label sets. Each set fits in three bits. The two sets may overlap.
* The label set across the stem of any local resolution is the union of the labels on the remaining branches, including the exterior. This lets a parent choose the exact destination of a continuation after assembling its other children. Marker locks delete alternatives before counting.

Each physical assembly has one such labeling. Carrying these sets refines S33's disjoint derivations without adding copies. The edge criterion is local once the labels of each incident unit, including the stem, are known.

### Resolving a junction

Let $D(q)=(2q-3)!!$ with $D(1)=1$. A junction with a mixed terminal unit is feasible only when every other terminal (including the stem if distinct) has the same single label. Then every binary resolution works. With all terminals pure, group the units of each label into a branch. Two groups meet on an edge, three at a vertex. The unconditioned local count on incident group sizes $q_i$ is $\prod_i D(q_i)$ for two or three groups. With only one label, resolve all units below the stem freely.

The [local implementation](../tests/topology_family/s34_separator_query.hpp) keeps the stem explicit. It collapses the other label groups to one unit on the stem side. If the stem is alone in its group and there are two other groups, the split is forced. The restrictions that remove duplicate derivations still apply.

* A distinguished pivot root must have a fixed unit in both children. A collapsed unit counts as transferable only if all its constituents are transferable. With $f$ transferable and $q-f\ge2$ fixed units, first resolve the fixed ones and restore the others in label order by edge subdivision below the root. This gives $D(q-f)\prod_{i=0}^{f-1}(2(q-f+i)-2)$ possibilities. A single fixed unit can stand alone.
* A pivot tie across the parent edge needs the parent-facing unit to be an immediate child on both sides. Count the disjoint alternatives of an indirect parent on the distinguished side, or a direct one there and an indirect one opposite. A parent inside a nonsingleton collapsed unit cannot be direct. A forced split makes that check literal.

Positive integer intervals encode the child choices and local refinements. Reverse propagation gives each child state its number of possible exteriors. A marker's support is the sum of inside times exterior over its displayed states. The sum over all states must equal the conditional count at every bag. Unranking chooses intervals by cumulative endpoints, restores the named assignments and decodes each product by mixed radices. Ranking reconstructs physical branches, the canonical signal position and pivot, labels and interval positions. It checks the recovered ordinal by decoding it again.

## When do separate clade supports suffice?

**One-piece theorem.** Suppose all markers have one copy and all are absent. A rule has positive support if and only if both daughters and their union separately have positive support under those same conditions.

To see this, the whole tree now has one signal split. If the three incident branches of a proposed rule are separately feasible, each is compatible with that split. If one branch contains both colors, the other two must have the same color. If all three are pure, two share a color and the third is the entire opposite side. In either case all nontrivial restrictions can be oriented as a laminar collection of clades on **one** color side rooted at the change. Use the complement of the mixed branch on that side when necessary.

Fix a pivot $p$. The required clades on this color side are the projections of the halves away from $p$ of every edge of $T$. Every projected bag contains terminals. Any refinement of these clades is allowed, and the other color side can be refined independently for that same pivot.

Consider one requested clade $X$ on this side and a marker splitting its terminals into $L,R$. When $X$ lies entirely on one side, either pivot orientation works for this edge. When $X$ intersects both, the away half must lie entirely in $X$. If neither half does, $X$ was never feasible. Otherwise a nontrivial orientation requirement forces $p$ into a component $Y$ of $T$ such that $X$ contains the whole complement of $Y$ on this color side and some but not all of $Y$.

Two disjoint forced components would give two overlapping, non-nested clades. Each clade contains the other's forced component and a proper nonempty part of its own. This contradicts laminarity. Thus every pair of forced components intersects. Connected subtrees of a tree have the Helly property, so a common pivot exists. At that pivot the requested and required clades can all be refined together. This gives existence, without recovering the count from the marginal values.

### The boundary of that theorem

The [smallest examples](A34-B34/s34-separator-minima.tsv) use the first column as signal. The first row is the UA. The first named tip has bit 0. Masks are hexadecimal.

* **Four tips, unlocked.** Rows `AA CA AA CC AC` give six winners at score 3. Daughter `3` occurs once, singleton `4` six times and parent `7` once. The only possible tree with that rule is `3,7,f`, costing 2 on each column. It misses the optimum. The five-tip extension with an extra `CC` already fails for two internal daughters `3,14` and parent `17`.
* **Five tips, one piece.** On that same extension hide the only marker. Among the five survivors, `5` and `a` occur once each, never together. They are disjoint clades on opposite color sides and force opposite pivots. The theorem concerns the incident branches of one rule. It does not allow arbitrary compatible clades to be combined across the two sides.
* **Six tips, fixed markers.** With rows `AAA CAA AAA CCA ACA CCC ACC`, display `30` and omit `3c`. Among nine winners the separate supports of `7,30,37` are 1, 9 and 1. The rule `7,30` has zero support. Even specifying the display status of every marker can leave an obstruction once two pieces interact.

The [literal census](../tests/topology_family/s34_separator_min.py) covers the domain through eight tips up to renaming, dropping constant-cost sites and replacing doubled or heavier markers by required single copies. This last reduction preserves optimal names because every repeated marker is displayed at equality. Enumerate each rooted marker-tree shape once, distribute the extra named tips across all bags and both colors, then choose absent (`-`), open (`?`) or displayed (`+`) for each marker in increasing mask order. A dot means there is no marker. Symmetries can repeat an assignment. The minima are by named tip count within this class.

Independent Fitch evaluation scores every rooted unordered binary topology with the UA edge charged. One pass over topologies per tip count carries the different alignments in separate six-bit lanes. No binary column costs more than four with up to nine leaves including the UA and there are at most four columns per alignment. Native queries cover every clade and every rule with all three marginals positive. The latter include the unsupported joins below.

| Tips | Alignments | Lock settings | Rules with positive marginals | Unsupported joins |
|---:|---:|---:|---:|---:|
| 2 | 1 | 1 | 1 | 0 |
| 3 | 2 | 2 | 8 | 0 |
| 4 | 4 | 6 | 68 | 2 |
| 5 | 8 | 16 | 408 | 18 |
| 6 | 17 | 53 | 2,627 | 188 |
| 7 | 38 | 174 | 14,800 | 1,350 |
| 8 | 88 | 598 | 84,122 | 9,558 |
| Total | 158 | 850 | 102,034 | 11,116 |

Every count agreed, including 178,530 clade requests. All 18,618 candidate joins in the one-piece subset were feasible. Across the whole census no unsupported join had all **three pairwise** co-occurrences of its clades. That last observation is a finite check only.

## Conditioning a large omitted component

Write $S$ for the named tips of signal color 1. Among the original winners, displaying $S$ is equivalent to omitting every marker when all markers are single copies. Each marker and its complement contain both signal colors and hence its display crosses $S$. Conversely omitting all markers leaves just one signal change.

For a separate arithmetic check take $m\ge2$. Bag $v$ has degree $d_v$ in $T$ and owns $k_{v,c}$ named tips of signal color $c$. Write $r$ for the root and put
$$
a_v=d_v+k_{v,0}-1+[v=r],\qquad b_v=d_v+k_{v,1}-1,\qquad
P=\prod_v D(a_v)D(b_v),\qquad F_v=(2a_v-1)(2b_v-1).
$$
Off-pivot, these are the numbers of local units on each side. The root includes the UA. At the pivot one extra unit on each side multiplies the product by $F_v$. Each adjacent pivot tie contributes $P$ and there are no triple ties. Hence the mass displaying $S$ is $P(1+\sum_v(F_v-1))$.

For edge $u\to v$ let $T_v$ denote the subtree below it and $A$ the signal-1 tips in $T_v$. Two more counts follow.
$$
\begin{aligned}
N(A\mid\text{all omitted}) &=P\left(\sum_{p\notin T_v}(F_p-1)+(2a_v-1)\right),\\
N(\text{rule } A,S\setminus A)&=P(2a_u+2a_v-3).
\end{aligned}
$$
The first expression counts names within the all-omitted family. Every exterior pivot qualifies. An interior pivot can qualify only at $v$ with the exterior half a direct child on side 1. Farther inside, a required branch contains the exterior and only part of $A$. At $v$ the direct-child requirement removes the factor $2b_v-1$. Subtract ties between exterior pivots and the one across the edge. For the rule, the symmetric restriction applies on the exterior as well. Only $u,v$ qualify, with a single tie between them.

We chose the edge nearest a half split by named tip count. The [34 panels](A34-B34/s34-separator-large.tsv) compare these expressions with both the index and an [independent signed calculation](../tests/topology_family/s34_separator_oracle.py). The native `sigma` and `split` queries had **no** marker locks. The `side` query explicitly omitted every weak marker. Each largest input has 2,048 named tips, 1,024 bags, 1,024 columns and score 2,047.

| Shape | All omitted | Also clade $A$ | Specific split of $S$ | Positive ranges for the split |
|---|---:|---:|---:|---:|
| Root star | 5,890 digits | 5,890 digits | 5,886 digits | 1,025 |
| Internal hub | 5,886 digits | 5,883 digits | 5,883 digits | 1,028 |
| Balanced tree | 492 digits | 491 digits | 489 digits | 1,028 |
| Path | 8,179 trees | 4,093 trees | 5 trees | 1,539 |

At the root star $A$ is a singleton. The rule still specifies its sister. On the path the rule isolates just five trees from a family of 8,179, despite every tree displaying the same signal split. All four split indexes passed the first, middle and last rank checks.

[Partial filters](A34-B34/s34-separator-conditions.tsv) also retain uncertainty about other markers. On the 2,048-tip balanced tree a clade inside one half has a 734-digit count. Requiring a specific daughter pair there while fixing two marker decisions gives a 730-digit count. The corresponding path counts have 404 and 400 digits. In the 24-tip eight-port control the S33 locks retain 2,021,760 winners. Adding clade `5` retains 581,040. A forced omission of a doubled marker and a signal clade crossing such a marker both give zero.

## The exceptional arm

Each of $d$ child bags has two named tips of each signal color. One distinguished child has an extra color-0 tip. The root has one of each color, so there are $4d+3$ named tips. Every marker has one copy. S33's full prefix product stored six cells per leaf bag and
$$
2\binom{d+4}{4}+\binom{d+3}{3}+\binom{d+2}{3}
$$
prefix cells at the root. At $d=62$ this took the required total to 1,527,156 cells against the 1.5 million cap.

Here we identify a group of children having the same **single query label** over each child's domain and identical vectors of positive state counts, including the boundary labels. For each operation use the occupancy counts of up to four alternatives. If $k_j$ children use alternative $j$, the coefficient includes $h!/\prod_j k_j!$ for the $h$ names in the group. The exceptional child keeps its own choices. For rank access, the fraction of assignments with the next named child in category $j$ is $k_j/h$. Reduce both numbers after selecting it. For the reverse pass, this same fraction of each interval's exterior-weighted mass goes to a particular child in that category. Divide by the category's inside count to get its exterior multiplicity. Thus a repeated vector shares arithmetic while each child retains its own labels, supports and decoding.

For this unrestricted fan the number of positive intervals is exactly
$$
8\binom{d+2}{3}+\binom{d+1}{2}+3\binom{d}{2}+4d.
$$
Each of the two local pivot layers at the root starts with four exceptional choices and $\binom{d+2}{3}$ occupancies of $d-1$ ordinary arms. The layer with incoming color 0 loses $2d$ assignments lacking a second fixed unit on that side. A lower pivot continues either through the exception or one ordinary arm, leaving three choices per other arm. These give the two quadratic terms. Finally each leaf bag contributes six intervals.

| Arms | S34 grouped ranges | Full prefix cells at root | Outcome for the grouped index |
|---:|---:|---:|---|
| 8 | 1,112 | 1,275 | Indexed |
| 32 | 50,016 | 130,339 | Indexed |
| 61 | 325,313 | 1,435,455 | Indexed |
| 62 | 341,186 | 1,526,784 | Indexed, 210-digit count |
| 102 | 1,477,946 | 10,304,944 | Indexed, 387-digit count |
| 103 | 1,521,207 required | 10,701,600 | Range cap reached |

[Measurements and independent totals](A34-B34/s34-separator-fan.tsv) distinguish stored intervals from polynomial coefficients. The prefix control at 61 arms used only 85,523 positive intervals in addition to its prefix cells. At 62 it failed the prefix limit. With no grouping at eight arms the index needed 148,360 intervals and 1,186,496 explicit child references. These comparisons concern storage units. Arithmetic work also depends on integer width.

The [signed fan check](../tests/topology_family/s34_separator_fan.py) starts from S33's inclusive arm weights. For $e$ identical named color-0 tips and two of color 1, in order of incoming 0, incoming 1, both, hidden pair and lower pivot, they are
$$
D(e)\big(2e-1,\;3,\;1,\;1,\;3(2e-1)-1\big).
$$
They count the two color-side resolutions with an exterior unit, their intersection, the two halves, and two parent-facing units less the adjacent tie. Start with all arms ordinary ($e=2$). For each assignment histogram, replace one labeled arm's weight in each category by its exceptional value, averaging over which arm was replaced. The same calculation, marking either the distinguished arm or a second ordinary arm displayed, gives both marker derivatives. This agrees with the index for every successful group run.

Clade and rule controls at degrees 4 and 62 collapse specified identical tips of the exceptional arm. Their common sequence can be restored at zero extra internal cost, and picking any one representative gives the reverse score bound. A specified pair gives $e=2$. A specified three-tip resolution gives $e=1$. The three-tip clade alone has exactly three times that resolution's count. The check compares both conditional support classes as well as total counts and ranks.

### Limits

The index compresses one repeated class per junction. If the largest single-label group exceeds the best identical group by more than three children, it uses [weighted prefix products](../tests/topology_family/s34_separator_prefix.hpp) on that group instead. Other children are handled individually. A query leaving many children with mixed labels can therefore be expensive. The general construction offers no uniform polynomial bound for arbitrary junctions. For total counts or point queries on unrestricted paired stars, S33's dedicated insertion calculations remain cheaper. The S34 unrestricted comparisons stop at degree 64 on those two star series. The 1,023-arm runs above use the stated **conditions**.

The defaults separately cap positive intervals and prefix cells at 1.5 million, terminal product attempts and prefix additions at 24 million, stored individual child references at 12 million and cumulative endpoint integer payload at 512 MiB. The last limit covers only the integer limbs of interval endpoints. Total memory also includes other tables and storage overhead. There are limits of 2,048 named tips and 4,096 columns. [Invalid or exhausted requests](A34-B34/s34-separator-invalid.tsv) include malformed masks, an outside name, an impossible rank and explicit low caps. A budget refusal does not establish an empty set.

## Verification coverage

* In a second [all-query comparison](A34-B34/s34-separator-queries.tsv), 16 inputs with 26 choices of marker locks cover every nonempty clade and disjoint unordered pair of possible daughters, including those with zero marginal support. All 10,838 clade and 237,171 rule counts agreed. There were 11,655 positive questions. For each, the index decoded and ranked the middle name, and Python checked its membership and score. For each internal parent the sum over its daughter pairs equaled its clade count. There were 3,998 unsupported joins with positive marginals. [Witnesses](A34-B34/s34-separator-witnesses.tsv) give separate names for the three marginals.
* The references use the S32 explicit connected-set compiler on smaller inputs. For both ten-tip placements they use the two pinned native S31 grammars from S33, direct and decomposed, which were required to agree on all names again. For each lock setting we selected one high-support nonmarker clade and one rule with two nonsingleton daughters. [Complete restricted expansions](A34-B34/s34-separator-names.tsv) matched all 295,093 returned names and every marker support, with 6,406 external rank requests. Runs can overlap. These are counts of checks.
* [Unrestricted comparisons](A34-B34/s34-separator-junctions.tsv) matched the old total and all 3,839 marker counts across 68 panels. For 37 additional queries, signed evaluation also checked 142 individual marker counts by rerunning with the marker required. Of those counts, 64 were strictly between zero and the total.
* The [signed oracle](../tests/topology_family/s34_separator_oracle.py) reconstructs the marker tree from row signatures. At each step it counts all valid signal positions and subtracts adjacent transitions within the feasible interval, as well as ties of adjacent pivots. A junction with pure label groups uses the product of their double factorials. It explicitly enumerates child categories, including the moving-port subtraction, and forms no native rank intervals. Its assignment cap is 500,000 per call. The special fan check and closed counts handle cases where that enumeration would be excessive.
* Larger nonempty tests use ordinal 0, the integer midpoint and the last ordinal, checked by rank inversion and a separate bit-parallel Fitch pass over the observations. The `probes` field marks count-only calls with 0. Completeness for the largest families rests on the construction and count checks. Physical enumeration is limited to the small controls.

## Reproduction

The [driver](../tests/topology_family/s34_separators.sh) uses Bash, GNU utilities, Python 3.10 or later with the standard library, and the sibling results root containing `larch3-A33-B33.E0k2xWC6/separators`. Prior inputs, counts and native grammar controls are checked against the S33 pins. Quick mode verifies the [deterministic receipts](A34-B34/s34-separator-receipts.sha256), compares published tables and repeats selected independent physical and arithmetic checks. The full audit also rebuilds the C++20 index with GMP and replays acquisition in a temporary directory. Fresh acquisition takes an empty directory.

~~~bash
data=../ogi-phylo-results
out=$data/larch3-A34-B34.5CDG4dw9/separators
t=tests/topology_family
bash "$t/s34_separators.sh" --check "$out" "$data"
bash "$t/s34_separators.sh" --audit "$out" "$data"
bash "$t/s34_separators.sh" /tmp/s34-separators-fresh "$data"
~~~

The [archive](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/separators/) holds the alignment files and deterministic single-query outputs. Batch results are hashed in their tables and regenerated in the full audit. [Clock pins](A34-B34/s34-separator-clock.sha256) cover four observational tables in the archive. They measure native process calls including startup and text output, excluding Python reference computations and validation. Shared-machine clock throttling varied greatly. Use the integer sizes and operation counts for comparisons.

The files start with the zero-based signal column, followed by the UA sequence and one row per named tip. The executable below is a standalone research tool. It leaves the production solver unchanged.

~~~bash
g++ -std=c++20 -O2 "$t/s34_separator.cpp" -lgmpxx -lgmp -o /tmp/s34
/tmp/s34 "$out/inputs/chain.txt" --clade 15 --sample
/tmp/s34 "$out/inputs/chain.txt" --rule 14,1 --sample
/tmp/s34 "$out/inputs/chain.txt" --present 30 --absent 3c --rule 7,30
/tmp/s34 "$out/inputs/twin.txt" --clade 5 --rank 5,7,f --tree 0
/tmp/s34 "$out/inputs/limit-62.txt" --sample
~~~

Each invocation takes one optional `--clade A` or `--rule A,B`. Combine this with individual `--present` and `--absent` marker masks, or `--hidden` for all unit markers or `--separated` for all markers displayed. Masks are lowercase hexadecimal with no prefix. `--tree` takes a zero-based decimal rank. `--rank` takes the comma-separated set of internal masks including the root. `--all N` expands the family only if it fits. Ranks are local to the selected index. `--prefix` and `--ungrouped` are comparison modes whose orders may differ.

The `summary` row gives score, total, bags, product attempts, positive ranges, individual child references, largest grouped set, prefix cells and prefix additions. A `support` row gives marker, copy count, displayed and omitted masses. A `tree` row gives rank and physical name. In `--batch FILE` supply one `A B` in hexadecimal per line, using `B=0` for a clade. Each result echoes both masks with score, support count, product attempts, ranges, largest group and an optional middle witness when `--sample` is set. Consume batch results only after successful process exit.
