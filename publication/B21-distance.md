# B21 · Checking the full two-NNI neighborhood on d10

[Adjacent-window implementation](../tests/topology_family/a18_expand_screen.cpp) · [Independent score check and profile projection](../tests/topology_family/b21_distance_classes.cpp) · [Restoring full responses](../tests/topology_family/b21_distance_expand.cpp) · [Replay](../tests/topology_family/b21_distance.sh)

[Marked choices](A21-B21/d10-distance-coverage.tsv) · [Raw windows](A21-B21/d10-distance-adjacent.tsv) · [Separated sweeps](A21-B21/d10-distance-separated.tsv) · [Recovered chart](A21-B21/d10-distance-expanded.tsv) · [Partial class test](A21-B21/d10-distance-classes.tsv) · [Five-port checks](A21-B21/d10-distance-table.tsv) · [Literal checks](A21-B21/d10-distance-literal.tsv) · [SHA-256 receipts](A21-B21/d10-distance-pins.sha256)

**No path of at most two rooted nearest-neighbor interchanges improves any of the $9.07703026997\times10^{123}$ named B20 AB trees.** We also closed the adjacent case left open by [B20](B20-distance.md) for all $5.11534387043\times10^{123}$ trees of A19 third. The reference pays its stem cost. All starting trees cost 629. The d10 unrestricted score remains between 628 and 629.

## The physical check on adjacent edges

The [A19 family](A19-enrichment.md) has 978,335 live raw states and 68,190,568 accepting products. Each state fixes an interior Fitch set per site, the sum of the internal prices, and a named clade. The A17 grammar reader checks the named partitions, product uniqueness, exact inside counts, every Fitch join, full reference prices and reachability in the subsequent outside traversal.

Two moves on one edge return to the start or produce a single move. [B20](B20-distance.md) already excluded a strict gain from any single move or two separated moves on third. Any remaining case uses two different incident internal edges, in either order. The three internal vertices incident to this pair expose five attached subtrees, including the reference side. The two end vertices each carry a pair of subtrees. The middle vertex carries the fifth. Starting at either end, exchange either member of that pair with the middle subtree, then exchange either member at the opposite end with the new middle subtree. These are all eight orders and choices. Both moves are evaluated together, with no intermediate cost cutoff.

In the rooted grammar, one window type expands both children of a production. The other expands one child and one incoming edge, choosing either side for the inner edge. The first is a balanced four-tip resolution, the second a chain. All possible old exterior masks are propagated from the reference down through accepting parent and sibling choices, separately by site.

At each site, fix the five port masks and compute the number of additional Fitch unions for a given resolution. Interior costs in the five branches cancel. For a fixed two-move choice, minimize the score **difference** against the old resolution over the available exterior masks. Sum those minima across sites. The same choice of the two moves is used at every site. Different sites may select different exterior paths in this relaxation. Thus a nonnegative bound excludes a gain for every physical exterior.

The raw index from [A18](A18-expansion.md) skips a window only when no site can save one unit under any orientation. It first allows any sibling decomposition of the same interior response class to certify that a site is irrelevant, then restores the actual state productions for relevant sites. The earliest site showing a possible saving owns the full window check. The cache may be emptied and rebuilt without omitting any candidates.

| Raw sweep | A19 third | B20 AB |
|---|---:|---:|
| Four-subtree windows | 10,184,945,315,517 | 12,048,311,909,185 |
| Ordered two-move choices | 81,479,562,524,136 | 96,386,495,273,480 |
| Windows after profile screening | 565,012,221,520 | 664,189,586,423 |
| Windows with a possible site saving | 37,094,224 | 39,961,898 |
| All-site bounds equal to zero among those windows | 73,579,560 | 79,236,300 |
| Negative bounds | 0 | 0 |

An orientation here is a local grammar configuration. Many different trees can realize it. The [marked tally](A20-B20/d10-distance-volume.tsv) for third gives $1.53301877942\times10^{127}$ choices counting each starting tree separately. Endpoint trees from different starts may coincide. A zero lower bound permits equality and by itself proves no physical tie. The raw sweeps took 194 and 311 seconds on the shared machine. We raised the A18 hard stop on full checks from 50 million to one billion in a temporary build. Both runs also fit under the original limit.

## Reconstructing the B20 joint purchase

The [B20 AB grammar](B20-enrichment.md) preserves equal prices in the available exteriors. A single compact state can contain different interior Fitch masks. Substituting its representative at a new exterior created by an NNI could hide a strict improvement.

The [reconstruction](../tests/topology_family/b21_distance_expand.cpp) first checks that each ordered child pair has a unique compact parent state. Starting with the actual tip observations, take every allowed product of the two children's recovered responses. Hashing or grouping is allowed only at fixed named span, full Fitch masks and internal price. This makes every original child choice available. The checker rejects a response split over two compact states and compares each original state's inside count against the sum over its refined states. Every root must price to 629 including the reference. The raw sweeps then repeat the independent grammar and score checks.

| B20 AB | States | Products |
|---|---:|---:|
| Compact input | 314,103 | 4,507,003 |
| Recovered raw responses | 1,025,697 | 72,279,732 |

Both represent the same $9.07703026997\times10^{123}$ named trees. The largest span has 24 recovered responses. A grammar expansion can become expensive when the number of complete profiles or their child products grows. No compressed-state claim licenses changing the available exterior domain.

The [B20 separated recurrence](B20-distance.md) uses each possible receiver's altered profile and the old grammar's one-change exterior envelope. It propagates the change through accepting ancestors, retaining unmerged components for upper rotations and combining compatible changes on forks. A single move cannot improve on either grammar, so the receiving change must save a unit relative to the other move acting alone. The result covers every intermediate price.

| Sweep | A19 third | B20 AB |
|---|---:|---:|
| Single orientations | 53,252,824,286 | 61,995,174,210 |
| Possible receivers of a separated improvement | 1,003,892 | 1,093,314 |
| Distinct changed responses at old states | 779 | 819 |
| Propagation attempts | 2,004,914 | 2,306,595 |
| Additional messages after pruning and merging | 9 | 11 |
| Partner queries | 943,673,499 | 1,083,615,435 |
| Complete joint bounds needed | 3,175,915 | 3,608,007 |
| Negative joint bounds | 0 | 0 |

On the shared host the AB expansion took 48 seconds, the receiver sweep 407, the separated test 50 and the tally 145. The last three used about 310, 34 and 109 CPU seconds. Frequency varied sharply under concurrent work. These are descriptive costs, with no speed comparison intended.

## Can response classes alone prove the adjacent case?

The [class experiment](../tests/topology_family/b21_distance_classes.cpp) drops the clade name and internal cost, retaining the **complete vector** of all site masks as a class key. Record every unordered class production and the union of possible exterior masks for each class at each site. A given pair of child vectors determines a unique parent vector. This is a finite list of local rules. No assumption of an acyclic class graph is needed.

For a class production $P\to X,Y$, the balanced mode checks all class decompositions of $X$ against all class decompositions of $Y$, with the exterior domain of $P$. The chain mode checks every decomposition of $X$ against every incoming class production ending at $P$ with one sibling. It uses the parent class's exterior domain. Interchange $X$ and $Y$ for the other choice. Sorting children only permutes the same eight endpoints. The permutation is fixed over the full vectors.

Each actual window appears in this local superset. Members of different named clades may now mix, and a class may borrow an exterior from a different occurrence. A negative class bound is inconclusive and calls for the raw test. When all class bounds are nonnegative the entire physical neighborhood is covered without matching the clade names. The site index groups decompositions by just the visible pair of masks for one site. Every hit reopens the two complete class alternatives before the all-site check.

On AB the 1,483 complete vectors give 54,293 distinct unordered class rules. We stopped this exploratory test after the first 10,000 rules in grammar order. Their 749,497,809 class windows include 12,943,269 with possible site savings. The all-site check still returned **27,289,968 negative bounds** on this prefix alone. This was enough to reject an exclusion based purely on class membership. The result is a warning for future steering experiments. A complete interior vector may be highly informative, yet the named operands and exterior incidence can decide whether a predicted opportunity exists. It would be useful to refine only the hit classes by their compatible decompositions and real incoming edges, retaining the coarse index on the rest.

## Independent controls

The [five-port audit](../tests/topology_family/b21_distance_classes.cpp) independently minimizes a Sankoff score over the four possible center bases and the four bases at each of the two adjoining internal vertices. Each port charges one unit when the incident base misses its supplied mask. A fixed center base separates the two side minimizations. This checks all $15^5$ nonempty DNA-mask tuples and their 6,075,000 endpoint differences, including ambiguous port masks.

The [literal controls](../tests/topology_family/b21_distance_literal.py) enumerate the 15 rooted binary resolutions of four labelled tips. Sharing one proper internal clade characterizes a single rotation between distinct resolutions. Walk twice through this graph, requiring no shared proper internal clade between start and endpoint. Each start has exactly eight such endpoints. As in B20, padding tips with reference observations and additional sites with singleton derived states reproduces the d10 reader dimensions without choosing a new topology preference. The controls include both rooted shapes, strict endpoints, uphill first steps and no-improvement cases. A separate two-tree fixture splits a compact state into distinct physical responses. Duplicating the same transition under two compact roots must be rejected.

The six controls found respectively one, one, two, two, zero and zero strictly cheaper endpoints. Both implementations recovered these exact totals. In each of the two cases with two improvements one path cost 631 after the first rotation. The compact fixture expanded from 594 states to 597 with both trees preserved. The duplicate transition failed the determinism check.

## What this tells a search policy

The two starting families overlap. Their [marked counts](A21-B21/d10-distance-coverage.tsv) must stay separate. An edge pair carries eight choices when adjacent, four when disjoint because the two disjoint orders commute. The count verifies the volume against the internal degree-three tally in [B20](B20-distance.md). The measured volume of AB alone is $5.35545\times10^{126}$ single, $2.72016\times10^{127}$ adjacent and $1.56090\times10^{129}$ separated choices. These count starts with marked choices and may revisit endpoints.

This distinction also matters for training labels. Even when a neutral or uphill purchase cannot lower the score on its starting tree, the rights it contributes may activate many new trees after recombination. A useful intervention test would record which newly accepted contexts permit a third move to save a unit. Compare this with the gain in named trees at 629 and keep the two labels separate. The [new B21 grammar purchases](B21-enrichment.md) are outside the checked neighborhoods as starting grammars. Neither a three-move exclusion nor a global certificate follows.

## Reproducibility

Use the [driver](../tests/topology_family/b21_distance.sh) with a new directory and the results root. This standalone experiment requires C++20 with GMP and Python 3.11 or later for the external audit. Allow 4 GiB scratch space and 6 GiB free memory. Larch3 has no added dependency.

```bash
tests/topology_family/b21_distance.sh /scratch/b21-distance ../ogi-phylo-results
```

The measured commands ran in stages under `larch3-A21-B21.zMYXFzug/distance`. The driver checks the A19 observations and grammar, the A20 separated receipts for third and the A20 compact AB file against their earlier hashes. The AB input must match the pinned incremental output byte for byte. Run the separate [B20 driver](../tests/topology_family/b20_distance.sh) to recompute the older separated sweeps from source if desired.

The temporary raw AB file and the binary scratch stream for consecutive passes of one build are regenerated each time. The raw digest and deterministic ledgers remain available after scratch cleanup. The [report check](../tests/topology_family/b21_distance_report.py) verifies the response groups, predecessor links, count identities and both complete raw sweeps. The truncated class pilot contributes only a diagnostic. Replay compares the receipts against their archived hashes.
