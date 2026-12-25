# S35 · Variable excess at wide junctions

[S34](S34-positive.md) resolved a vertex directly when all its child rows shared a state in every dropped column. A few exceptions could still force a subset calculation over **all** children. The [new program](../tests/topology_family/s35_positive.py) does that calculation on the exceptions alone. In one test it resolved a variable junction with **1,022 children**. The resulting 2,937-digit count is exact, with access to named trees by rank and inverse rank.

The compression depends on the number of exceptions. At a different vertex with just 54 children, six exceptions exhausted the default profile budget. This is a research filter on [positive convex intersections](S33-positive.md). The original native solver is unchanged.

## Local data

Keep the same search by exact failure sets. A trial requires convexity of the retained columns. Each disjoint positive cell then specifies a hierarchy of required clades and a list of forbidden incident pairs at its junctions. From each child of a junction we receive a table indexed by the vector of Fitch sets and the vector of costs on the dropped columns. Each row represents a disjoint, rankable family on that child's original names. Scores include the fixed unary ancestor (UA) edge at the final join.

Set aside each child with several possible rows, and every child mentioned in an active forbidden pair. Among the remaining children take a largest class having the same vector of sets. Call these the ordinary children. Their unique row costs can differ. Their interiors contribute their product of counts and sum of cost vectors independently of the local tree. All other children are exceptional. Keep at least two exceptional children by moving ordinary ones back if needed.

## Why two attachments suffice

Restrict the rooted resolution to its exceptional children and suppress unary vertices. On every resulting edge, including the stem above the root, record **in order from bottom to top** the maximal ordinary subtrees that were attached there. An ordinary subtree of any size has the same vector of sets as a single ordinary child and adds no steps above its units.

Consider one column with common nonempty set $A$. On attaching an ordinary subtree to a current message $B$, Fitch returns $A\cap B$ without a step when the intersection is nonempty. If disjoint, the first attachment returns $A\cup B$ with one step and the second returns $A$ without a step. Further attachments add no steps and change no set in either case. This holds for ambiguous sets as well.

The exceptional subset program therefore makes three choices on each stem, zero attachments, exactly one, or at least two. The last choice explicitly prices two. A forbidden cherry of two children is present just when they meet in the reduced tree with both pendant stems bare. A forbidden cherry involving the exterior is present just when the other endpoint is an immediate child of the reduced root and both that child's stem and the root stem are bare. These tests are exhaustive because all constrained children are exceptional.

At every reduced subset keep the incoming vector, cost vector, the total minimum number $u$ of ordinary blocks and the number $v$ of stems allowed to grow. Sum disjoint alternatives without minimizing partial costs. Join by unordered bipartitions of the exceptional names. At the top, add back the ordinary costs once and weight each row by the exact number of ways to restore the ordinary names. Check that the entire outgoing mass equals the allowed junction count times all incoming masses. As in S34, testing the actual positive excess on every dropped column prevents double counting between trial sets.

## Restoring the names

With $h>0$ ordinary children and $q$ ordered blocks, the number of forests on the $h$ distinct units is

$$
W(h,q)=\frac{q(2h-q-1)!}{2^{h-q}(h-q)!},\qquad 1\le q\le h.
$$

Delete the last name. If it was a singleton block, its position has $q$ choices. Otherwise suppress its parent. The remaining forest has $2h-2-q$ vertices, and the incoming edge at any of them (including a root) can receive the last name. Thus
$W(h,q)=qW(h-1,q-1)+(2h-2-q)W(h-1,q)$, with $W(1,1)=1$ and out-of-range terms zero for positive forest sizes. The formula satisfies that recurrence.

For $v>0$ the restoring factor, excluding the ordinary interiors, is

$$
\sum_{q=\max(1,u)}^h W(h,q)\binom{q-u+v-1}{v-1}.
$$

The binomial distributes the extra $q-u$ blocks over the $v$ extensible stems. If $v=0$, take only $W(h,u)$ when $1\le u\le h$. Concatenate the lists in a fixed postorder of the reduced tree. The excess lengths and the ordered forest then determine each original join. Restricting back to the exceptional tree and peeling off the side branches recovers exactly these data. No left/right ordering of the original binary trees is counted.

For access we select a reduced derivation, a length composition, an ordered forest and the interior ranks. Forest edges are indexed by vertex creation order. On inversion, delete ordinary units in reverse order and record the surviving sibling at each suppression. A forward pass now recovers its slot number without sorting all edges again. The local program keeps a row of $h$ forest coefficients and evaluates the sum once per distinct $(u,v)$ requested at this junction. The number of reduced subsets depends only on the exception count. The number of price rows, joins and integer bits also matters for cost.

## Independent tests

* [Small fixtures](A35-B35/s35-positive-fixtures.tsv) force the compressed path where possible even below degree ten. Four-state Sankoff enumeration and S34 agree on the optimum, actual allocations and **all 23,623 names** on 2,137 fixtures. The compressed code ran at 1,134 junctions on 141 fixtures. It handled 1,164 active bans, 93 children with multiple incoming rows and 21 uses of an ambiguous ordinary profile. Across all fixtures the new run performed 21,669 profile joins against S34's 19,213. Small junctions remain on the old path by default.
* [Local stress tests](A35-B35/s35-positive-junctions.tsv) use 48 junction problems of degree 4 to 9, with and without internal subtrees, ambiguous sets, unequal costs and ordinary or exterior cherry bans. S34's full local subset calculation and the compressed one agreed on the complete post-UA cost distributions for a combined 31,891,816 names. Through degree six we also compared every physical name and price, 14,656 checks including rank inversion. The two methods used 279,140 and 6,450 profile joins respectively. The compressed program also computed 618 forest coefficient contributions. These are counts of operations of different kinds.
* [Wide tests](A35-B35/s35-positive-large.tsv) compare 54 cases against two independent counts below. The unmodified S34 filter refused all 54 under its ordinary settings. Every new count and optimum agreed. All 130 sampled trees passed inverse ranking, binary resolution checks and fresh per-column Fitch scoring. Sampling uses first, middle and last through 128 tips and at 1,024, with just the middle at 256 and 512.

### Crossed columns

Take $k$ binary columns. The UA and $h$ named tips are all A. Add $k$ tips with C in just their own column, then $r$ tips that are all C. Each column's C set is the $r$ shared tips plus its own private tip. The sets cross pairwise, so at most one is displayed. The score is at least $2k-1$, attained by grouping the shared tips together and joining them to a private tip.

For fixed displayed column $j$, let $P$ denote its C clade. Every other column has both states inside and outside $P$ and must spend one step on each side. If the shared tips form a clade this works for all exterior resolutions. Otherwise the state entering $P$ must be C for every remaining column. Indeed a single change inside from an A entry would force the C group to form a clade. On the outside, C at the port requires that port to form a cherry with that column's private tip. With $k\ge3$ this is impossible for all other columns simultaneously.

Write $D(s)=(2s-3)!!$ with $D(1)=1$. For $k\ge3$ the answer is therefore $kD(r)D(h+k)$. For $k=2$ add the cases where the private tip breaks the shared clade inside $P$ and the port is adjacent to the other private tip outside. Per displayed column this adds $(D(r+1)-D(r))D(h+1)$, giving $2D(r)D(h+1)(2h+2r-1)$ overall. This comparison checks multiple simultaneous failures and tied choices of the displayed column.

### Marker stars

A root bag has one C signal tip and $n-3k-1$ A tips. Each of its $k$ children has one A and two C tips. Each binary child marker occurs $k+1$ times. Displaying all markers and paying one signal step per bag reaches $(k+1)^2$. Omitting any marker costs more than the entire available signal excess. We compare against the [S34 signed signal count](../tests/topology_family/s34_separator_oracle.py) on the alignment. Each child can return more than one profile to the root when pricing the dropped signal.

| 1,024 tips | Root degree | Exceptional | Profile joins | Forest terms | Digits |
|---|---:|---:|---:|---:|---:|
| Crossed, $k=2,r=2$ | 1,022 | 2 | 142 | 12,210 | 2,937 |
| Crossed, $k=3,r=2$ | 1,022 | 3 | 2,610 | 45,645 | 2,937 |
| Crossed, $k=4,r=2$ | 1,022 | 4 | 40,300 | 113,260 | 2,937 |
| Marker, $k=1$ | 1,022 | 2 | 71 | 6,105 | 2,937 |
| Marker, $k=2$ | 1,020 | 3 | 1,236 | 15,185 | 2,930 |
| Marker, $k=3$ | 1,018 | 4 | 15,685 | 28,203 | 2,924 |
| Marker, $k=4$ | 1,016 | 5 | 155,546 | 45,099 | 2,917 |

[Guard tests](A35-B35/s35-positive-refusals.tsv) distinguish two limitations. Six marker children produce seven exceptions and exceed the default six. At five children and 64 tips, six exceptions fit but the search exceeds a million profile joins. Both alignments have positive independent counts. Exhaustion gives no infeasibility result. The ordinary path retains the S34 ten-child variable limit, the six constrained-port limit and its twelve-class limit for failure search. The compressed path also limits reduced productions to the configured join budget.

## Reproduction

The [driver](../tests/topology_family/s35_positive.sh) uses Bash, GNU utilities and the campaign Python environment with NumPy for the prior controls. The results root is accepted for the common interface. All test inputs here are generated from the repository. Quick verification checks [hashes](A35-B35/s35-positive-receipts.sha256), published tables, prior fixture digests and the independent large counts. A full audit regenerates in a temporary directory. Fresh acquisition takes an empty destination. [Original process clocks](A35-B35/s35-positive-clock.sha256) for index construction and sampled access with scoring are separate observations.

~~~bash
data=../ogi-phylo-results
out=$data/larch3-A35-B35.uaa3dHT0/positive
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/s35_positive.sh --check "$out" "$data"
bash tests/topology_family/s35_positive.sh --audit "$out" "$data"
bash tests/topology_family/s35_positive.sh /tmp/s35-positive-fresh "$data"
~~~
