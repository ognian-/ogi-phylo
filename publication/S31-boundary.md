# S31 · A one-site exponential lower bound for disjoint grammars

[Campaign 31](A31-B31.md) · [Native compiler](S31-repair.md) · [One-site sweep](A31-B31/s31-boundary.tsv) · [Constructive check](A31-B31/s31-singleton.tsv) · [Rank access](A31-B31/s31-insert.tsv)

**A single ternary site can force an exponential number of nodes in our disjoint grammar.** The same set has a simple exact index. The difference comes from how the grammar must place one leaf. This gives a concrete test for changing the representation.

## The first table refusal

Fix the source as a named star, ancestor A, one column, and the 60-million-unit work cap. At 17 named tips the [unrestricted chart](../src/topology_family_chart.cpp) can encounter a 17-way region for the first time. We tested the [237 shapes](A31-B31/s31-boundary.tsv) at this size. For each number of tips agreeing with the ancestor, partition the remaining tips into at most three color classes. Use consecutive names and decreasing sizes for the nonreference classes. This samples one ordering per shape. It makes no claim that implementation work is permutation invariant.

| Operation | Complete | Above 16 units at a junction | Work stop |
|---|---:|---:|---:|
| Direct | 22 | 215 | 0 |
| Direct with decomposition | 74 | 161 | 2 |

Every binary and constant control completed. One A/C/G column therefore attains the smallest tip count, positive width and alphabet for **this arity refusal** on the canonical sources. The original chart already stops at two C tips, one G and fourteen A tips. After decomposition every arity refusal has at least eleven nonreference tips. Ten C, one G and six A suffice. The example has **11,104,377,409,125** optimal trees and [a separate verified grammar](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/repair/singleton-7-10/grammar.tsv) with 375 internal nodes. The general native compiler still refuses this source.

For the two [work stops](A31-B31/s31-larger.tsv), the same command with a billion units completed. One input has seven A, six C, two G and two T tips. The chart costs 72,985 units while score replay costs **808,223,892**. A smaller chart alone would do little here.

The [independent counter](../tests/topology_family/s31_boundary.py) partitions each vector of multiplicities into two daughter vectors. It multiplies their Fitch set and cost counts by the number of named allocations, dividing by two for equal daughter vectors. Discard costs above three since one column can always attain its color floor. Charge the final edge to A. All completed commands agree with this count and pass native verification.

## Why a singleton can force exponential size

Consider one site with $a$ A terminals **including the ancestor**, $c$ C terminals and one G terminal, with $a,c$ at least two. There are $n=a+c$ named tips. Work in the unrooted tree with the ancestor as a terminal. Every unrooted edge has a unique named mask on the side away from the ancestor.

A tree costs two exactly when it displays the entire A side or the entire C side as a split. Indeed, deleting G and suppressing its parent must leave the A versus C split, and inserting G back on any edge suffices. With $D(k)=(2k-3)!!$ the count is

$$
D(a)D(c)(2n-3).
$$

The first two factors count independent rooted resolutions on each side of the separating edge after deletion. The last counts all insertion edges, including the edge incident to the ancestor.

### Required masks

Use [the current operations](../src/topology_family_grammar.hpp). A leaf has a fixed name. JOIN fixes a binary partition. REFINE permits every binary resolution of its child groups. CHOICE is a disjoint union. A mask is explicit when present as a node in the grammar. Edges added inside the binary resolution of a REFINE are implicit in that derivation.

**Claim.** An exact grammar must explicitly contain every split of the form $X$ together with G for nonempty proper subsets $X$ of A, or every such split for C. Orient masks away from the ancestor as usual. Consequently at least $M=2^{\min(a,c)}-2$ distinct internal masks are necessary.

**Proof.** Fix the choices of a derivation. Contract its implicit edges. Every binary resolution of the resulting multifurcations is allowed. In particular an NNI at an implicit edge can be undone or changed within the same REFINE. The new edge remains implicit there.

Suppose that one split joining G with $X$ in A and one joining G with $Y$ in C are both missing. Make a central tree by connecting the entire A and C sides to the neighbor of G. Branch immediately into $X$ and its complement in A, and into $Y$ and its complement in C. Resolve the four groups arbitrarily.

1. Move G next to $X$ by one NNI. The C split survives, so the resulting tree wins. Its new edge joining G with $X$ has to be implicit. Undo the move in its derivation. This produces the central tree with its A edge implicit.
2. Move G next to $Y$ instead. The A split survives. The same argument produces the central tree with its C edge implicit.
3. The central tree has a unique derivation by disjointness. Both implicit edges meet at the neighbor of G and hence belong to the same REFINE. Contracting them exposes the four groups and G. Pair $X$ with $Y$ and pair their two complements, leaving G between the pairs. This permitted resolution loses both splits. That contradicts exactness.

This proves the claim. It also explains why allowing overlapping branches could be much smaller. Two alternatives, one requiring the A split and one the C split, would double count exactly the trees with G on the separating edge.

### Constructive upper bound

Take the smaller color class as the distinguished side. First allow its split with every possible refinement. In the other cases require the larger side intact. Collapse it to a rooting leaf. G has a unique sibling set $X$ that is a nonempty proper subset of the smaller side. Require the larger split, $X$ and $X$ together with G, with arbitrary refinement between them. This partitions the trees by the sibling of G. In particular the first case cannot occur again.

Each of the $M$ new cases has at most three prescribed internal edges and one root. The first case takes at most two nodes and the final choice takes one. With $n$ leaves the total lies between $n+M$ and $n+4M+3$. The [generator](../tests/topology_family/s31_boundary.py) attains the minimum inventory of the designated masks. The total node bounds need not be tight for a given input.

We checked all 24 size pairs with $n$ from four through seven or equal to seventeen. Native grammar queries and their verifiers agreed on every count. We compared complete named languages through seven tips with independent Sankoff scores and tested 64 native samples per case for a required split. The proof supplies coverage. A query on an externally supplied grammar alone would only establish its own count.

## A direct index without these masks

The [insertion index](../tests/topology_family/s31_insert.py) needs only a list of insertion domains and their sizes. Start with one C leaf representing its whole side. Attach each named A leaf in turn at any edge, including the edge above the branching root. Expand C by successive insertions into its own subtree, allowing the incoming edge to that subtree. Finally insert G anywhere.

Each step uses a fixed number of edges. Sort their named masks to assign digits in a mixed-radix index. Deleting tips in reverse order uniquely recovers the digits. The same argument proves every topology is represented once. With sorted edge lists the implementation uses a linear number of masks and at most $O(n^2\log n)$ mask operations per query, plus integer arithmetic.

At $a=63,c=64$ the required inventory in the old grammar alone is **9,223,372,036,854,775,806** internal masks. The index returns the first or last named tree at this size directly. [Checks](A31-B31/s31-insert.tsv) include every rank through seven tips, all 14 size pairs at 17 tips and balanced and skewed examples through 127 tips. Larger cases use sampled round trips and explicit split tests.

~~~bash
PYTHONPATH=tests/topology_family python3 -B - <<'PY'
from s31_insert import Insert
family = Insert(63, 64)
last = family.unrank(family.count - 1)
assert family.rank(last) == family.count - 1
print(family.count, len(last))
PY
~~~

The [S31 audit](S31-repair.md#verification-and-limits) regenerates both experiments. These are research controls. A general insertion operation would also need exact support queries, disjoint composition with other choices, a score certificate and a native verifier. The lower bound applies specifically to positive disjoint grammars with unrestricted REFINE. It imposes no such cost on direct counting, ranking or a richer language.
