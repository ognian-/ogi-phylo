# B28 · When can two purchases share a reply?

**Keep direct pricing for these menus.** All seven pricing methods found the same ordered winner in every trial. The simplest full calculation was fastest on the pooled B28 offers and on the separate multi-state test. The most useful compression was logical. One announced withdrawal needed a new decision in at most two places per case.

A stronger warning emerged when the grammar grew. Across 243 ambiguous cuts, **all 6,076 shared live contacts increased in price** even though every tested yes/no answer about their availability stayed the same.

## Same value, same move, same four rights

Repeat [B27's local experiment](B27-enrichment.md#choosing-the-complementary-second-offer) on all intact double offers, before the portfolio cap. Keep one highest-priced exact tie between an intact and an unobserved crossed pairing per middle, then reserve all possible rights in decreasing tie price. The second offer must be intact and disjoint from the purchased rights. Exclude the competing intact lead from both menus. Require both menus to be nonempty.

The [native replay](../tests/topology_family/b28_reply.cpp) projects the inherited inventory onto the full chart. It checks intact and crossed witnesses by matching physical states. Every local price counts additional named winners at 629 in that chart. The two purchases are priced together. The ordered choice takes the first maximum, intact before crossed and descending standalone second price before split IDs. All pooled prices, bounds and choices agree with the original B27 and B28 path ledgers.

| Offers | Balanced cases | Ordered paths | Equal best value | Shared best reply | Strict gain over direct |
|---|---:|---:|---:|---:|---:|
| B27 | 32,746 | 316,111 | 23,337 | 22,798 | 2,154 |
| B28 proportional P | 1 | 3 | 0 | 0 | 0 |
| B28 adaptive Y | 205 | 695 | 101 | 95 | 32 |
| B28 reserved R | 91 | 297 | 41 | 37 | 8 |
| B28 all | 773 | 2,702 | 393 | 367 | 86 |

[Counts](A28-B28/b28-reply-cases.tsv) and [actions](A28-B28/b28-reply-actions.tsv) include the twelve individual histories. Across the four seeds there were 0, 14 and 7 cases before pooling within P, Y and R respectively. Combining inventories creates new crossings, changes eligibility and reruns the reservation order. These comparisons describe opportunities within a menu. They do not measure one sampler's yield per attempt.

Of 393 pooled B28 equal-price cases, 26 had disjoint optimal reply sets. In [one example](A28-B28/b28-reply-examples.tsv) the lead (366192, 82706) leaves only (235254, 15296), while (366192, 15296) leaves only (82705, 82706). Conversely, in 27 cases with a common optimum the first optimal reply differs. Intersect the complete sets when any common action will do. Preserve ordering when replaying a particular path.

The [four-right comparison](A28-B28/b28-reply-portfolios.tsv) gives a third answer. Of the 26 failures, seven can reach the same purchased set via different replies and 19 can share neither. In B27, 194 of 539 failures reach a common purchase. Sharing four rights can justify one final recount when history has no further role. A procedure that must send the same next instruction needs a shared reply. This distinction follows the [XLIX continuation test](../../strassen/composition/campaign49_proofs.md#3-price-action-and-continuation). It gives no license to merge trees.

## Announcing one lost permission

Start with the 367 B28 cases having a shared optimum. Announce one withdrawal from the union of reply rights, excluding either lead's rights. Hold prices fixed. If a shared winner survives, no remaining action can beat it in either smaller menu. Only a right present in **every** shared winning pair needs a new decision. There are at most two such rights. The shared choice may depend on the announcement.

The shortcut agreed with all 1,362 withdrawals. Reoptimizing 725 of them gave 530 with at least one empty menu, 96 with two feasible menus and no shared best, and 99 with a replacement shared optimum. Only **31 cases** retain a feasible shared optimum for every withdrawal. The independent [ordered-ledger check](../tests/topology_family/b28_reply_verify.py) also reproduces B27's 44,274 checks for 190,474 losses. Both experiments concern deletion at a fixed price.

## Actual ambiguous cuts

None of the 6,998 B28 middles with at least two observed doubles had multiple accepting states. We therefore ran a separate [withholding test](../tests/topology_family/b28_reply_controls.hpp) on the B27 and B28 grammars. This uses actual accepting placements and old rights. It contributes no new rotations to the main portfolio.

At each multi-state span, temporarily withhold every lower split producing it and every upper split consuming it. Each semantic tree traversing the span uses one of each. For every physical state sum all lower masses and upper masses independently and check against the chart's inside and outside counts. A lower mass counts the product of its children's inside counts. An upper mass counts a sibling interior times the parent exterior. A named contact is live when the two vectors have positive dot product.

Select up to six named splits per side, preferring different support patterns, including the support after restricting to the first physical child pair or marked context. Fill remaining places in name order. Test both the full masses and this unit restriction. A unit context retains every middle state accepting the chosen parent and sibling. Take one highest tied pair with replies in each class sharing lower, sharing upper or sharing neither. Allow every positive disjoint contact as a reply.

* [B28 weighted cuts](A28-B28/b28-reply-cuts.tsv) give 512 tests among 228 eligible spans out of 243. The marginal bound is loose on 17,582 of 17,678 paths. Using the bound as the price changes the ordered winner 22 times and strictly loses 19 times. At span `3003b400200000a008000f00`, with cut-local lead (7, 10), the bound selects (0, 26) over (6, 9) and gets 70.07% of the best joint gain.
* For 227 of 4,748 shared-side common replies, swapping tied leads changes the true price. Even a common best reply can have different prices. Among 478 equal-price cases 72 lack a common best, while 423 cases in all have one.
* [The transfer check](A28-B28/b28-reply-transfer.tsv) aligns contacts by the middle mask, numerically smaller lower child mask and upper parent, independently of state numbering. Of 6,474 sampled cells in each chart, 6,450 match by name. Their live/dead and unit results all agree. Each of the 6,076 live weighted prices rises. Recompute the weights on a grammar change even when reusing a checked support pattern.

The [founder cuts](strassen/d10-interfaces.tsv) reproduce 2/3 and 56/238 shared-side failures under the earlier one-per-profile restriction. A constructed panel uses all nonzero two-coordinate masses from 0 through 2 and four different starting inventories. Both small controls exhaust every positive balanced tied pair. They check the joint result by recounting admissions at the cut.

## What the shortcuts cost

For leads $a,b$ and second offer $(j,v)$ write $L$ and $U$ for lower and upper vectors at the same middle. The [pricing code](../tests/topology_family/b28_reply_engine.hpp) uses

$$
g_a(j,v)-g_b(j,v)=L_j\cdot(U_a-U_b)+(L_a-L_b)\cdot U_v.
$$

Treat the first term as a potential on lower vertices and the negative second term as a potential on upper vertices. Price a spanning forest of the common menu. Subtraction recovers every other difference. Contract known zero terms on a shared side. A one-state middle permits a stronger shortcut. The tied lead prices equal $(I+L)(O+U)-IO$ with old inside and outside counts $I,O$. A shared side fixes one positive factor and forces equality of the other.

**A forest saves full quotes but saves no further endpoint products once those products are cached.** Each omitted edge has a forest edge at each endpoint, so its two mixed products have already been computed. On a contracted side the unchanged product was available from the first lead. All 24 panels agree with this accounting.

| Method | B28 quotes | Scalar products | B28 CPU ms | Weighted cuts quotes | Scalar products | Cuts CPU ms |
|---|---:|---:|---:|---:|---:|---:|
| Direct, every path | 2,702 | 5,404 | 2.03 | 17,678 | 73,430 | 5.39 |
| Endpoint cache | 2,702 | 4,370 | 3.07 | 17,678 | 15,125 | 7.04 |
| Cache and forest | 2,692 | 4,370 | 4.63 | 13,807 | 15,125 | 8.37 |
| Cache and one-state reuse | 1,879 | 3,559 | 2.77 | 17,678 | 15,125 | 6.76 |
| One joint product per state | 1,879 | 2,652 | 2.43 | 17,678 | 37,781 | 9.26 |
| B27 positive screen | 870 | 5,598 | 3.43 | 6,011 | 60,108 | 8.45 |
| Keep both tie sets | 1,609 | 5,530 | 2.92 | 7,007 | 63,036 | 8.36 |

[Work ledger](A28-B28/b28-reply-costs.tsv) counts coordinate multiplications including zeros and the extra products for bounds. The joint calculation prices $(I+L_a+L_j)\cdot(O+U_a+U_v)-I\cdot O$, paying the baseline once per case. The positive screen prices the first path, then only strict possible improvements over it. This preserves the ordered winner but leaves incomplete optimal sets in 689 B28 cases. To preserve both sets, price the first path of each menu and keep challengers whose bound reaches or exceeds that menu's first price.

[Thread CPU](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/replies/reply-time.tsv) includes per-trial graph construction, cache lookups, misses and disposal after coordinate construction. Inputs, verification and global recounts are excluded. Small timings vary. Direct pricing also led on both of these panels in a [pilot](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/replies/pilot/reply-time.tsv) and an [independent rebuild](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/replies/repeat/reply-time.tsv).

An additional [retention test](A28-B28/b28-reply-retained.tsv) stores the mixed prices already computed during the initial intact and crossed lead scan. It retained 7,955 B28 values before reservation, including 3,585 unused. Their magnitudes alone need 398,449 bytes. The 5,404 lookups had zero misses. The [measured scan](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/replies/reply-scan-time.tsv) rose from 53.45 to 68.36 ms before 1.78 ms for retrieval and 1.23 ms for disposal. Recomputing the two terms is cheaper here.

## Fixed questions on the paired donors

The [reader](../tests/topology_family/b28_reader.cpp) takes the [eight most frequent donor tuples](A28-B28/b28-reader-donors.tsv) per stream, using tuple order on ties. Reconstruct the literal first children and first incoming contexts, check the source and rotation at 629, and name the rotated tree by its 296 nonsingleton clades. This deliberately favors reuse. There were 96 names across the twelve menus counting each menu separately, with only 141 further occurrences.

Choose the clade separating the most still-deficient pairs, breaking ties by mask. Offer a separating rooted triplet as well for a pair differing on only two clades. Stop at Hamming distance three. The [published banks](A28-B28/b28-reader-bank.tsv) required 13–20 questions each, all clades. All 1,616 single-bit errors on the original words decoded correctly.

The [edited-menu test](A28-B28/b28-reader-counts.tsv) tries all 590 rooted NNIs replacing each tree, without any parsimony condition. All 56,640 edits leave distinct candidates. No edited tree collides with an unchanged rival, but 18 give distance one and 367 distance two. Every menu needs a repair somewhere. On the first failure in each menu rebuilding restores distance three. The stale decoder still maps 56,582 changed trees to an old name within one bit. A successful decode alone says little about membership.

[Reader timing](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/replies/reader-time.tsv) uses the median of five batches with at least 8,192 queries, repeating the observed extra occurrences. All arms receive fully materialized sorted masks. A direct scan comparing complete names beat both the reader and the reader with an identity check on all twelve menus, before charging construction. Keep exact names. A reader on another representation would need its own measured reuse and a verified menu boundary.

## Replay

The [protocol](../tests/topology_family/b28_reply_protocol.txt) and [source digests](A28-B28/b28-reply-sources.tsv) specify the inputs. From the research checkout use a C++20 compiler, GMP and Python with its standard library. The [driver](../tests/topology_family/b28_reply.sh) reads a completed sibling `enrichment`. For a fresh run, point `work` to an empty destination or a new directory beside that enrichment.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A28-B28.6yV6R34x
tests/topology_family/b28_reply.sh --check "$run/replies" "$root"
work=$run/replies-replay
tests/topology_family/b28_reply.sh "$work" "$root"
~~~

The check reads archived files, verifies hashes and accounting, independently repeats the B27 and B28 pooled action and withdrawal tests and verifies the reader distances. A fresh run also rebuilds the native menus and trees and compares all deterministic tables byte for byte. Timings and break-even estimates remain local measurements.
