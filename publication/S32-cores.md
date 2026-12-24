# S32 · All optimal named trees for any single DNA column

[Campaign 32](A32-B32.md) · [Index](../tests/topology_family/s32_cores.py) · [Independent checks](../tests/topology_family/s32_core_check.py) · [S31 boundary](S31-boundary.md) · [Native insertion](S32-insertion.md)

For a fixed charged ancestor and unambiguous observations, **at most 31 skeletons suffice, independent of tip count**. Each skeleton specifies a product of local insertion choices. The products are disjoint. They support exact counts, arbitrary clade conditions, rule frequencies, rank and inverse rank. The [237 shapes at 17 tips](A32-B32/s32-cores.tsv) now all have indices. The S31 native chart with decomposition completed 74 at its original limits. This is a new research representation in Python. Native support for the simpler single-leaf operation is described [separately](S32-insertion.md).

## Contract the minimal subtrees

Treat the ancestor as an additional terminal. Suppressing the distinction between root and other internal vertices leaves an unrooted binary tree. Every edge determines a named clade on the side away from the ancestor. This preserves the charge on its pendant edge.

For each observed color take the minimal subtree connecting all its terminals. Call it a core. A singleton core is just a terminal. For $k$ colors the optimum is $k-1$, attainable by attaching monochrome subtrees to a binary scaffold. A given tree wins **if and only if its cores are vertex-disjoint**.

* At the floor, deleting changed edges leaves exactly $k$ constant-color components. Each contains the corresponding core.
* For disjoint cores, expand their colors into adjacent uncolored vertices one vertex at a time until every vertex is colored. Connectivity of each class is preserved. The quotient is a tree on $k$ vertices, so exactly $k-1$ edges change.

Contract the cores, retaining every intervening uncolored vertex. These extra vertices are trivalent and there are at most $k-2$ when $k\ge2$ by the degree sum. A singleton color has degree one. A repeated color can have several neighbors. This skeleton depends only on the physical tree, even if several internal labelings attain the floor.

The implementation generates small labeled trees from Prüfer words, requires degree three for extra vertices and forgets their names. The invariant is the set of color splits and the neighbor components at each color. It determines the tree. Equivalently, hang a labeled terminal from every non-leaf colored vertex and move its label to the new terminal. The original edge splits plus the known pendant splits determine that ordinary tree, and the original splits identify which colors were already leaves. There are 1, 1, 4 and 31 possible skeletons before imposing singleton degrees for one to four colors. With four colors the counts by number of extra vertices are 16, 12 and 3. No extra vertex is colored in this count.

## Expand a single color

Each neighbor supplies one distinct **port**, representing all its terminals. Consider a repeated color with $m$ terminals and $d$ ports. Root the local tree at one fixed terminal of this color. First resolve its own terminals freely. Then add the ports in a fixed order on any edge except a pendant edge of an earlier port.

The exclusion is necessary. A subtree containing two or more ports and no terminal of this color would have a vertex outside the core. It is also sufficient. Such a subtree must contain a pair of sibling ports. Starting without port siblings and never inserting on a port edge prevents that pair. Conversely removing a port from any allowed expansion and suppressing its parent cannot expose a pair of sibling ports. The other daughter at the removed parent contains a terminal of the color. Thus reverse deletion recovers a unique sequence of legal choices.

Writing $D(j)=(2j-3)!!$ with $D(1)=1$, the factor for this color is

$$
D(m-1)\prod_{i=0}^{d-1}(2m-3+i).
$$

There are $2m-3$ edges initially. Each added port creates two net new edges and one new forbidden pendant edge. A singleton contributes one. Multiply these factors within a skeleton and add across skeletons. Gluing local trees to their stated neighbors and normalizing their splits away from the ancestor recovers the named tree. Contraction and restriction reverse both operations, proving disjointness and coverage.

## Conditions and random access

A requested cut that divides two or more colors is impossible. The edge would lie in both cores. A cut dividing no color must be a skeleton edge. A cut dividing one color must be local to that core. Project it onto that color's terminals and whole ports, rejecting projections that split a port. A whole binary rule is the conjunction of its two daughter clades and their union.

The index counts each projected conjunction in two ways when making a conditioned index.

1. Resolve the required hierarchy freely, excluding port-only clades of size at least two by inclusion–exclusion. Each color has at most three ports, so at most four forbidden sets. Nonlaminar terms contribute zero.
2. Within each junction of the required hierarchy, treat every child containing a terminal of the color as a free unit. Resolve those units first. Add the remaining single ports as above. Every nontrivial required child must itself contain a color terminal. The local rule therefore enforces exactly the same exclusion at every depth.

The product of the new radices must equal the first count. Index the disjoint sum by the cumulative sizes of the products, each product by its mixed radices and each edge by mask order. This gives direct access inside a conditioned family, including chains of conditions. Counts use Python integers. With four colors the unconditioned index takes a linear number of masks, although the integers and masks grow in bit length.

## Several columns

`joint_index` retains every column's price, including copies. A site with at most one repeated color requires no topology restriction. Every informative binary site adds one required split. One further distinct multistate partition is allowed, including recodings with identical sets of repeated-color terminals. Construct its index and condition it on all binary splits. With no such partition use a constant column. A nonempty section certifies the entire optimum at the sum of site floors.

A zero count proves the floor unattainable. The true optimum then needs further search. `None` denotes several different informative multistate partitions, outside this method. These are separate outcomes. Neither licenses returning an empty optimal family.

## Verification

- [Small shapes](A32-B32/s32-core-small.tsv) cover all 61 multiplicity shapes at two through six tips, permuting labels and named rows. Against independent four-state Sankoff, all 9,287 winners, 10,855 clade and whole-rule counts and 35,919 conditioned ranks agreed. Every returned name was also scored from its own splits.
- At 17 tips every count agrees with the [independent multiplicity DP](../tests/topology_family/s31_boundary.py). The check took 11,550 ranks with endpoints and a random draw from every surviving product, deduplicating repeated ranks. Three additional 127-tip examples contributed 171 rank checks. In the balanced four-color case there are about $6.30452\times10^{173}$ winners. The large tests sample names. They do not enumerate these families.
- The [joint panel](A32-B32/s32-sections.tsv) includes the S31 guards and 90 new alignments. Of 2,227 cases, 1,607 returned an exact index with 18,455 winners summed over inputs, 188 had an empty floor section and 432 were outside scope. Every admitted case was checked against exhaustive scoring, including every rank on positive sections.

## Replay

~~~bash
PYTHONPATH=tests/topology_family python3 -B - <<'PY'
from s32_cores import OneSite, joint_index
family = OneSite("A", "ACCGGTT")
assert (family.score, family.count, family.rule(2, 4)) == (3, 99, 63)
restricted = family.section(6)
assert restricted.count == 63
last = restricted.unrank(restricted.count - 1)
assert restricted.rank(last) == 62
joint = joint_index("AA", ["AA", "CC", "CC", "GA"])
assert (joint.score, joint.count) == (3, 3)
PY
data=../ogi-phylo-results
bash tests/topology_family/s32_insert.sh --audit "$data/larch3-A32-B32.KvjqtxmH/insertion" "$data"
~~~

The [signed extension](S32-intersections.md) counts the intersection for multiple partitions. Direct random access inside those general intersections remains open.
