# B20 · Two separated nearest-neighbor interchanges on d10

[Starting M family](A18-pool.md) · [A19 necessary condition](A19-enrichment.md) · [Receiver sweep](../tests/topology_family/b20_distance.cpp) · [Pair recurrence](../tests/topology_family/b20_distance_pair.cpp) · [Literal checks](../tests/topology_family/b20_distance_literal.py)

**No rooted NNI path of at most two moves from any M tree reaches 628.** The new result closes all separated pairs, including paths through scores above 630. This combines with A18's single and adjacent checks for the same grammar. The result is a local exclusion around a constructed family. It leaves the global d10 interval at 628–629.

[Envelope counts](A20-B20/d10-distance-envelope.tsv) · [Changed paths](A20-B20/d10-distance-paths.tsv) · [Joint bounds](A20-B20/d10-distance-bounds.tsv) · [Physical choices](A20-B20/d10-distance-volume.tsv) · [Positive controls](A20-B20/d10-distance-literal.tsv) · [SHA-256 manifest](A20-B20/d10-distance-pins.sha256)

## What happened on M

The sweep reproduced A19's 17,559,334,520 oriented tripod choices, 1,760,290 complete receiver bounds and 605,787 negative envelope bounds. Of those negatives, 557,094 change one site only. There are **682 distinct altered responses** at 624 raw states over 92 affected sites.

The [group ledger](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/distance/M/groups.tsv) also shows why the old single-step score is insufficient for selecting a safe search domain. Among the 605,787 negative envelope bounds, 6,282 have old lower bound +1 and 188 have old lower bound +2. The latter must cost at least 631 if applied first. They still require a test in the changed exterior. Eventually all fail the joint test.

Joining the 682 responses through every accepting production made 764,378 attempts. Only 58 survived the exterior test for a more distant partner. Of these, 49 repeated another message. The longest stored witness for a surviving message used two additional joins. The checker uses no distance cutoff. A merge can discard another path to an identical message, so stored lengths describe representatives.

| Relative position | Response queries | Full joint bounds | Zero lower bound | Negative |
|---|---:|---:|---:|---:|
| Upper exchange into sibling | 124,480,350 | 653,533 | 612,639 | 0 |
| Upper exchange along chain | 310,188,962 | 971,093 | 971,005 | 0 |
| Different sides of fork | 1,554 | 1,554 | 938 | 0 |

All 434,670,866 partner queries close. Only 1,626,180 require full joint bounds. On a shared, intermittently throttled host, the receiver sweep took 261 seconds and the pair sweep took 23 seconds. These stages used about 182 and 16 CPU seconds respectively. The receiver sweep dominates the search cost.

## Transfer to the A19 third grammar

The [A19 third grammar](A19-enrichment.md) contains $5.115343870430189\times10^{123}$ named trees at 629. Recomputing both sweeps gave **no strict single or separated double NNI** in this larger family. We have no adjacent-edge result for third. The radius-two conclusion applies to M only. The newer [B20 purchase](B20-enrichment.md) has a different menu and is outside both sweeps.

| Stage | M | A19 third |
|---|---:|---:|
| Raw single orientations | 17,559,334,520 | 53,252,824,286 |
| Possible receivers | 605,787 | 1,003,892 |
| Altered receiver profiles | 682 | 779 |
| Lifts attempted | 764,378 | 2,004,914 |
| Lifts surviving before merging | 58 | 66 |
| Additional messages after merging | 9 | 9 |
| Partner queries | 434,670,866 | 943,673,499 |
| Full joint bounds | 1,626,180 | 3,175,915 |
| Negative joint bounds | 0 | 0 |

The second study took 542 seconds for the initial sweep and 141 seconds for the pair stage, about 316 and 98 CPU seconds. These measurements include reading each stage's input and writing its receipts. The extra cost of the marked volume calculation is reported separately. Both runs used one worker each on the shared machine. They do not establish matched throughput.

## Scope and separation

The primary domain is every tree in the A18 **M** grammar on the original 297 named tips, scored at 629 including the reference stem. Every raw state fixes a named clade, all site Fitch sets and the sum of its internal costs. Products of its two child languages are unrestricted. Consequently any interior attaining that state can be placed in any of its accepting exteriors.

View the reference as the extra root leaf. A rooted NNI exchanges a child of an internal vertex with the sibling of that vertex. For two disjoint internal edges, their four incident vertices are distinct, and the two operations commute when attached subtrees travel with their stems. If one edge lies below the other, choose the lower one as the receiving edge. For incomparable edges either choice works. In these orders the other edit changes only the exterior of the receiver's three interior subtrees.

This argument allows arbitrary distance and any intermediate price. Two adjacent edges need a different argument because the first exchange can change a port of the second. [A18](A18-pool.md) covered every adjacent pair on M. Repeating an exchange on the same edge gives the starting tree or a single exchange.

## A necessary filter, independently applied to every receiver

For a cut at raw state $x$ write $u_x$ for its interior Fitch masks. Let $D_0(x,k)$ be the set of old accepting exterior masks at site $k$. Let $D_1(x,k)$ also include every possible exterior mask after one NNI entirely on the far side of the cut. We use A19's conservative envelope for $D_1$. A19 propagates zero or one edited input up and down the grammar. At a join of two inputs with masks $a,b$ it also rotates every decomposition $F(m,n)=a$ against $b$, and vice versa, where $F$ is Fitch intersection if nonempty or union otherwise. The real decomposition is included. This may admit fictional masks.

For an altered interior with masks $v$ and signed cost change $d$, define
$$
L_j(x;v,d) = d + \sum_k \min_{q\in D_j(x,k)}
   ([v_k\cap q=\varnothing]-[u_{x,k}\cap q=\varnothing]).
$$
Independently minimizing each coordinate can only decrease the true cost difference. For one rotation of a tripod the internal change $d$ is zero. At each site its price is zero for a common base, one if at least one pair intersects and the triple intersection is empty, and two if no pair intersects. A strict improvement therefore requires a site where an exterior mask misses the old tripod and meets the new one. The index by child, site, possible gained bases and sibling mask lists every such rotation. A rotation qualifying at several sites is charged only at its earliest site.

First check $L_0\ge 0$ at every hit. A miss cannot have a negative $L_0$ because $D_0\subseteq D_1$. Thus every single NNI of an M tree costs at least 629. Any strict pair must have $L_1<0$ at its receiving edge. Otherwise the receiver cannot gain against the other NNI acting alone.

Group all surviving rotations by old state and complete new mask vector. Their paid internal costs coincide, so exterior behavior agrees exactly. Interior realizations in a group can differ. The first representative and multiplicity are enough for the existential test.

## Propagating the changed response

An active entry at $x$ is one surviving receiver beneath or at $x$, represented by its new masks and new internal cost. On each production $p=(x,s)$, compute the changed response at $p$ by joining the altered $x$ to the original $s$. Only sites changed at $x$ can differ at $p$. Keep the result for further travel if $L_1(p)<0$ and merge only equal responses at the same old state. This is safe because if the second edge lies wholly in the exterior of $p$, its price by itself is at least 629 and the signed score change from the altered branch is bounded below by $L_1(p)$.

The recurrence must also test exchanges that touch the current join. In particular **preserve the two components of a changed join for one further level before pruning its merged response**. This handles a possible rotation on the edge connecting that join to its parent.

1. For a nested pair, write $t$ for the altered branch and $a,b$ for unchanged side branches at the upper edge. Its old tripod is either $((t,a),b)$ or $(t,(a,b))$. Expose the other two resolutions. The first case uses the preserved components. The second uses each production of the unaltered sibling.
2. On each resolution compute the possible exterior of $t$ after the upper NNI. For example $((t,b),a)$ gives $F(F(e,a),b)$ for each old exterior mask $e$ of the whole tripod. If the altered branch cannot save a unit against this upper rotation alone, discard the pair. Otherwise join the full responses and test $L_0$ for the changed tripod against the original tripod.
3. For an incomparable pair, both orientations must have passed the receiving test, since either can be done second. At their unique joining production combine the active entries of its two children and test $L_0$ at that parent.

Every separated pair reaches one of these three tests unless already excluded. When changes travel to a joining production, each remaining partner edge lies in the exterior of the branch being lifted. This is precisely where the $L_1$ pruning argument applies. Each response query can cover many individual trees and edit sequences. A zero lower bound permits equality. A negative lower bound would leave a candidate requiring coherent traceback before any improvement claim.

## Next strict test

On M, any strict improvement needs at least three rooted exchanges or a more general move. One extension would propagate an exterior envelope for two changes. For three pairwise separated edges, take an innermost edge last. Its two partners acting alone cost at least 629 by the completed radius-two proof, so the final receiver would need a strict gain against that changed exterior. A safe envelope must allow edits in opposite branches and changes at a join with a previously changed component. Connected three-edge neighborhoods require their own local test.

## Physical size of the neighborhood

The [marked-choice tally](../tests/topology_family/b20_distance_volume.cpp) uses the complete starting grammar before filtering any rotations. Its count distinguishes two different starting trees even if their perturbations reach the same endpoint. For 297 named tips, the internal vertices form a tree with 295 edges. Write $d_v$ for degree in this internal tree and $B$ for the number of degree-three vertices. Then
$$
A = \sum_v \binom{d_v}{2}=294+B
$$
counts unordered adjacent edge pairs. This follows by summing $d_v-1+[d_v=3]$ since each degree is one, two or three. There are $4(43{,}365-A)$ combined choices of disjoint edges and exchange directions per tree, counting the two orders once. The adjacent case has eight ordered choices per edge pair.

The grammar computes the total by a marked inside recurrence. If children have inside counts $I_x,I_y$ and sums $A_x,A_y$, their parent contributes
$$
I_x A_y + I_y A_x + \binom{d_p}{2}I_x I_y .
$$
Here $d_p$ counts internal children and the edge to a parent when present. A separate degree-three tally checks the identity at the root. The marked volume measures how much the response queries cover.

| Starting family | Named trees | Single choices | Adjacent choices | Separated choices |
|---|---:|---:|---:|---:|
| M | 3.353064e122 | 1.978308e125 | 1.005394e126 | 5.765955e127 |
| A19 third | 5.115344e123 | 3.018053e126 | 1.533019e127 | 8.796425e128 |

The tally alone says nothing about improvement. In particular the adjacent column for third is just a count of choices. The two families overlap and their totals must stay separate. Computing these moments took another 43 seconds on M and 64 seconds on third, about 35 and 57 CPU seconds. [The table](A20-B20/d10-distance-volume.tsv) gives full integers.

## Positive controls and replay

The [literal controls](../tests/topology_family/b20_distance_literal.py) enumerate single moves and disjoint edge pairs of small rooted trees, score changed trees directly and check the same two compiled passes. They pad the small alignments to the d10 reader dimensions with extra reference-valued tips and columns having one to three singleton derived states. These columns have topology-independent cost. The first seven examples each have exactly one strict pair on the small tree. The eighth has none. The same fixtures also check the marked counts by explicitly classifying all unordered internal-edge pairs. The suite covers the three relative positions, longer chains and forks, and cases where **both** possible first moves score 630 or 631 before the combined score reaches 628. Every predicted negative on these single-tree controls matches the literal saving and relative position.

The [driver](../tests/topology_family/b20_distance.sh) accepts a new folder and an optional sibling results root with the archived A18 and A19 data. It requires C++20 with GMP and Python for external checks. Allow at least 3 GiB of scratch disk and 5 GiB of available memory for these inputs. Larch3 has no added dependency.

```bash
tests/topology_family/b20_distance.sh /scratch/distance ../ogi-phylo-results
```

The measured commands ran in stages under `larch3-A20-B20.Y4qyDlQF/distance`. Each large sweep verifies the raw tree counts, child coverage, exact Fitch responses, root price and reachability before filtering. The temporary binary stream connects consecutive passes of the same build. It has no proof status on its own. Replay constructs it anew. The manifest covers the deterministic outputs, including every initial response group and surviving path. IDs in the groups and paths are zero-based. The absent predecessor and sibling have sentinel 4294967295. Each group records one physical rotation and its multiplicity. Each lifted representative records the previous change and unchanged sibling state.
