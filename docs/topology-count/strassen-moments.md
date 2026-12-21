# Measuring route ambiguity and compressing display prefixes

The [B1 counter](../../publication/A1-B1.md) counts distinct trees displayed by
a supplied DAG. A second calculation recovers the answer on two of the three
pinned inputs. On the full test DAG a signature fold leaves exactly one
route per tree. On the merged DAG every tree has one or two routes and
exactly one seventh have two. On the optimized MADAG the second moment
gives a very weak lower bound even after folding.

A separate experiment reduces the largest prefix of the distinct-tree
counter from 14 to 7 states on the optimized graph and from 65,535 to
two in one synthetic family. Changing only how the exterior observes
that family makes all its final prefix states distinguishable.

## Reproduce the diagnostic

Run from the research repository root with Python 3.10+ and assertions
enabled. The first command needs no data files. The second prints six JSON
lines with exact integer moments and one floating-point diagnostic per
line. The optional directory defaults to `$HOME/matsen/larch/data`.

```bash
python3 -B tests/topology_family/strassen_moments.py --self-test
python3 -B tests/topology_family/strassen_moments.py "$HOME/matsen/larch/data"
```

The [script](../../tests/topology_family/strassen_moments.py) shares the
[validated reader and signature fold](experiment.py) and checks the input
digests and reference totals in [counts.json](counts.json). It computes
moments independently of the physical-parent subset construction and the
[B2 transition proof](../../publication/A2-B2.md#portable-counting-proof).
It also checks the small cases and full graph against [explicit route
enumeration](oracle.py). This research calculation has no native resource
meter or portable proof.

## Matching ordered tuples of routes

A route starts at the single unary universal ancestor (UA) and chooses one
outgoing edge per slot at each visited node. Erase internal labels, physical
IDs and the UA to obtain a rooted, unordered tree. Keep every displayed
arity. Different resolutions of a multifurcation are separate trees only
when the DAG explicitly displays them. Sibling slots have disjoint named
leaf sets. All alternatives within one slot cover the same set. The first
two inputs use unique leaf names. The optimized input uses physical tip IDs
as positional identities, meaningful across a fold of that same input.
An independent graph comparison needs an explicit common tip order.

For tree $T$, let $m_G(T)$ be the number of routes in $G$ displaying
it. The cross count and moments are

$$
 K(G,H)=\sum_T m_G(T)m_H(T), \qquad M_k(G)=\sum_T m_G(T)^k.
$$

Take $k$ copies of the input, or different inputs for a cross count.
Match physical nodes only if their descendant spans and **actual child
partitions** agree. For such a tuple $v$, let $A_i(s)$ be the outgoing
choices for child span $s$ in copy $i$. Compute

$$
 C(v)=\prod_s\ \sum_{(u_1,\ldots,u_k)\in\prod_i A_i(s)}
 C(u_1,\ldots,u_k).
$$

A mismatched tuple contributes zero. Equal leaves contribute one.
At the UA this counts ordered route tuples with a common display. Every
matching unordered tree has a unique slot alignment by named spans, and
every slot combination is legal after fixing the physical parents.
Induction on height proves the formula. Grouping by partition skips zero
terms. Memoization charges one evaluation per reached tuple, but a group
of $b$ alternatives can still require $b^k$ tuples.

## What the numbers establish

Write $R=M_1$, $D=|\{T:m_G(T)>0\}|$. The number of unordered pairs of
distinct routes with the same tree is $P=(M_2-R)/2$. The analogous triple
count is $Q=(M_3-3M_2+2R)/6$. These sum nonnegative binomial coefficients
over trees. Thus $P=0$ proves $D=R$, and $Q=0$ proves $D=R-P$.
The Cauchy inequality always gives $D\ge\lceil R^2/M_2\rceil$.
The last column measures tightness using the independently known $D$.
The ratio is diagnostic only. All equality tests use integers.

| Input | Nodes including UA | $R$ | $M_2$ | $Q$ | $R^2/(M_2D)$ |
|---|---:|---:|---:|---:|---:|
| Full | 228 | 818 | 2,718 | 824 | 0.774159 |
| Full folded | 220 | 318 | 318 | 0 | 1 |
| Merged | 6,008 | $8D/7$ | $10D/7$ | 0 | 0.914286 |
| Merged folded | 5,850 | $8D/7$ | $10D/7$ | 0 | 0.914286 |
| Optimized | 34,039 | 212 digits | 263 digits | unmeasured | 2.73394 × 10⁻¹⁷ |
| Optimized folded | 28,367 | 187 digits | 203 digits | unmeasured | 1.13691 × 10⁻⁷ |

The merged result is $D=387343053996067735217672027812257972879360000000$.
The signature fold preserves the set of displayed trees by induction.
Nodes with identical partition and child representative sets admit exactly
the same products of child languages. Deduplicating those choices can
change route counts. The optimized example illustrates the size of that
effect. Only moments one and two were evaluated there.

## Controls and use in a proof

The synthetic checks include the [prefix-16 family](../../tests/topology_family/dag_queries.py)
with 65,535 trees. A tree with $j$ star children admits exactly $j$
physical parents, giving $M_k=\sum_{j=1}^{16}\binom{16}{j}j^k$.
Another fixture has 64 independent slots each with two physical stars,
giving one tree and $2^{64}$ routes. A star and a binary resolution have
zero cross count. The multiplicity lists $(3,3)$ and $(4,1,1)$ have
the same $R=6$ and $M_2=18$ but different distinct counts.

For compression, suppose a proposed display grammar $H$ has an explicit
lift of every derivation to a route in $G$. Prove unambiguity of $H$
by $K(H,H)=R_H$. Now $K(G,H)=R_G$ proves every original route has a
tree represented in $H$. The lift proves the reverse inclusion. Without
the lift, extra trees can pass both equalities, as the synthetic check
demonstrates. For two unambiguous representations on matched tips the
size of the symmetric difference is $R_G+R_H-2K(G,H)$. This could check
language preservation under a grammar edit. A symbolic refinement operator
would first need a proved slot matching rule. The diagnostic only matches
explicit physical DAGs. No calculation here establishes global optimality.

## A smaller state for distinct-tree counting

Run the [companion diagnostic](../../tests/topology_family/strassen_suffix.py)
in the same environment. It uses the original graph even when the fold
would remove some ambiguity.

```bash
python3 -B tests/topology_family/strassen_suffix.py --self-test
python3 -B tests/topology_family/strassen_suffix.py "$HOME/matsen/larch/data"
```

In the [native counter](../../src/topology_family_count.cpp), a prefix of
a partition's child slots has a set $P$ of compatible physical parents.
The next child restricts $P$ by intersection. The experiment asks which
differences between owners can still matter. For parent $p$ let

* $O_p$ be its incoming addresses, each a physical node and slot, with a
  sentinel for acceptance at the UA.
* $A_{p,s}$ be the completed child topology classes accepted in slot $s$
  of $p$. Each class represents a disjoint set of named subtrees.

After processing slots through $k$, the exact set of possible continuations
and incoming addresses for this prefix is

$$
 L_k(P)=\bigcup_{p\in P}\left(O_p\times\prod_{s>k} A_{p,s}\right).
$$

**Reduction.** Identify owners with equal factors across the whole
partition. Remove a present class if another present class contains all
its factors. Keep the remaining classes as the key. A representative
may lie outside the original $P$. It names a continuation relation.
Choosing representatives only among present owners could keep different
keys for the same relation. Pairwise containment suffices for this
reduction. A union of several boxes may cover another box, so the result
can still have redundant keys.

**Proof.** Each identification or removal leaves $L_k(P)$ unchanged.
Fixing a next child class and dropping that slot from the product commutes
with union. This is precisely intersection with the next owner mask
followed by another reduction. At completion only the union of incoming
addresses remains. A parent slot therefore receives each subtree class
exactly when that slot admits every tree in it. Starting at the leaves,
this proves the assumption about child classes inductively. Distinct
partitions are disjoint by their named child spans. Within a partition,
different prefixes either differ in a named child tree or came from the
same child classes and followed the same deterministic transition. Summing
prefix counts under equal keys therefore preserves every distinct tree
once, including trees with many witnesses. Marking each completed proper
clade still gives its exact support in the reverse pass.

**What is lost.** The compressed bits cannot answer whether a given
physical node itself realizes a tree. The route calculation runs on the
original graph. Reconstructing physical witnesses after compression would
require replay or retained provenance. A native proof would need to verify
the incoming incidences, suffix relations, substitutions, strict removals
and disjoint sums. The current B2 format records actual physical sets.
An edit to an incoming edge can invalidate a child summary even when its
own outgoing slots did not change.

## Prefix results and cost

Each cell gives the original and compressed values. A product counts one
attempted prefix and child-class combination, including an empty
intersection. Gates count arithmetic operations on distinct-tree counts.

| Input | Largest prefix | Completed states | Products | Gates |
|---|---:|---:|---:|---:|
| Prefix 8 | 255 → 2 | 303 → 49 | 567 → 87 | 793 → 73 |
| Prefix 8 with identifying siblings | 255 → 255 | 336 → 329 | 2,942 → 2,942 | 2,650 → 2,650 |
| Prefix 16 | 65,535 → 2 | 65,631 → 97 | 131,183 → 175 | 196,665 → 153 |
| Full | 1 → 1 | 219 → 219 | 2,137 → 2,137 | 2,091 → 2,091 |
| Merged | 3 → 3 | 5,852 → 5,840 | 9,231 → 9,230 | 6,950 → 6,949 |
| Optimized | 14 → 7 | 28,421 → 26,627 | 86,563 → 84,888 | 116,385 → 95,236 |

Building the suffix relations costs extra. For $b$ owners and $r$ slots,
the diagnostic makes up to $b(b-1)$ incoming-set comparisons, then up to
$(r-1)b(b-1)$ child-set comparisons scanning backwards. Each set comparison
depends on the set sizes. It stores all column incidences and a pair of
bit masks per owner and step for nontrivial groups. Each nonempty product
visits the active owner bits in such groups. On the optimized input it
indexed 135,971 incoming edges, materialized 141,828 column entries,
made 24,178 incoming and 11,265 suffix comparisons, formed plans from
relations containing 54,168 entries in total and visited 35,208 active bits.
These are structural counters. A runtime comparison would also need to
charge allocation, indexing, hashing, integer operations, proof output
and verification. The nearly unchanged merged and full cases motivate
keeping the existing direct path for small prefixes.

On the three pinned inputs, both algorithms agree on the totals and all
10,824 distinct-tree support numerators. The diagnostic recomputes the
[pinned hashes](counts.json) of the combined rows using separately evaluated
raw and folded route support. The controls compare 64 seeded small DAGs
and both eight-slot examples against explicit enumeration. Prefix 16 uses
the [B2 closed forms](../../tests/topology_family/dag_queries.py) for every
support numerator.

**Why two states sometimes suffice.** In the prefix family parent $i$
requires a star in slot $i$ and accepts either shape elsewhere. Once a
star has appeared, one surviving owner admits the whole suffix. Otherwise
only owners of unprocessed slots survive. All parents share the UA address.
The two cases therefore suffice until the final acceptance test.

**Why this can fail.** Attach each parent $i$ to a different physical
ancestor with a sibling topology identifying $i$ on a common sibling span.
For each nonempty subset $S$ of star positions, the sibling probe $i$
accepts exactly when $i\in S$. The $2^n-1$ distinct rows force at least
that many labels in a deterministic summary answering all such probes
without rereading the prefix. The matrix has only $n$ columns and rank
$n$. This is an interface-specific bound. It imposes no such requirement
on a scalar total computed in a different order. The two fixtures offer
a joint test for Larch3 and the [strassen attachment argument](https://github.com/ognian-/strassen/blob/4e79e3d07dafb9b016bc15a042d948124a971752/composition/campaign30_collatz.md#the-information-carried-by-a-tree).
Any claim of minimality should supply continuations distinguishing the
retained states. Changing the exterior probes tests whether the argument
used exactly the intended interface.

## Mathematical provenance

The [strassen comparison, section 4](https://github.com/ognian-/strassen/blob/888e5b3b31193ce12d52a3841339b24cb4f41093/poly_complex_atg.md#4-a-calculation-that-connects-the-programs)
and [poly_complex Work 898](https://github.com/ognian-/poly_complex/blob/b0b5416e2567c51dce4047d60ee34fdc2055e96f/work-898.md)
separate derivations from reached endpoints. For the route-to-tree
incidence matrix $A$, $AA^{\mathsf{T}}=\operatorname{diag}(m_G(T))$, so
$M_k=\operatorname{tr}((AA^{\mathsf{T}})^k)$.
[Work 2101](https://github.com/ognian-/poly_complex/blob/b0b5416e2567c51dce4047d60ee34fdc2055e96f/finite-correspondence-witness-composition.md)
counts joined witnesses over a common address.
[Work 2086](https://github.com/ognian-/poly_complex/blob/b0b5416e2567c51dce4047d60ee34fdc2055e96f/hdag-composed-witness-nerve.md)
explains why compatible witness identities must survive composition.
The recurrence and measurements above apply those finite counting ideas
to the B1 fixtures. They require no tensor-rank or asymptotic assumption.
