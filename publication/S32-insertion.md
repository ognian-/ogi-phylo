# S32 · Insert one named leaf on a certified set of edges

[Campaign 32](A32-B32.md) · [S31 obstruction](S31-boundary.md) · [All one-site shapes](S32-cores.md) · [Optional cuts](S32-separators.md)

The [C++ operation](../src/topology_family_insertion.hpp) builds an index for all optimal named resolutions of a star when deleting one leaf makes the informative columns compatible binary splits and at least one permissible placement remains. It handles multiple columns, repeated rows and a fixed, charged ancestor. Count, exact support, rank and inverse rank use the same operation. The [driver](../tests/topology_family/s32_insert.cpp) is a standalone research target. The normal larch3 grammar and its verifier are unchanged.

## Why this represents exactly the winners

Include the unary ancestor as a terminal in the unrooted tree. Direct an edge by the set of named tips on the side away from the ancestor. This includes the edge whose mask is the entire set of tips. A column with $k$ observed colors needs at least $k-1$ changes. If only one color repeats, that price works on every tree. Give all internal vertices the repeated color, or any observed color if none repeats.

Pick a named tip $g$. For every remaining informative column delete $g$ and require exactly two colors. Let $C$ be the set of remaining named tips with color different from the ancestor. A tree at the floor must display $C$ after deletion. Indeed at the floor the connected components of constant color are in bijection with the colors, so restricting to two colors leaves a separating edge. Conversely, for a resolution displaying $C$, the legal insertion edges $e$ are exactly these.

| Color of $g$ | Allowed edges |
|---|---|
| A third color | All edges |
| The color of $C$ | $e\subseteq C$ |
| The ancestral color | $e$ is not a strict subset of $C$ |

At the edge $C$ itself both old colors are possible. A third color can always be assigned on the new pendant edge. A forbidden placement destroys the unique binary split required at one change. These arguments apply also when deletion leaves only one named tip in $C$.

Combine the clades with the full set after deletion and its singletons. Reject crossing requirements. In a binary refinement of this hierarchy every explicit edge is fixed. A junction with $k$ children contributes $k-2$ additional edges, each a proper union of at least two children. Every such union gets the same answer to every placement test. The tests refer only to hierarchy clades, and every new edge is inside the junction, outside each of its individual children in the sense of containment, and distinct from every tested clade. Testing one representative therefore suffices. The resulting number $p$ of legal edges is independent of the chosen refinement.

The count is $p\prod_j (2k_j-3)!!$ over internal junctions. A positive count attains the sum of column floors. Every global optimum must then attain every floor and hence arise here. Deleting $g$ and suppressing its parent recovers both the original resolution and the insertion edge uniquely. The automatic scan takes the first successful pivot. Adding answers across pivots would repeat trees.

## Support and access

To require a physical clade $X$ without $g$, require $X$ in the hierarchy and forbid insertion strictly inside it. If $g\in X$ and $X\ne\{g\}$, require $X$ without $g$ and allow insertion only at or inside that remaining clade. The singleton $g$ is automatic. This handles arbitrary simultaneous requirements, including zero support. For a binary rule with disjoint daughters $X,Y$, ask for $X,Y,X\cup Y$ together. They force the full rule in a binary tree.

Resolve junctions in a deterministic order by inserting units on edges sorted by mask. With $j$ units installed the next digit has $2j-1$ choices. The last digit selects one of the $p$ sorted permissible edges. Reverse deletion recovers all digits. A requested tree must round-trip exactly. This also works inside a conditioned family. The header uses 128-bit masks and fixed-capacity integer arithmetic for 2–127 named tips. The line driver accepts up to 65,536 unambiguous DNA columns.

~~~bash
g++ -std=c++20 -O3 tests/topology_family/s32_insert.cpp -o /tmp/s32-insert
/tmp/s32-insert <<'INPUT'
family auto A A C C G
support 6
rule 6 8
unrank 0
rank 6,9,f
support 6 e
INPUT
~~~

The first answer `family 3 2 5 5 5` gives the zero-based pivot, minimum score, number of trees, permitted edges and hierarchy size. Subsequent answers are `3`, `1`, `6,9,f 2`, `0` and `1`. Masks use hexadecimal with bit zero for the first named tip. A tree lists all internal masks, including the full one. Indices use decimal from zero. Append clade masks to rank or unrank to restrict the family. `unsupported` means that this compiler supplied no proof. `none` means no such member or index. Malformed queries give `invalid`.

## Evidence

- The [small audit](A32-B32/s32-insert-small.tsv) checked 2,167 alignments against Sankoff on every named resolution. It found 4,079 valid pivot choices on 1,431 alignments. It expanded 18,065 winners with the automatic pivot, checked 78,471 clade and rule counts including zeros, and round-tripped another 749 conditioned ranks. The tests caught and corrected a two-tip rejection.
- On the [237 shapes at 17 tips](A32-B32/s32-insert-boundary.tsv), 36 work through this operation, including six of the previous 161 arity refusals. The first is six A, ten C and one G with ancestor A. It has 11,104,377,409,125 winners. The [skeleton extension](S32-cores.md) handles all 237 shapes.
- The [33 size pairs](A32-B32/s32-insert-scale.tsv) agree with the S31 index in the **same rank order** at all 4,250 tested positions, with 6,897 support queries also checked by inclusion–exclusion. At $a=63,c=64$ including the ancestor in $a$, the 127-tip family needs at least 9,223,372,036,854,775,806 internal masks under the old disjoint grammar. The insertion index uses 128 explicit hierarchy masks and 251 legal edges per resolution.
- The [local timing table](A32-B32/s32-insert-time.tsv) separates compilation, generation, literal score replay and inverse queries. Each cell is the total for 64 calls. At $63,64$ the totals were 4.07, 30.27, 0.61 and 56.07 ms respectively on this shared host. Score replay here checks individual trees. The all-tree proof comes from the placement theorem. The scale and malformed-input controls also passed with address and undefined-behavior sanitizers.

[Replay both indices](../tests/topology_family/s32_insert.sh) with `--audit` as in the [skeleton example](S32-cores.md#replay). The fixed-capacity index is deliberately separate from a production grammar file. Composing several such alternatives still requires a disjointness argument.
