# S35 · Pairwise support for a whole rule

**Theorem.** In the [optional-separator alignment class](S34-separators.md#scope-and-score), fix any locks on which markers must be displayed or omitted. Let $A,B$ be nonempty disjoint named daughter sets and $U=A\cup B$. There is an optimal tree joining exactly $A$ to $B$ if and only if each of $(A,B)$, $(A,U)$ and $(B,U)$ occurs together in an optimal tree under those locks. The three witnesses may differ.

This settles the pairwise question left open in [S34](S34-separators.md#the-boundary-of-that-theorem). Two pair tests can pass at four tips while the join fails. For three **arbitrary** compatible clades, all three tests can pass at six tips while the triple fails. There is also a [direct construction](../tests/topology_family/s35_separator.py) for one rule that needs no pair counts.

[Physical census](A35-B35/s35-separator-physical.tsv) · [Larger grammar checks](A35-B35/s35-separator-grammar.tsv) · [Boundary examples](A35-B35/s35-separator-boundary.tsv) · [Several omitted components](A35-B35/s35-separator-large.tsv) · [Replay](#reproduction)

## What is assumed

Regard the fixed unary ancestor (UA) as an extra leaf. The physical names are rooted unordered binary trees on the other leaves, oriented away from this leaf. A designated binary signal uses colors 0 and 1, with UA color 0. Drop columns with at most one nonsingleton state class after charging their constant costs. Each other column must be binary. Its marker is the set opposite its own UA state. The distinct markers form a laminar hierarchy. The resulting tree $T$ of bags has at least one directly owned named tip of **each** signal color at every bag.

The population is the **original optimum** filtered by the locks. A repeated marker must be displayed. Each omitted unit marker costs two and joins bags in a connected piece. The displayed markers separate the pieces. Each piece pays exactly one signal change. These facts follow from [the score bound](S33-separators.md#what-is-being-solved). The argument below concerns existence. It neither recovers the joint count from pair counts nor reoptimizes above that score.

We use the [pivot description](S33-separators.md#six-boundary-states). In a piece, retain its owned tips, the UA if present, and one terminal port for each adjacent displayed edge. The port stands for all leaves beyond that edge. Choose a color for each port, the same at the two ends of its displayed edge. At the single signal change, the two color classes are separated. On each color side, root at that change. For some common pivot bag $p$, the half of each omitted edge away from $p$, projected onto that color, must form a clade. Conversely any binary refinements of the two projected hierarchies at one pivot work.

Every bag contributes a fixed tip on both sides. Thus the projected clades exist even with arbitrary port colors. In particular any unconstrained neighboring piece can accept either color on its connecting port. For existence, ties of pivots and multiple assignments on a single physical tree cause no difficulty.

## Proof

Give leaves the three region labels $A,B,E$, where $E$ is everything outside $U$, including the UA. The desired join is equivalent to displaying all three region splits. In a binary tree their three branches meet at a vertex. Write $X,Y,Z$ for a permutation of the labels. A region is **mixed in signal** when it contains both signal colors. This is separate from a side of a marker containing several region labels.

### Step 1. Find the piece containing the proposed vertex

A marker with multiple labels on each side crosses at least one region split. Indeed some label must occur on both sides, and each side also has another label. No displayed marker can cross any region split present in a tree. If such a marker is required displayed, even the three marginal supports cannot all be positive.

For every marker allowed to display with just one label on one side, point toward the other side. That other side has at least two labels. The intersection $K$ of the indicated bag subtrees is nonempty and connected. Any two intersect since two single-label exteriors cannot cover all three labels. Connected subtrees of a tree have the Helly property. When there are no arrows take all of $T$.

Call $K$ the center. Each edge leaving it has a single-label exterior. Its interior edges are either locked omitted or have multiple labels on both sides. No edge with multiple labels on both sides can lie outside the center, since it would then have a side contained in a single-label exterior.

Consider a witness for some subset of the queried splits in which all edges inside $K$ are omitted. Its piece containing $K$ gives a witness **restricted to $K$** as follows.

* At each outgoing edge already displayed, retain the corresponding port.
* At an outgoing edge omitted in the witness, prune its exterior except for one owned tip in the first exterior bag. Suppress degree-two vertices and use the surviving tip as a port of its original color. All exterior leaves had its label. Each witnessed region split therefore survives as a split of this restricted tree, possibly an edge to a single port.
* Project the old pivot to the nearest bag of $K$. Every edge inside $K$ has the same orientation as before. Its two projected away halves restrict to exactly the required ones with the new ports. Both colors still have fixed tips in every bag.

Conversely, display the outgoing edges. For the exteriors respect all locks and display the remaining optional markers. They are unconstrained except for the chosen port colors, so we can fill them with valid pieces. Every queried split realized on $K$ persists because each port expands into leaves of one region. This also covers a port on the UA side.

### Step 2. At least two pair witnesses retain the center

A multiple-label edge in $K$ that crosses at least two region splits must be omitted in **every** pair witness. An edge that crosses just one, say $Z$, separates the whole of $X$ from the whole of $Y$, with $Z$ on both sides. Only a witness for $(X,Y)$ could display it.

All such single-crossing edges cross the **same** label. Suppose two distinct edges crossed only $Z$ and only $Y$ respectively. Take their outward halves, each away from the other edge. These halves are disjoint. Since $Y$ occurs on both sides of the second edge, it occurs inward of the first, so cannot occur outward of the first. The first outward half therefore contains $X,Z$. By symmetry the second contains $X,Y$. But $X$ cannot occur on both sides of the first edge, a contradiction.

Consequently either all three pair witnesses retain $K$, or there is one label $Z$ for which the witnesses $(Z,X)$ and $(Z,Y)$ do. Locks requiring extra omissions only help. In particular every single split has a witness on $K$.

### Step 3. Combine the two or three witnesses

Call the owned tips of $K$ and any UA there fixed terminals. All other terminals are ports with a fixed region label but a freely choosable signal color. An edge of a one-change piece must have a signal-pure side. We will also use this observation. A clade made only of ports on one color side cannot span two bags if every bag has a fixed tip of that color outside it. An edge on the path between the bags would have ports of the clade on both sides, and its away half would also contain an outside fixed tip.

**Case 1. A region $Z$ has fixed terminals of both colors.** The split of $Z$ forces the whole of $X\cup Y$ to one color $c$. If either other region has a fixed terminal, it fixes $c$. If neither does, $X\cup Y$ consists entirely of ports and must all be at one bag by the preceding observation. There they can be grouped together with the desired internal split.

We have both witnesses $(Z,X)$ and $(Z,Y)$ on $K$. To see why, if there is an edge of Step 2 crossing just one label, that label must be $Z$. Otherwise one half lacks $Z$ entirely but has both colors of fixed terminals, contradicting the purity of $X\cup Y$.

In the two witnesses assign any ports of $Z$ to $1-c$. Removing these extraneous terminals from the $c$ side preserves the requested clades in that side's projected hierarchy. The other side contains only $Z$ and can be freely refined subject to its projections. We now have a common coloring in which each of $X$, $Y$, $X\cup Y$ is individually feasible as a clade on side $c$. The one-side argument below supplies a common pivot.

**Case 2. All three regions have fixed terminals and each is pure on them.** Two share a color $c$ and the third has $1-c$. If all pair witnesses retain $K$, use the witness for the two with color $c$. Their complements each contain both fixed colors, so both regions are pure $c$ in this witness. Assign the third region's ports to $1-c$ as before. The first two clades persist, and their union is the entire color side.

If an edge crosses just one label $Z$, its halves contain $X,Z$ and $Y,Z$. Each half has both fixed colors. Thus $X,Y$ have the same fixed color, opposite to $Z$. Give every port its region's fixed color. Choose the pivot at one endpoint of this edge and split the $X,Y$ color side immediately into the two halves. Every other required away projection lies within a half, so this gives the rule.

**Case 3. Two regions have fixed terminals, each pure on them, and the third consists only of ports.** The two fixed colors differ. The port-only region has to be signal-pure in a witness for its split, because the complementary region contains both colors. Its ports must be at one bag. Choose that bag as pivot, give the two fixed regions their respective colors, and group the port-only region as an immediate branch at the top of either color side. All projected away halves avoid these ports.

These cases exhaust the possibilities. A single region carrying all fixed terminals is mixed, and two mixed regions preclude even one of their splits.

**One-side argument.** For a requested projected clade meeting both halves of a marker edge, the away half must lie entirely in the clade. If neither orientation works the clade was never feasible. Otherwise a nontrivial requirement confines the pivot to the half containing terminals outside the clade. That half contains some but not all of its color-side terminals in the clade. If two such forced halves were disjoint, each requesting clade would contain the entirety of the other's forced half and only part of its own. The clades would overlap without nesting. This contradicts laminarity of $X,Y,X\cup Y$. By the tree Helly property there is a common pivot. All projected and requested clades can now be refined together. This completes the sufficiency proof. Necessity follows by taking the same whole-rule witness for all three pairs.

## Direct decision and construction

[Joint.decide](../tests/topology_family/s35_separator.py) tries at most six choices on the center. Choose a third region $Z$ and a color $c$ for $X,Y$. Reject if any fixed terminal of $X,Y$ has color $1-c$. Put their ports on $c$ and the ports of $Z$ on $1-c$. This covers the three constructions above.

Represent the footprint of a group on side $c$ by the set of bags carrying any of it. Do this separately for each requested clade and the terminals of its color outside it. The two footprints can overlap. Initially all bags of the center are possible pivots. For each of $X,Y,X\cup Y$ meeting both halves of an internal edge, intersect the pivot set with each half having a terminal of that color outside the request. The rule is feasible exactly when some choice leaves a pivot. There is a bounded number of scans of the bag tree after preprocessing. Operations are on masks whose bit lengths grow with the number of tips and bags.

[Joint.witness](../tests/topology_family/s35_separator.py) chooses a surviving pivot and completes all exteriors. For each piece it records the signal split and both projected away halves of each omitted marker. It expands port terminals to the full names behind them, orients all splits away from the UA, adds the displayed markers and query splits, then refines remaining vertices to binary. This produces a physical topology directly. The [S34 index](S34-separators.md) remains useful for exact counts and access by rank.

## Where the theorem stops

The [smallest examples](A35-B35/s35-separator-boundary.tsv) use the first column as signal and list the UA first. Masks are hexadecimal, with the first named tip in bit zero.

* On `AA CA AA CC AC`, the queries `3,4,7` have two positive pairs but `3,7` is absent. Extending by another `CC` gives the same obstruction for two internal daughters `3,14` and parent `17`. Swapping the daughters exchanges the two possible daughter-parent tests. To make the missing pair the two daughters instead, use one of the two `CC` tips of the five-tip example as the UA and return the old UA to the named tips. Both bags still own a named tip of each color.
* On `AAA CAA AAA CCA ACA CAC AAC` the two optional markers are `c,30`. Among 102 optima at score 5 each pair of the **nested** clades `5,d,1d` occurs three times. No optimum contains all three. They describe two consecutive joins, first adding tip `8`, then tip `10` to the result. Physical witnesses for the three pairs are `5,d,f,30,3f`, `5,15,1d,1f,3f`, and `c,d,1d,1f,3f`.
* With every marker fixed a first failure for arbitrary triples takes seven named tips. On `AAA CAA AAA CCA ACA CCC ACC CCC` display `70,7c`. The clades `3,c,30` are disjoint. Each pair occurs once among 19 surviving optima. No survivor has all three.

The minima are by named tip count within this class, including the possible extra named observations per bag. As in S34, constants can be removed and a repeated marker represented by a required display. Enumerate each rooted marker-tree shape and all distributions of extra tips among bags and colors. Automorphisms can repeat assignments. The search for each arbitrary-triple obstruction stops after the first witness for its scope. It tests all smaller inputs in that scope. A clade present universally cannot be part of a failing triple with all three pairs positive.

## Physical and grammar checks

For each candidate the three clades individually occur. The columns count how many of the three **pairs** occur. In both tests the final column is exactly the number of supported rules, with membership checked separately for each question.

| Source | Locks tested | Candidates | No pairs | One pair | Two pairs | Three pairs |
|---|---:|---:|---:|---:|---:|---:|
| Physical, 2–8 tips | 850 | 102,034 | 72 | 1,418 | 9,626 | 90,918 |
| Grammar, 10 tips | 567 | 144,289 | 3,024 | 6,086 | 34,688 | 100,491 |
| Grammar, 12 tips | 462 | 107,264 | 3,752 | 5,554 | 22,864 | 75,094 |
| Total | 1,879 | 353,587 | 6,848 | 13,058 | 67,178 | 266,503 |

The [physical test](../tests/topology_family/s35_separator_census.py) scores every named binary tree through eight tips by batched Fitch, then records all occurrences of each clade as a bit set of winning names. Intersecting two such sets gives the exact pair count. All 102,034 decisions matched. Each of the 90,918 positive decisions produced a full name in the corresponding physical intersection. There were 17,580 candidate rules for which a center edge could be displayed in a witness for just one of the three pairs, as determined by split compatibility alone.

The [independent S32 grammar](../tests/topology_family/s32_separators.py) covers one tip per color at every bag in these larger tests. Use all rooted shapes of maximum undirected degree three, so the original central template fits its guard. At five bags take all 81 combinations of absent, displayed and optional. At six take every fixed pattern and the open pattern. Remove derivations crossing a required clade or displaying a forbidden one and discard empty or unreachable nodes. At a binary product, each attainable clade from one child can occur with each attainable clade from the other and with their parent. A disjoint union adds no such cross pairs. Actual rules are read independently from the reachable product nodes. In addition to checking all candidate joins against the theorem, we tested the direct decision on 3,747 queries and checked each returned positive witness by S32 rank and unrank.

## Conditioning several omitted pieces

The [pair count](../tests/topology_family/s35_separator_pair.py) extends the S34 signed calculation. Keep only the requested region splits when deciding which edges cross. At each local junction include its stem in the incident units. For a requested region, if one unit contains leaves both inside and outside, all remaining units must be entirely inside together or entirely outside together. The separating edge then lies at or within the mixed unit. Otherwise group all units in the region into a single branch. Such groups for different regions are disjoint. A group of size $j$ contributes $(2j-3)!!$ resolutions. Once grouped, $d$ incident units give $(2d-5)!!$ unrooted resolutions, using 1 for two ends of a single edge. The omitted third region can be distributed along the path between the other two. We keep S34's signed corrections for overlapping signal positions and adjacent pivots.

The signed calculation matched **8,040 exact physical counts** in the small census, including all positive-marginal candidate questions through five tips and the first example of each pair-support cardinality at each larger lock setting. On [48 larger queries](A35-B35/s35-separator-large.tsv) it computes all three pair counts and the full join. Each join count also agreed with the separately compiled S34 native index. The index checked rank inversion on 96 names, and both those names and all 32 positive direct witnesses were independently rescored on the full alignment.

For each of two shapes with $m=8,16,\ldots,1024$ paired bags, put a displayed marker at every positive depth divisible by a spacing parameter. Use $\lfloor\sqrt m\rfloor$ on a path, and the larger of 2 and half the bit length of $m$, rounded down, on a binary heap. In the fixed test omit every remaining marker. Query the split of the signal-1 tips of the first component across an internal edge. In the partial test release the queried edge and every fourth internal marker in increasing mask order. In the blocked test display every edge leaving the first two bags and embed the six-tip two-pair example. The port leading to the second bag's first child plays the role of daughter `30`. A forced piece in the table is a component after cutting the displayed locks that contains at least one forced omission. It can split further under partial locks.

| 2,048 tips | Displayed locks | Omitted locks | Forced pieces | Join count | Native ranges |
|---|---:|---:|---:|---:|---:|
| Path, fixed | 31 | 992 | 32 | 84 digits | 16,789 |
| Path, partial | 31 | 744 | 32 | 421 digits | 24,080 |
| Path, blocked | 32 | 991 | 33 | 0 | 17,249 |
| Binary, fixed | 33 | 990 | 33 | 547 digits | 6,319 |
| Binary, partial | 33 | 741 | 33 | 672 digits | 15,489 |
| Binary, blocked | 36 | 987 | 36 | 0 | 7,329 |

At these sizes the blocked path still has two positive pair counts with 86 digits apiece. The blocked binary case has positive pair counts of 558 and 557 digits. The missing pair is decisive in both. The theorem concerns positive support only. Exact enumeration of a large intersection can still be expensive. In particular the signed recurrence has a 500,000 assignment guard per call and the S34 native index retains its original guards.

## Reproduction

The [driver](../tests/topology_family/s35_separators.sh) uses Bash, GNU utilities, the campaign Python environment and C++20 with GMP for full acquisition. Inputs are generated in the driver. Quick verification checks [deterministic pins](A35-B35/s35-separator-receipts.sha256), compares published results, rescores the small examples by Sankoff and repeats the pair arithmetic on selected larger cases. Full audit recompiles the existing S34 tool and replays acquisition in a temporary directory. Fresh acquisition takes an empty directory.

~~~bash
data=../ogi-phylo-results
out=$data/larch3-A35-B35.uaa3dHT0/separators
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/s35_separators.sh --check "$out" "$data"
bash tests/topology_family/s35_separators.sh --audit "$out" "$data"
bash tests/topology_family/s35_separators.sh /tmp/s35-separators-fresh "$data"
~~~

The [archive](../../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/separators/) includes the 16 larger inputs. Native output and constructed witnesses are recorded by digest and regenerated on audit. The [clock pins](A35-B35/s35-separator-clock.sha256) cover only original timing observations. Direct timings exclude preprocessing, construction includes another decision, and the native wall times include process startup, decoding, rank checks and text output.
