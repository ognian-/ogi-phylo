# S33 • Positive intersections and exact excess

A DNA alignment here is an unambiguous fixed ancestor followed by distinctly named tips. Topologies are rooted, binary and unordered. Internal state assignments never multiply the answer. S33 makes the joint floor family directly indexable for two multistate partitions, and turns a failed floor into a bounded exact search.

## The four-tip obstruction

The [200 S32 examples](A33-B33/s33-triples.tsv) all have a one-change gap. Every pair of sites is jointly convex, but the three are never jointly convex. Each informative character on five terminals has at most one unit of excess. With two states the rarer class has size at most two. With three states a majority extension costs at most three. Four states leave at most one repeated class and impose no constraint.

Consequently any resolution of a retained pair misses exactly the third site, by exactly one. The three pair families are disjoint. We get **140 families of three and 60 of five**, 720 named winners in all. For example, on `AAACC / AACCG / ACAGC`, written ancestor first, there is one winner apiece missing x, y or z. All 8,000 clade and whole-rule queries were checked including empty conditions, along with rank inversion, exact name sets, an independent Sankoff enumeration and trivalent charts.

## How to index the intersection

[Positive](../tests/topology_family/s33_positive.py) retains the [single-character construction](S32-intersections.md). Collapse each minimal color subtree in a convex resolution. The result fixes one skeleton including the unlabeled branch vertices. For each column choose exactly one skeleton. Conjoin its edge splits with all forced binary cuts. A clade is oriented away from the ancestor. Crossing requirements reject that product immediately. Repeated partitions pay their full score but impose their constraint once.

At a color, two ports leading to other colors cannot form a cherry detached from the color's own terminals. Any detached group of ports contains such a pair. This yields a list of forbidden splits. A forbidden split already required rejects the product. One crossing a required split is impossible and drops out. Every surviving pair belongs at one vertex of the common unresolved tree. Its two sides are already edges. If these edges were separated along a path with another branching vertex in between, that path would contain an edge crossing the requested pair split. Resolving each remaining vertex with those cherries excluded is therefore sufficient.

Each original character has at most three incident ports per color. A junction in a refinement belongs to at most one color of a given skeleton. Hence at most six units need special treatment per junction for two multistate partitions, even after imposing further clades. Enumerate the unrooted tree on these units first, adding arbitrary ordinary units to reach four when possible. This needs at most 105 local bases. After four units the bad cherries are disjoint. Inserting a free unit on either pendant edge destroys that bad cherry. No new forbidden cherry can arise. For eventual degree `d`, current degree `j` and `b` bad cherries, the number of completions is

```
C(d,b) = [b = 0]
C(j,b) = (2j − 3 − 2b) C(j + 1,b) + 2b C(j + 1,b − 1).
```

Omit the second term for zero bad cherries. At degree three return the sole resolution. The construction also covers two complementary forbidden pairs on a quartet. Subdividing an edge breaks only the cherry on that side. Use the resulting nonnegative branch widths to choose the next insertion edge or invert that choice by deleting the last unit. Use products across vertices and sums across surviving skeleton tuples. Uniqueness follows from contracting the original color cores and then undoing the fixed insertion order. A singleton tip remains named even when another tip has identical letters.

`section(*masks)` conditions the index by adding required clades and re-resolving the affected constraints. Requiring `x`, `y` and `x | y` together fixes a whole binary rule. `support`, `rule`, `rank` and `unrank` work on this conditioned family. A zero count proves the site floor impossible under those constraints. Product overflow and more than six special units raise `Limit`. Additional columns work whenever those same bounds hold.

## Exact search after a failed floor

[Excess](../tests/topology_family/s33_excess.py) groups equal partitions, preserving each multiplicity and original site indices. A failed partition costs at least its multiplicity. Visit subsets in increasing sum of those weights. Compute the conditional positive family of the complement. Empty complements certify infeasible choices. Stop only when the next lower charge strictly exceeds the best attained excess.

If every omitted site has maximum excess one and no proper subset has a feasible complement, the entire current family belongs to this allocation. Otherwise filter each surviving cell by a binary clade DP. It rules out forbidden clades and every clade crossing a required one. A complete binary hierarchy compatible with all the requirements necessarily contains them. For the omitted columns retain the entire vector of inside costs and Fitch sets, then add the ancestor edge. Only accept roots that actually failed every omitted column. Thus a topology feasible in many relaxations enters once, in its exact failure set. Distinct excess vectors remain separate even at equal weighted price. Rank intervals remain disjoint. Conditioning before this optimization can change the best price.

The default failed-floor search stops with `Limit` beyond 12 distinct informative partitions, beyond ten named tips when a variable-cost filter is required, or on exceeding its product or join allowance. A refused calculation supplies no exact result. The larger convex grids use the direct positive index. An additional unrestricted junction at 1,024 named tips checks iterative completion counts against the double factorial and inverts the first rank. A three-tip regression retains clade 5 on ancestor A and tips C, C, A through every deletion layer, even with a one-pass iterator. It has exactly one solution at price two.

## Measurements

| Population | Signed products | Positive products | Final signed terms | Final positive cells |
|---|---:|---:|---:|---:|
| [All 2,137 fixtures](A33-B33/s33-fixtures.tsv) | 12,645 | 14,894 | 3,601 | 3,956 |
| Exactly two multistate partitions, 298 fixtures | 5,934 | 6,995 | 549 | 659 |
| [35 larger grids through 127 tips](A33-B33/s33-grids.tsv) | 23,287 | 24,253 | 327 | 364 |

Products count attempted term or skeleton combinations. The signed representation is smaller here. The positive form buys direct access by rank and positive allocation blocks. Both agree on every count. The grids include 63 rank checks and 189 conditional rule checks, reaching a 175-digit family. [Process clocks](A33-B33/s33-positive-clocks.tsv) are observations from a shared machine.

Of the small fixtures 1,795 attained the floor, 184 needed only unit allocations and 158 needed a profile filter. All 23,623 winning names and prices agreed with exhaustive scoring. The maximum weighted excess was 15. The positive floor checks covered 162,115 support queries and 13,994 conditioned rank probes. On the 158 filter cases the omitted-column DP paid 20,163 profile joins against 48,911 for the full centroid comparison given the optimum cap. Profile joins varied in width, and skeleton construction and subset search are separate costs. These totals do not establish a timing advantage.

[U33](U33.md) applies the pair and triple obstructions to the exterior of an active search. [S33 separators](S33-separators.md) address the separate question of optional marker families.


## A physical instance of the same proof

At [d10 state 31926](A33-B33/d10-distance-resolutions.tsv) nine surviving price tests expose three exterior and three interior ports. Each has 623 changes already charged, comprising 149 private, 384 exterior and 90 interior changes. Every job has the same five variable columns on these ports. Their zero-based indices are 125, 160, 228, 274 and 286.

Sites 228 and 286 contribute one unavoidable singleton change each. Sites 125 and 160 require the same binary split, separating ports 0 and 1 from the other four. Site 274 crosses that split. Any resolution losing the repeated split costs at least two extra changes. Keeping the repeated split loses precisely one at 274, whose minority state occurs twice. Therefore the exact minimum is 623 + 5 + 1 = **629** and its entire local family is the 15 binary refinements of the repeated split. The two incompatibilities share 274. Charging them twice would incorrectly exclude all 15.

The [independent reconstruction](../tests/topology_family/s33_ports.py) reads the exposed masks directly. It gets [all nine counts](A33-B33/s33-ports.tsv) by positive conditioning and multiplicity, with no failed-character profile joins. Each centroid cross-check uses 263 vector joins including verification. The two indices and exhaustive scoring agree on the same names, all 31 clade and 90 whole-rule queries per job, including zeros. In the [support table](A33-B33/s33-port-support.tsv) port 0 is the anchor and bits 0 through 4 denote ports 1 through 5. This covers one repeated six-port problem in nine contexts. It gives no general d10 floor or ninefold increase in coverage.
