# B28 · Protecting d10 starts across three disjoint grafts

[B27 proof](B27-distance.md) · [Starting grammar](B27-enrichment.md) · [Replay](../tests/topology_family/b28_distance.sh) · [Local receipts](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/distance/)

**The [three-move union](A28-B28/d10-distance-union.tsv) contains $8.1815618793 \times 10^{119}$ distinct starts at 629, 8.82132 times B27's coverage.** The 33- and 20-tip replacements together added $2.7560436461 \times 10^{119}$ beyond what either could reach separately. Both orders of construction produced byte-identical grammars. We verified the combined panel by opening the 20-, 33- and 70-tip interiors in that order.

D10 uses 297 named tips, binary trees with unordered children and a charged reference edge. Every counted start has score 629. The two-move test uses rooted nearest-neighbor interchanges (NNIs). The three-move test allows loss of any three original proper clades, followed by every binary refinement. This contains the NNI ball even through uphill intermediate moves. Both results count **distinct starts**. Several paths may reach the same endpoint. The unrestricted 628 question remains open.

## Two moves throughout B27

**None of the [B27 starts](A28-B28/d10-distance-coverage.tsv) improves in at most two rooted NNIs.** This covers $1.1461699773 \times 10^{129}$ trees, 4.34067 times the previous count.

The [expansion](A28-B28/d10-distance-expanded.tsv) takes 414,752 compact states and 28,162,919 products to 3,445,590 raw Fitch states and 668,573,110 products. It checks every compact inside count, the absence of ambiguous compact products and every charged root price. A second raw forward pass counts marked branches. Its totals agree with a compact reverse pass, which weights each child product by its two interior counts and its parent's exterior count.

The [first sweep](A28-B28/d10-distance-separated.tsv) covered 2,478,229,268,372 orientations. The original exterior bound verified each single move. Allowing an exterior edit left 10,629,250 possible improvements in 1,398 groups. Propagating these responses through 13,478,352 lifts yielded 1,409 messages. Of 11,294,721,924 [separated queries](A28-B28/d10-distance-bounds.tsv), 17,064,316 needed full bounds. No negative bound remained in the sibling, chain or fork cases. Relative to the [B26 audit](B27-distance.md#two-rooted-nnis-on-all-b26-starts), the raw product count grew 1.208 times while the number of orientations grew 2.919 times. Each orientation opens two successive productions.

For adjacent moves we use the [grouped checker](../tests/topology_family/b26_distance_adjacent.cpp). An incoming arc can share a price with another when the full exterior domain of the parent and the entire sibling profile agree. For example, [state 325919](A28-B28/d10-distance-heavy.tsv) has 1,115,927 incoming arcs and 522,876 representatives. Multiplicities remain in the physical counts. Rotating the same edge again either restores the start or reduces to one move.

The [adjacent pass](A28-B28/d10-distance-adjacent.tsv) covered 7,308,957,771,828,352 orientations. The 172,479,320 fully evaluated windows gave zero negative bounds. Relative to B26, the orientation count rose 3.503 times while the [balanced and chain windows](A28-B28/d10-distance-shapes.tsv) required 18,025,056 fresh prices, down 12.15%. The larger grammar still uses 1,488 complete interior profiles. The number of exterior domains grew from 153,122 to 156,276.

## Selecting two further cuts

Use B27's notation. The earlier disjoint donors are $A$ and $B$. The panel $H$ has the compulsory substitutions through 34 tips, $R$ is its slice visiting the selected 70-tip state and $G$ is $R$ enlarged at that stem using B26. All these panels already have three-move certificates.

First reopen the 70-tip interior of $G$ using the [B27 menu](A28-B28/d10-distance-proposals.tsv). Matching the old state to a single B27 state requires the entire old interior and all old accepting exteriors in the synchronized named product. In the new panel $X$, every earlier exterior can be combined with every new interior. Replacing the whole cut by an atom gives the identical exterior grammar, product for product. We therefore reuse B27's complete exterior price frontier for budgets zero through two and check the new interior against it.

For a disjoint second stem $y$ with just one old state on its span, write $I_y$ and $E_y$ for its interior and exterior counts and $F_y$ for the B27 replacement count. Conditioning on a visit to $y$ makes the stem compulsory. The potential increase over $X$ is $(F_y-I_y) E_y$. All products count physical named trees with their complete incidence constraints.

The [screen](../tests/topology_family/b28_distance_screen.cpp) ran on [3,905 of 5,482](A28-B28/d10-distance-screen.tsv) positive-gain proposals, taking all disjoint single-state spans through 73 tips. For each, the reverse pass lists every original combination of sibling and upper response at the stem. The lower bound adds their internal prices, the B27 minimum cost of meeting their masks and all forced interior bases at each column, and the disjoint four-gamete bonuses. It must reach 629 for **every** combination. Of the 3,905 cuts, 749 passed and 3,156 fell short.

The highest gain among those passing is a 33-tip graft. For comparison the leading 35-, 64-, 71- and 73-tip proposals in their respective size classes had minimum floors of 628, 622, 617 and 617. Rerooting each selected slice confirmed the screening decisions. A failed bound leaves the proposal unresolved. The highest passing cut disjoint from both selected spans has 20 tips. We take that cut as well. This leaves 747 passing proposals without an individual three-move audit. Their potential increases overlap and cannot be summed.

## Reverse the order of the proof

In $X$ the 33-tip stem has active slice $S$. Replacing that interior gives $W$. Applying the B27 two-sided calculation directly to $S$ would require computing the two-edit exterior that contains the already enlarged 70-tip cut. Instead use the following order.

1. Restrict $R$ to the 33-tip state. Call that slice $C$. Its three-move guarantee follows by inclusion. Enlarge the 33-tip interior to get $J$. Price the exterior with the smaller 70-tip interior still in place.
2. Enlarge the 70-tip interior in $J$. Check that this gives $W$ by comparing all exterior products after collapsing the 70-tip cut to an atom and matching the B27 interior. Recompute the exterior prices, since the 33-tip interior changed.

The 20-tip stem gives a second slice $T$ of $X$ and a second enlarged panel $Z$. Apply the same proof order, starting at its active slice $D$ of $R$. For the simultaneous panel $P$, start from the already verified 20-tip replacement $K$ on the smaller side. Condition $K$ on the 33-tip stem to get $M$, then graft the 33-tip and 70-tip interiors in that order. The [proof ledger](A28-B28/d10-distance-proof.tsv) records all seven steps.

| Receipt | Old → new | Tips enlarged | Other enlarged interiors during pricing |
|---|---|---:|---|
| `graft` | $G$ → $X$ | 70 | None |
| `bridge` | $C$ → $J$ | 33 | None |
| `double` | $J$ → $W$ | 70 | 33 |
| `first20` | $D$ → $K$ | 20 | None |
| `last20` | $K$ → $Z$ | 70 | 20 |
| `both` | $M$ → $L$ | 33 | 20 |
| `triple` | $L$ → $P$ | 70 | 20 and 33 |

The [20-tip control](A28-B28/d10-distance-local.tsv) illustrates why the elementary test is insufficient. Every one of ten unedited resolved responses matches literally. But when the stem disappears, 241 of 406 new exposed forests have no equal or cheaper old record at the same budget. With one interior contraction, five resolved responses also lack a match. This triggered a complete proof in the smaller exterior.

### Retained stem and an unchanged interior

For each new unedited interior response $p$ choose **one physical donor tree** with response $q$ and price $c_q$. Its old accepting exterior language must be the same. At column $t$, let $D_t$ contain every exterior root mask reachable through three contractions and refinements. It suffices that

$$
c_q+\sum_t [\exists e\in D_t : (p_t\cap e\ne\varnothing) \land (q_t\cap e=\varnothing)] \le c_p.
$$

The donor then costs no more than the proposed tree in every such exterior. This allows different worst exteriors at different columns. The donor itself is fixed across all columns. The [witness generator](../tests/topology_family/b28_distance_donors.cpp) stores the two named postorder state sequences for each transfer. A [separate reader](../tests/topology_family/b28_distance_witness.py) verifies the literal products and recomputes each mask and charge from the raw observations after removing 149 private changes.

Across 88 transfers, 74 responses matched literally. On $G$ to $X$ all 13 matched. On $C$ to $J$, nine of 13 matched literally. The remaining four all used [donor 0](A28-B28/d10-distance-donors.tsv) of the old 33-tip panel. For candidate 9 both columns 70 and 176 were disputed. Their attainable exterior masks were respectively 4 and 1, each a singleton. On $J$ to $W$, 11 of 13 matched literally and the two remaining transfers used columns 52 and 71. Columns are zero-based in the input observation order. The [domain ledger](A28-B28/d10-distance-domains.tsv) gives the actual Fitch masks as well as bitsets indexed by those masks.

The independent [projection check](../tests/topology_family/b28_distance_domains.py) uses the complete original exterior grammar. For each multiset of exposed masks it stores the minimum number of contractions needed. It enumerates the two branches of each possible root partition, while the pricing projection starts by choosing a cherry. The two implementations agreed at every disputed column, including when a second graft changed the exterior grammar. On each of [64 further patterns](A28-B28/d10-distance-domain-checks.tsv) we checked the minimum contraction distance to every attainable root mask over all 105 five-tip source trees and all 105 possible targets. The literal reference counts missing source clades. All four budgets occurred as minima.

### Changed interiors and contracted stems

If the stem is retained and at least one interior edge changes, at most two contractions lie outside. For a contracted stem only two further contractions remain in total. The [exterior DP](A28-B28/d10-distance-frontier.tsv) keeps the entire exposed forest and its price at budgets zero through two. We apply the same forced-base and four-gamete lower bound, then resolve each surviving exterior forest separately for the retained-stem check. In the contracted case, a single binary resolution must serve all sites. The [mixed ledger](A28-B28/d10-distance-mixed.tsv) counts all surviving exterior and interior forest pairs, with the budget charged separately on each side.

Every unedited exterior passes the floor, including when all three contractions lie inside. After resolving each edited exterior, every retained-stem price with a changed interior also clears the floor. Thus each interior DP can stop after one contraction. In the table the first two columns of counts are the exterior forests still needing work with the stem contracted. A trial combines one such forest with one affordable interior forest. If the combined branch price plus the number of columns with empty all-port intersection is below 629, we hold out one branch and resolve the remaining branches coherently.

| Step | At one exterior edit | At two | Mixed trials | Need refinement | Prices |
|---|---:|---:|---:|---:|---:|
| `graft` | 436 | 35,162 | 47,910,566 | 17,238 | 159,935 |
| `bridge` | 12 | 567 | 628,134 | 556 | 3,812 |
| `double` | 52 | 2,050 | 3,624,062 | 5,334 | 45,887 |
| `first20` | 224 | 6,354 | 4,055,436 | 227,978 | 2,196,154 |
| `last20` | 436 | 34,750 | 47,508,866 | 17,010 | 157,710 |
| `both` | 12 | 557 | 620,714 | 556 | 3,812 |
| `triple` | 52 | 1,958 | 3,534,362 | 5,106 | 43,662 |

Across 107,882,140 trials, none of 2,610,972 full prices was below 629. The 20-tip interior accounts for 84% of the full prices despite being the smallest cut. The [exterior work](A28-B28/d10-distance-frontier.tsv) depends on the active slice. On the final 70-tip step the 33-tip restriction reduced the number of surviving two-edit exteriors from 34,750 to 1,958.

## Counting named starts

The [independent product check](../tests/topology_family/b28_distance_overlap.cpp) verifies the inclusions and intersections on the unreduced named grammars. This calculation never uses the price quotient. All combinations must agree on every split and child state. The total common marked count must be 593 times the common tree count. Each panel also intersects with itself. If a tree had $k$ derivations, this product would count $k^2$ pairs. Equality to the original count verifies uniqueness.

The [pairwise intersections](A28-B28/d10-distance-overlap.tsv) give $H\cap G=H\cap X=R$, $X\cap W=S$ and $X\cap Z=T$. The overlap of $W$ and $Z$ is exactly $S\cap T$, already in $X$. None of these grafts meet either earlier donor. Only $H$ has a donor overlap, already subtracted in B27.

For the [joint check](../tests/topology_family/b28_distance_joint.cpp) we build $P$ in two ways. We open the 33-tip stem in $Z$ and independently open the 20-tip stem in $W$. Their grammar files match byte for byte. Let $U=X\cap P$, $V=W\cap P$ and $Q=Z\cap P$. Both intermediate orders also give the same $Q$ when the 33-tip interior stays old. The [joint intersections](A28-B28/d10-distance-joint.tsv) give $V\cap Q=U=S\cap T$. On this common exterior, the two interior choices are independent and $|P||U|=|V||Q|$. All other intersections use the actual named products. The increment over the old union is

$$
 (|X|-|G|) + (|W|-|S|) + (|Z|-|T|) +
 (|P|-|V|-|Q|+|U|).
$$

The four terms contribute $0.313138$, $3.071920$, $1.112984$ and $2.756044$ respectively in units of $10^{119}$. Intersecting each term with B26 full gives $4.6402145880 \times 10^{119}$ previously available starts in the final union. The other $3.5413472912 \times 10^{119}$ (43.28%) are new in B27. The certified union covers only $7.1381750 \times 10^{-10}$ of B27. All other B27 starts remain unresolved at radius three. The new B28 construction requires its own audit beyond this coverage.

## Reproduction

The controls repeat all 759,375 five-mask identities and [64 weighted six-tip cases](A28-B28/d10-distance-sankoff.tsv). For each six-tip case, the two-sided minimum agrees with literal Sankoff scores over the eligible members of all 945 rooted binary trees.

The first command validates the input pins, [output pins](A28-B28/d10-distance-pins.sha256), the named donor trees, the independently projected domains and the published summaries. The second runs the complete audit into a fresh directory ending in `distance`. It uses Bash, g++ with C++20, GMP, zstd and Python 3.11 or later. Set `B28_SERIAL=1` to keep the independent raw volume recount separate from the separated-pair calculation. By default they overlap only on hosts reporting over 30 GiB available memory. Reserve 24 GiB of available memory and 3 GiB of disk for replay. This run used GCC 16.2.1, Python 3.14.10 and zstd 1.6.0. The compressed temporary snapshot occupied 883 MiB. Byte-level replay uses the same standard library since the frontier IDs can depend on hash table traversal. Elapsed times depend on host load.

~~~sh
tests/topology_family/b28_distance.sh --check \
  ../ogi-phylo-results/larch3-A28-B28.6yV6R34x/distance ../ogi-phylo-results
tests/topology_family/b28_distance.sh /scratch/distance ../ogi-phylo-results
~~~
