# B22 · The d10 wave family at two rooted NNIs

[Packed adjacent sweep](../tests/topology_family/b22_distance_adjacent.cpp) · [Literal checks](../tests/topology_family/b22_distance_literal.py) · [Named receiver comparison](../tests/topology_family/b22_distance_receivers.py) · [Receipt audit](../tests/topology_family/b22_distance_report.py) · [Replay](../tests/topology_family/b22_distance.sh)

[Raw expansion](A22-B22/d10-distance-expanded.tsv) · [Adjacent windows](A22-B22/d10-distance-adjacent.tsv) · [By shape](A22-B22/d10-distance-shapes.tsv) · [Transmission](A22-B22/d10-distance-separated.tsv) · [Joint bounds](A22-B22/d10-distance-bounds.tsv) · [Receiver changes](A22-B22/d10-distance-delta.tsv) · [Marked volume](A22-B22/d10-distance-coverage.tsv) · [Mask tests](A22-B22/d10-distance-table.tsv) · [Physical controls](A22-B22/d10-distance-literal.tsv) · [SHA-256 receipts](A22-B22/d10-distance-pins.sha256)

## Starting language and scope

**No path of at most two rooted nearest-neighbor interchanges from any tree in the B21 d10 wave family lowers the score.** This includes uphill first moves. The conclusion is local to these starting trees and the rooted NNI neighborhood. It leaves larger moves and all newer grammars open.

The [B21 wave](B21-enrichment.md) is the union purchase of all six frozen and adaptive arms on the full B21 donor. Its accepting chart contains $1.2280710561021369\times10^{125}$ distinct rooted unordered binary trees on 297 named tips, scored at 629 with the fixed reference edge. The d10 unrestricted score remains between 628 and 629.

We [refined the compact states](B21-distance.md) before any change in exterior. Keep the full named clade, all 312 Fitch masks and the internal price. Reconstruct every compatible pair of child responses, compare the sums against each compact count and verify every root. The input's 324,271 states and 5,097,621 products expand to 1,287,678 states and 95,519,855 products over 324,070 named spans. Peak raw width is 24. Across the accepting choices 1,109,165 states admit multiple exterior responses. There are 6,596,309 variable state-site cells.

The two physical sweeps independently read the refined chart, check every partition, join, count, reference price and reachable state, then project possible exteriors **at the actual named state**. The first chosen exterior is coherent across all sites. The union of the masks available at a single site is exact there. Choosing among these sets independently across sites relaxes consistency, so a summed minimum is a safe lower bound on the signed change.

Two moves on one edge return to the start or reduce to one move. For different edges, their endpoints either overlap or are disjoint. The [B20 argument](B20-distance.md) handles disjoint edges by placing a receiving rotation second. After proving single moves nonimproving, a strict pair must gain relative to the other rotation alone. The recurrence tests a conservative one-edit exterior, propagates possible gains through accepting ancestors and tests both orders on upper joins and combinations at forks. Every score of the first edit is allowed.

| Single and separated sweeps | B20 AB | B21 wave |
|---|---:|---:|
| Single orientations | 61,995,174,210 | 133,831,154,672 |
| Possible receivers | 1,093,314 | 1,669,559 |
| Named response changes | 819 | 897 |
| Attempted transmissions | 2,306,595 | 3,669,205 |
| Retained messages including receivers | 830 | 908 |
| Partner queries | 1,083,615,435 | 1,648,484,090 |
| Full joint bounds | 3,608,007 | 4,856,342 |
| Negative joint bounds | 0 | 0 |

The wave's single sweep needed 5,735,231 full receiver checks. Every lower bound against the unchanged exterior was nonnegative. Among the possible receivers, 10,715 had an unchanged-exterior lower bound of at least +1, including 188 of at least +2. The separated test retained 73 transmissions before merging 62 equivalent responses. No unresolved case remained.

The [marked-choice tally](A22-B22/d10-distance-coverage.tsv) distinguishes starting trees, counting $7.24562\times10^{127}$ single choices, $3.67929\times10^{128}$ ordered adjacent choices and $2.11182\times10^{130}$ separated choices with commuting orders identified. Two different choices may reach the same endpoint. The exact tally used 425 seconds elapsed and 126 CPU seconds.

## A packed test on adjacent edges

Two adjacent edges touch three internal vertices. Cutting off the five external arms gives two end pairs and a center arm. The [B21 sweep](B21-distance.md) checks both orders, with two choices at each rotation. Physical windows come either from expanding both children or from expanding one child and one incoming edge. The old response-class watch list remains a necessary condition only. Every surviving site is tested on its named alternatives.

**If four of the five ports permit one common base, then the site cannot change the cost at either step.** Assign the common base to all three internal vertices. All five ports agree or one mismatch suffices. In the latter case zero would require a base shared by all five. Both conclusions hold for every resolution of these ports.

For fixed masks $a,b,c,d$, let $e$ be the intersection of all exterior masks at this site, which may be empty. Any bit of the following expression witnesses the condition simultaneously for every possible exterior.

$$
(a\cap b\cap c\cap d)\ \cup\
\left[e\cap\big((a\cap b\cap(c\cup d))\cup(c\cap d\cap(a\cup b))\big)\right].
$$

Pack the four-bit masks of 16 sites in a word and visit the zero lanes of this expression. The remaining sites still minimize each of the eight endpoint changes over the original exterior set. No suppressed lane can have an earlier saving, so the first-site rule for avoiding duplicate windows is preserved. The audit separately maximizes each change and evaluates the actual two prices on one reachable exterior. The minimum, actual value and maximum must be ordered in every case.

| Adjacent sweep | B20 AB | B21 wave |
|---|---:|---:|
| Complete interior vectors | 1,483 | 1,488 |
| Physical local windows | 12,048,311,909,185 | 26,901,724,000,296 |
| Ordered choices | 96,386,495,273,480 | 215,213,792,002,368 |
| Windows with a possible site saving | 39,961,898 | 57,379,025 |
| Zero lower bounds in these windows | 79,236,300 | 113,678,166 |
| Negative lower bounds | 0 | 0 |

The full wave sweep exceeded the original A18 hard stop of 50 million fully checked windows. Across the 57,379,025 windows charged to their earliest saving site, **115,328,241 site evaluations replaced 17,902,255,800**. The factor of 155.23 measures window-site combinations reaching the score calculation, counting each site once even when several exterior masks are possible. It excludes indexing, preprocessing and the work of finding the earliest site.

The class filter left 1,643,728,815,611 windows, about 6.11% of the original set. Testing the named alternatives for a possible site saving produced 57,379,057 hits. Just 32 repeated a previous window at another site. Only 2.01 sites per fully checked window needed explicit scoring on average. For the next scaling step, optimizing the scan over named alternatives appears more promising than extending the arithmetic shortcut.

Of the zero bounds, 113,420,132 had upper bound zero as well, certifying neutrality in every accepting exterior of their particular window. Taking the first coherent exterior at each relevant state produced 113,422,074 ties. Among those, **29,337,096 (25.87%) cost 630 after the first rotation**, including 2,078,242 in the balanced and 27,258,854 in the chain case. None of these particular ties passed through 631 or above. The other 256,092 zero bounds need a different exterior or a tighter exclusion before classifying them as ties.

These are local orientations within windows with some possible site saving. The filter ignores many neutral choices, and each orientation can represent multiple named trees. Neither the percentage nor the maximum observed intermediate score extends to the entire family. The 1,942 extra witnessed ties above the uniform guarantee illustrate why following an actual exterior can help after screening.

## Comparing receiver rights across grammars

The driver rebuilds the exact B20 AB raw chart and checks its prior SHA-256 digest. The [synchronizer](../tests/topology_family/b22_distance_receivers.py) independently computes the response of the first product per state in both charts with Python integers and verifies the two old productions and rotated masks of every receiver representative. A receiver key comprises its named clade, full original masks, price and full altered masks. Row numbers alone have no cross-run meaning.

For each new receiver group at an old state, enumerate every old child rotation there without filtering by the old exterior. This gives three cases. A matching old rotation that failed the previous exposure test has become eligible through a changed exterior. Without such a rotation, the new response requires a local product added to a former state. The remaining case requires a newly available source state. The comparison also checks every retained multiplicity and both signed bounds for monotonicity.

**Half the new named groups became eligible through an exterior change alone.** All 1,554 local rotations in those 39 groups already existed in AB. What changed was their ability to pass the necessary condition for a saving in the one-edit exterior envelope. None ultimately achieved a strict gain. This separates growth of local choices from changes in the demand those choices can meet.

| Wave receiver group | Groups | Local rotations already available in AB | New local rotations |
|---|---:|---:|---:|
| Exposed in both runs | 819 | 1,093,314 | 568,442 |
| Newly exposed through the exterior | 39 | 1,554 | 0 |
| Newly available response at an old source state | 8 | 0 | 812 |
| New source state | 31 | 0 | 5,437 |

Both signed bounds stayed exactly equal on every retained group, even as these groups gained 568,442 local rotations. An incremental search that checks only newly acquired rotations would miss 39 of 78 new groups. A better experiment would keep an index of previously inactive rotations by affected site and gained bases. Whenever a state gains an exterior mask, revisit the indexed changes capable of benefiting from it.

The [changed-site diagnostic](A22-B22/d10-distance-edits.tsv) deliberately keeps only the list of triples giving site, previous mask and altered mask. This drops the named span, price and untouched sites. It can index a historical observation for steering. Restoring those fields is essential before certifying compatibility.

The AB ledger included 225 such forms across 104 sites. Wave includes 237 across 106 sites. Of 1,669,559 possible receiving orientations in wave, **1,668,700 match an entire earlier edit list**. Among the 78 newly exposed named groups, 63 use a previously seen list. The [remaining 859 orientations](A22-B22/d10-distance-novelty.tsv) illustrate what a history-based policy might miss.

| First novelty relative to AB | Distinct lists | Named groups | Orientations |
|---|---:|---:|---:|
| Strict subset of a known list | 2 | 2 | 2 |
| Previously unseen pair of individually known edits | 7 | 10 | 617 |
| Previously untouched site | 3 | 3 | 240 |

There was no additional list with known pairs but no joint witness inside an earlier list. That observation concerns this particular transition between nested grammars. Frequency is weighted by local multiplicity, the two runs share most of their structural choices and there is no success label at 628. A prospective policy could reuse a dictionary of complete edit lists, then reserve budget for previously unseen pairs and sites. Measure its coverage of **new named groups** and of actual activations separately. Replaying a known list at a new clade still needs physical compatibility checks.

## A safe filter for a third move

Let $W$ denote the accepted wave language. If a sequence of three rooted NNIs from $W$ improves, its tree after $k$ moves must have minimum rooted NNI distance **exactly $k$** from $W$. Otherwise a shorter route to that intermediate tree followed by the same suffix would improve in at most two moves. In particular, after two moves the tree cannot even be one exchange from another accepted tree.

For three pairwise separated edges the rotations commute. Thus the condition holds for every subset of one or two of the edits. A useful next experiment would test the singleton against the old grammar, then seek any one-move repair of each two-edit subset back into the grammar. One successful parse rules out the triple. The parse must match the complete altered topology, including all ancestors. An available split alone cannot justify pruning. This filter uses membership in a physical language and can precede a more expensive test of exteriors after two changes.

## Validation and replay

The score oracle independently solves the five-port Sankoff problem on all 759,375 nonempty DNA-mask tuples. A fixed center base makes the two remaining internal bases independent. This checks 3,037,500 first-step changes and 6,075,000 endpoint changes. Exactly 517,045 tuples admit a common base at four ports. A separate packed test checks all sixteen offsets against neighboring masks.

The [literal oracle](../tests/topology_family/b22_distance_literal.py) pads small exact trees to the d10 dimensions and visits every incident pair of internal edges in the undirected tree with the reference leaf attached. Enumerating matchings of two disjoint cherries on five ports gives 15 resolutions. A first NNI shares one cherry with the start. A second on the opposite edge shares one cherry with the intermediate and neither with the start. This yields exactly eight directed paths. The test compares prices, counts of active sites and ties through uphill first moves against the packed sweep. It also compares full raw totals with the earlier all-site code and reruns the two-tree compact fixture and malformed duplicate control.

All nine literal cases matched, including 14 improving paths, ties via 630 and via 631 or above, and two cases with no candidate windows. The two-tree fixture had five states with varying exteriors and both sweeps agreed. The optional all-site rerun on wave was omitted. The packed implementation used 729 seconds elapsed and 266 CPU seconds. The one-edit envelope used 505 and 255 seconds respectively, the separated test 148 and 52. The shared machine experienced severe contention and frequency changes. No matched wall-time comparison was made.

Run the standalone experiment with C++20, GMP, Python 3.11 or later, a new directory, about 6 GiB of scratch disk and 8 GiB of free memory. No extra dependency is linked into Larch3.

```bash
tests/topology_family/b22_distance.sh /scratch/b22-distance ../ogi-phylo-results
```

The measured commands ran in stages under `larch3-A22-B22.UlN4aieW/distance`. The driver runs sequentially. It verifies all source hashes, regenerates temporary raw files and the exchange stream, performs the checks, compares the deterministic receipts and removes scratch files. The extra option `DENSE_CHECK=1` reruns the original all-site adjacent checker on the entire wave in addition to the controls. Both versions use the same named-state search domain.
