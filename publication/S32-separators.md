# S32 · Exact families with optional separators

The [17-tip weak path](S31-census.md#exact-construction-with-one-copy-per-marker) now compiles to **595,443 optimal named trees** at 17 changes in 6,774 reachable grammar nodes. Both S31 native settings stop at their 16-unit limit on these observations. The new [research compiler](../tests/topology_family/s32_separators.py) also handles branching. On a 20-tip three-arm input, all nine separators are optional and there are **57,572,133 optima**. Treating every separator as mandatory retains 76,545. Allowing omissions only on mutually nonadjacent edges retains 11,002,776.

The result is a separate Python grammar compiler for the class proved below. The native executable serves as an independent control. This study makes no change to unrestricted scores or counts on real alignments.

[Inputs](A32-B32/s32-separator-inputs.tsv) · [Compilation](A32-B32/s32-separator-compile.tsv) · [Exact comparisons](A32-B32/s32-separator-verify.tsv) · [Score replay](A32-B32/s32-separator-scores.tsv) · [Native runs](A32-B32/s32-separator-native.tsv) · [Use the index](#reproduction-and-queries)

## Which markers can disappear together?

Take four tips with ancestor AAAA. In both examples, the first two columns specify the same nested clades. Their masks in hexadecimal are `c` and `e`, with the first tip in the lowest bit. Every marker occurs in some winner and is absent in another.

| Tip sequences | Minimum | Neither | Only c | Only e | Both |
|---|---|---|---|---|---|
| AACC, ACAA, CCAA, CCCC | 6 | 3 | 0 | 0 | 1 |
| AAAC, ACCA, CCAC, CCCC | 6 | 0 | 1 | 1 | 1 |

A rule that tests dropping one marker at a time misses three of the four winners in the first case. A rule that treats omissions as independent permits a nonexistent combination in the second.

These examples are [minimal](A32-B32/s32-separator-min.tsv) in tips, width and alphabet under the following test. Choose **two distinct compatible informative binary columns** by the clades they specify, requiring both to be individually optional. Ask for the indicated pattern of zero and positive counts. At most three tips give at most one compatible nontrivial split. At four tips there are 15 unordered compatible pairs of anchored columns. The [scan](../tests/topology_family/s32_separator_min.py) adds zero, one or two arbitrary DNA columns, up to independent renaming at each site. This gives $15(1+51+1326)=20{,}670$ designated-pair tests. Both outcomes first occur at width four with a binary alphabet, even with all rows including the ancestor distinct. Tip names remain fixed. [The census](A32-B32/s32-separator-census.tsv) counts tests, so an alignment admitting several designations may occur several times.

These are warnings about the unrestricted problem. The compiled class has a stronger property. All subsets of the optional markers can disappear, **with different multiplicities**. On the [eight-tip star](A32-B32/s32-separator-joint.tsv) the three markers each occur in 978 of 3,732 winners. A given pair occurs together in 294. Independent frequencies would predict about 256. Even here, marginal supports cannot replace the joint calculation.

## Domain and exact optimum

Use unit changes, named tips, unordered rooted binary topologies, and a charged edge from a fixed unary ancestor (UA). Count each topology once regardless of ties among ancestral-state assignments. Equal rows retain separate names. The only input is the alignment. [Signal discovery](../tests/topology_family/s32_separators.py) tries columns in physical order. The recorded controls also supply the known position and check that discovery selects the same one.

* Select one binary **signal** column. Call its UA color 0 and the other 1. Every other column having fewer than two nonsingleton color classes including the UA pays the invariant cost of its number of colors minus one.
* Every remaining column must be binary. Its **marker** is the set of tips opposite its own UA color. Distinct markers must be disjoint or nested. Equal markers have positive integer multiplicities $r_e$.
* Form a tree $T$ of the full tip set and marker sets by immediate containment. A vertex owns the tips in its set outside the sets of its children. Each such **bag** must contain both signal colors among the named tips. Multiple tips of either color are allowed. The UA sits outside the root bag.

Let $m$ be the number of bags and $b$ the invariant cost. In a physical topology a displayed marker costs one per copy. A missing marker costs at least two. Cutting the physical tree at all displayed markers yields connected pieces corresponding exactly to connected components of $T$ after removing the displayed edges. Each piece contains a full bag, hence an internal path between opposite signal colors. These paths are edge-disjoint. If $D$ is the set of missing markers, the score is at least

$$
 b + m + \sum_e r_e + \sum_{e\in D}(r_e-1).
$$

To attain $b+m+\sum_e r_e$, display every marker. In each bag join the two color groups by one changing edge and attach exterior ports on the 0 side. All inter-bag connections can then have color 0. This supplies a common witness even when no suggested start is available.

Consequently every $r_e>1$ marker is compulsory. Every missing marker at an optimum has one copy and costs exactly two. Each connected piece pays **one** signal change, and no signal change occurs between pieces. The next construction shows that any prescribed subset of the unit markers can be missing. Its multiplicity must still be computed.

With both colors required in each bag, two adjacent missing edges first fit in three bags and six tips. Three missing edges incident to a branch first fit in four bags and eight tips. The `chain` and `star` inputs attain those bounds using just the signal and one column per edge. They have 11 and 1,575 winners, respectively, in which every marker is absent. These last two size claims are specific to the compiled class.

## Compiling a connected set of omissions

A component $S$ has one incoming port from its parent or the UA and zero or more outgoing ports to other components. For a marker inside $S$, the exterior on each incident port has one marker state throughout. Replacing that exterior by a terminal with this state preserves the marker minimum. Signal colors at ports instead have to match across each displayed cut.

**One common pivot.** At the single signal change, cut the local tree into sides of color 0 and 1. Each side contains tips from every vertex of $S$. For each internal marker, both marker values occur on *each* side. Paying two changes forces one change on each side and none on their joining edge. Root both sides at that edge. The vertices opposite its marker value must form a clade on both sides, with the appropriate ports.

On the tree $S$, the halves corresponding to the joining edge's marker values have a common vertex. Otherwise two such halves would be disjoint by the intersection property of subtrees of a tree. The two required opposite halves would then overlap and cover $S$, with neither containing the other. The corresponding rooted clades would cross. Choose a common vertex as the pivot. Thus each internal edge requires the branch **away** from the pivot to form a clade on both sides. Conversely these nested clades permit the claimed marker assignments. Each marker really is missing, since both color sides contain opposite marker values. Choosing all ports 0 always works.

**Avoiding repeated pivots.** At fixed port colors, a second pivot is possible across an edge precisely when the two complementary halves split the root on both color sides. Two different such edges cannot both give the root split. Thus a tie consists of adjacent pivots only. Keep the one closer to the incoming vertex.

**Avoiding repeated color choices.** Consider the minimal subtrees joining the fixed tips of each signal color. The change can move only on the path connecting these two subtrees. For every omitted marker, each subtree already requires a change, so the entire connecting path and all port-only branches attached there must have one common marker signature. Each vertex of $S$ has a different signature. Any port whose assigned signal color can change therefore attaches at the same pivot. If a port lies along the connecting path, its signature fixes the pivot. When that path has just one edge the colors are fixed.

Away from the pivot the compiler assigns each port to one side and permits arbitrary binary refinements of the local units within that side. At the pivot it replaces each incident internal branch by one unit on each side. It enumerates the resulting small interface, keys each local topology by its unrooted splits and retains its **set** of feasible port-color vectors. Equal topologies with multiple color vectors contribute once. Deferred refinements on the route to the incoming port are oriented toward the other terminals when the external branch is attached. Rerooting a free junction at a specified child simply exchanges that child for the exterior among its units.

**Composing the pieces.** For each top vertex enumerate connected sets containing it and lying in its descendant tree. Only unit markers can be traversed inside the set. Each outgoing child has disjoint subfamilies according to whether the entering edge permits 0 only, 1 only or both. Intersect the local color relation with those sets and project onto the incoming color. Empty projections disappear. At the root require 0. Off-pivot ports with a fixed color may use the union of child states permitting that color.

A completed tree identifies all displayed markers, hence the segmentation. For fixed local terminal colors its pivot is unique after tie breaking. Movable port assignments at that pivot share a single relation. The child trees determine their feasible color sets. The remaining choices are free binary refinements on disjoint named units. This gives a unique derivation of each winning topology and retains every topology attaining the lower bound.

## Counting, support and random access

The [archived grammars](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/separators/grammar/) use three operators. A leaf has count one. A join multiplies child counts on disjoint masks. A union sums counts of disjoint alternatives with the same mask. Alternative intervals and mixed-radix child indices implement zero-based unranking. To rank, find the accepting alternatives for the supplied child splits and invert the products. The ordering is internal to this grammar. Comparisons with previous indices use named trees and rank round trips in both directions.

For support, start with one exterior at the root. Pass all exteriors through a union. At a join pass the exterior count times the sibling count into each child. Add the product of exterior and inside counts at the join to its parent clade and unordered daughter rule. A union is transparent and creates no additional occurrence. The archive has [every clade and rule count](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/separators/support/). [Marker supports](A32-B32/s32-separator-support.tsv) and [small joint tables](A32-B32/s32-separator-joint.tsv) are also published. A query may forbid any clades and require others. The latter filters out all clades crossing any requirement, which suffices by maximal laminarity of a binary tree.

### A second count without constructing trees

[The arithmetic audit](../tests/topology_family/s32_separator_mass.py) independently reconstructs $T$ by Hamming-one adjacency of distinct marker signatures. It computes the total and all separator supports with integer sums and products. This check uses no compiled topology nodes.

Fix port colors on a component $S$. Write $b_{vc}$ for the number of tips and assigned ports of color $c$ at vertex $v$, and $d_v$ for its degree **within** $S$. Let $D(a)=(2a-3)!!$ with $D(1)=1$. For a chosen pivot $p$ there are

$$
 P_p=\prod_{v\in S}\prod_{c=0,1} D(b_{vc}+d_v-[v\ne p])
$$

pairs of side refinements. Sum over pivots. For each internal edge subtract one overlap of size $\prod_{v,c} D(b_{vc}+d_v-1)$. Fixing the complementary split at both roots removes one unit per side at the pivot, giving this expression.

For a fixed topology the feasible positions of the signal change form an interval along the path between the two color subtrees. Each port constraint keeps a prefix, a suffix, the whole path or nothing. Hence the number of feasible positions minus the number of adjacent feasible pairs is exactly one for a nonempty interval. Moving over a single vertex transfers a nonempty set $B$ of ports belonging to a single pivot, attached as a port-only subtree. Its contribution to subtract is $D(|B|)P_p$ with those ports removed from the $b_{vc}$. This pivot is fixed by the common signature.

Give each port one of three labels, fixed 0, fixed 1, or moving. Moving ports require child trees permitting both colors. The incoming port's intersection count is exactly the number of adjacent pairs transferring that port, since a port changes sides at most once. This supplies the three child counts for the next component. Carrying a formal factor for each displayed edge, the value and first derivatives at all ones give the total and each marker support. For at most seven bags the audit also retains the entire coefficient table.

For example, the star gives 4,458 root contributions with child ambiguity already resolved. Subtract 351 adjacent pivot duplicates and 375 adjacent signal changes to get 3,732 named optima. Even the four-tip, one-cut `twin` case needs both corrections, going from eight to six.

### Score replay over every name

[The C++20/GMP check](../tests/topology_family/s32_separator_scores.cpp) rereads the serialized grammar. At each active site it carries counts of Fitch sets {0}, {1} and {0,1}, plus the sum of changes over all derivations. At a join of children with counts $N_L,N_R$ and total scores $S_L,S_R$, the new sum is

$$
 N_R S_L+N_L S_R+L_0R_1+L_1R_0.
$$

Unions add. Charge the root count for state {1} on the incoming UA edge. Add invariant-site costs separately. Since every physical tree obeys the proved lower bound, a [total equal to that bound times the count](A32-B32/s32-separator-scores.tsv) proves that no derivation is suboptimal. Coverage and uniqueness still require the construction above. Each [marker sum](A32-B32/s32-separator-sites.tsv) independently agrees with twice the count minus its support. The signal sum agrees with the count plus the sum of supports of distinct markers.

## Measured coverage and growth

All 40 [inputs](A32-B32/s32-separator-inputs.tsv) passed. They are designed controls. Alongside the original paths the [generator](../tests/topology_family/s32_separator_cases.py) uses a star, a fork, unbalanced and balanced branching, three arms, mixed multiplicities, extra copies of named rows, and permutations of columns, letters and tip order. The comb repeats a spine marker every three teeth. Its 64 bags therefore include 53 unit markers and ten compulsory separators. The three-arm cases use only unit markers. The solver receives the rows, with no supplied bag memberships, hidden-edge sets or upper tree.

| Input | Tips | Minimum | All separated | At most one missing edge per component | All optima | Reachable nodes |
|---|---|---|---|---|---|---|
| chain | 6 | 5 | 9 | 29 | 40 | 99 |
| star | 8 | 7 | 105 | 672 | 3,732 | 6,993 |
| fork | 8 | 7 | 45 | 250 | 850 | 1,614 |
| path-7 | 17 | 17 | 6,305 | 243,548 | 595,443 | 6,774 |
| radial-8 | 16 | 16 | 8,505 | 421,600 | 1,697,435 | 254,713 |
| radial-10 | 20 | 20 | 76,545 | 11,002,776 | 57,572,133 | 648,465 |
| path-30 | 63 | 63 | 6.18 × 10¹⁴ | 8.52 × 10²¹ | 5.54 × 10²³ | 1,370,030 |
| comb-64 | 128 | 138 | 8.63 × 10³⁶ | 1.02 × 10⁵² | 9.57 × 10⁵⁶ | 1,264,840 |

The [uncut and restricted counts](A32-B32/s32-separator-limits.tsv) give exact integers and the count with all optional cuts absent. For example, 53 of the weak path's 595,443 optima at 17 tips omit every separator. The counts also show a limit of this representation. At eight tips the star has more grammar nodes than names. Our proof concerns the represented set, with no claim of minimum grammar size.

### Independent name and support comparisons

* Across 17 inputs through nine tips, literal insertion/Sankoff or split/Fitch enumeration scored **5,158,875** individual trees. Each complete optimum set agreed.
* Against the [S31 path index](A32-B32/s32-separator-paths.tsv), counts and every marker support agreed at all 17 sizes and strengths. The marker check combines forward and backward masses at each boundary in the original path transfer. We also [expanded](../tests/topology_family/s32_separator_study.py) 4,318,364 names on ten cases and compared the full sorted lists. These include the 17-tip weak path and the 3,598,621 names of the 19-tip weak path.
* On 28 inputs the frozen S31 build ran both `optimal-topologies --direct` and the same command with `--decompose`. Each arm had 2 billion work, 768 MiB and 600 seconds. Direct completed 24 and decomposition 25. All 49 successful runs passed the native verifier. [Independent expansion](../tests/topology_family/s32_separator_exact.py) matched **every tree, clade count and rule count** against our grammar. This includes all 779,531 winners on 14 balanced tips and 1,517,440 on the 16-tip mixed comb.
* Both native methods reached the work limit on `radial-8` and the arity limit on `path-7` and `radial-10`. Only direct refused `strong-7`. The [native table](A32-B32/s32-separator-native.tsv) distinguishes work for construction, the chart, internal score replay and the separate verifier. For the mixed 16-tip comb, decomposition reduced construction work from 1,075,129,668 to 131,115,085.
* Taking each panel once, **6,758,324 explicit names** were compared across 27 inputs. Each preorder is packed into fixed-width integer fields and the entire sorted list is checked for equality and duplicates. Digests record those comparisons. For the 13 larger or refused cases without an explicit second enumeration, the coverage argument, independent mass and marker-support calculation, and full aggregate score replay apply.
* [Rank and physical score checks](A32-B32/s32-separator-verify.tsv) cover all ranks up to 5,000 trees per input and deterministic endpoint and random probes above that, totaling 15,363 checks. At the paths, trees also round-trip through the specialized index. [Endpoint examples](A32-B32/s32-separator-queries.tsv) use the same decimal preorder mask convention as S31. The 17-tip weak path has 622 supported clades, including leaves and root, and 1,558 distinct supported rules.

### Costs and boundaries

The following are single local observations in milliseconds. Compilation excludes serialization. Score replay excludes reading and validating the grammar. Each rank measurement includes both directions over the reported probe count. Physical rescoring applies only to those probes. The full aggregate C++ replay uses every derivation. Frequency throttling on a shared machine makes wall-time ratios unreliable.

| Input | Compile | Full score replay | Rank round trips | Probe scores | Probes |
|---|---|---|---|---|---|
| path-7 | 67 | 6.7 | 12 | 3.4 | 28 |
| radial-8 | 5,414 | 384 | 294 | 3.0 | 28 |
| radial-10 | 13,082 | 1,226 | 880 | 4.7 | 28 |
| path-30 | 11,089 | 5,105 | 899 | 39 | 28 |
| comb-64 | 16,338 | 10,297 | 4,578 | 205 | 28 |

The study process peaked at 816,060 KiB resident. [Timing pins](A32-B32/s32-separator-clock.sha256) cover separate [compile](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/separators/compile-clock.tsv), [score](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/separators/score-clock.tsv), [audit](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/separators/study-clock.tsv) and [native](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/separators/native-clock.tsv) observations. The Python and C++ methods use different operations. We do not equate their work units.

The number of connected vertex sets can grow exponentially. Each pivot sees local tips, two units per internal branch and one per incident port. The implementation defaults to at most nine such units, seven boundary ports per component, two million pivot trials and two million allocated grammar nodes. Its largest three-arm example uses four boundary ports. Unresolved interfaces, oversize charts, crossing markers, missing bag colors and unsupported inputs [fail explicitly](A32-B32/s32-separator-invalid.tsv). A refusal says nothing about whether an optimal family exists. The optional `max_segment` argument is solely for the coverage ablation. Restricting it intentionally omits valid trees.

## Reproduction and queries

From the repository root, set the paths and run the [quick check](../tests/topology_family/s32_separators.sh). It needs Python with the standard library, Bash and GNU file utilities. It verifies the [deterministic receipts](A32-B32/s32-separator-receipts.sha256), repeats the minimal search, recomputes counts and marker supports on all cases, compares every site payment with the support identities and recompiles 24 small charts from the raw rows. Three inputs permit a second signal choice. These also give identical counts and full supports.

~~~bash
data=../ogi-phylo-results
out=$data/larch3-A32-B32.KvjqtxmH/separators
t=tests/topology_family
bash "$t/s32_separators.sh" --check "$out" "$data"
~~~

The deep audit adds the full native grammar comparisons, literal and specialized expansions, rank probes, and exact aggregate score computation. It needs C++20 and the GMP C++ library. A new acquisition starts from an empty directory, runs the native methods and their verifiers again, and generates all charts. The default executable is the archived S31 build. `S32_TOOL` may point to a byte-identical copy.

~~~bash
bash "$t/s32_separators.sh" --audit "$out" "$data"
bash "$t/s32_separators.sh" /tmp/s32-separators-fresh "$data"
~~~

To query a saved chart or compile from an alignment, run the following. The two final conditions select trees carrying the first mask and omitting the second.

~~~bash
PYTHONPATH="$t" python3 -B - "$out" <<'PY'
from pathlib import Path
import sys
from s32_separator_exact import read
from s32_separators import Compiler

chart = read(Path(sys.argv[1]) / "grammar/path-7.tsv")
assert chart.count == 595443
assert chart.rank(chart.unrank(2026)) == 2026

rows = ("AAAA", "CAAA", "AAAA", "CCAA", "ACAA",
        "CACA", "AACA", "CAAC", "AAAC")
star = Compiler.discover(rows)
assert star.score == 7 and star.graph.count == 3732
clades, rules = star.graph.supports()
assert clades[0xc] == 978
assert star.graph.conditional(present=[0xc], absent=[0x30]) == 684
PY
~~~
