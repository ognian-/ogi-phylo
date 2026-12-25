# Proposed campaign 36 after Strassen LII and LIII

25 December 2026 · [Campaign 35](A35-B35.md) at `b9dcf630` · [Local checks and results](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/README.md)

**Keep the unified walk central. Add a joint witness test at d10 and a test for when one payment can change another quote.** Both have small reproducible failures. The new d10 examples also show exactly where further linear pricing has to stop. Keep the [six work items already proposed](A35-B35.md#recommended-campaign-36), with the extensions below. These are retrospective tests. No campaign 36 outcomes or changes to credited bounds follow from them.

We reviewed the four local Strassen commits after `ecbb039` through `0256cac`. [LII](../../strassen/composition/campaign52.md) and [LIII](../../strassen/composition/campaign53.md) contain the new experiments. The two later updates concern Jones bounds, product lists, lifts and figures. We found no further Larch3 measurement there. The [LIV plan](../../strassen/composition/campaign54_plan.md) suggests useful tests on two-leaf moves and changed rewards. Treat them as open questions.

## U36 · Can the paid observations choose a first move?

Run the partial profile filter, 18Q continuation and restart, eight rows alone, the physical ambiguity screen and selective continuation on new founder, donor and synthetic windows. Price both cold starts and reuse. Keep the deadlines, the full projection refund and cost through complete support. Preserve the recurring [minimum search](U35-obstructions.md) over descent, neutral moves and a one-point climb crossed with blind, clade-diverse and rule-diverse ties.

* **Find two starts with the same observations and incompatible exits.** In [LIII's forest search](../../strassen/composition/campaign53_forests.md), two programs revealed the same 1,033 edges and needed disjoint first actions. A directed opening followed by depth eight recovered all 116,820 feasible cases in 162,150,610 edge visits against 253,730,590 at uniform depth twelve, with more excess cost. For each small walk, enumerate the legal first actions leading to success by the deadline, then those giving minimum total work. Intersect each set across starts with the same paid transcript in the same action coordinates. Require an empty intersection with all individual sets nonempty. Check larger groups even if every pair intersects. Try a different probe order and charge the first distinguishing read.
* **Shrink failures under the actual policy.** Start with the six-tip barrier, both U34 stalls and the 12-tip, 13-site reduction. Keep regression and fresh groups separate. Preserve the gap and absence of an improving exit throughout the neutral component for a barrier. For an observation failure preserve identical visible history, the shared budget and incompatible actions. Add count-only payment and refill reversals. Record the deletion tests and the scope of any minimum claim.
* **Freeze probes before changing edit type.** [LII's 26 clade and rooted-triple questions](../../strassen/composition/campaign52_decisions.md#two-phylogenetic-tests) passed training but left seven collisions on the held five trees. [LIII](../../strassen/composition/campaign53_decisions.md#repairing-rooted-trees-across-edit-types) needed six extra questions for distance three on 22,220 swaps. All 930 nearest-neighbor interchanges passed, including 272 that produced trees already seen among the swaps. Single-leaf regrafts left 82 misses. Keeping the six required two more. Fitting jointly took seven, with seven comparisons demanding 37 distinctions and each question supplying at most six. Use these as controls for staged versus joint repair. Hold out two-leaf moves, deduplicate by resulting named topology and report overlaps. Distance three protects this particular comparison against one changed answer. It does not imply a good next move.

[Our U35 replay](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/triples/README.md) recovered all 5,040 rooted-triple supports across 84 starts, checked against 79,380 literal tree prices. Sum the frequencies of whole rules joining a and b in different daughters with c outside. The unique lowest common ancestor of a and b counts each displaying tree once. At 64 offers per start, total score gains were 34 for triples, 42 for whole rules and 45 for the refund. Triples used 391,900 priority reads against 97,975 for rules. They bought 193 offers absent from all four other prefixes. Test triples only as a secondary diversity choice where the projection is already paid. Retain the full refund control.

### Centroid order under a work limit

The separate LIV working draft proposes comparing balanced cuts, message size and physical storage. Its four-tip census agrees with [S32](S32-intersections.md#a-four-tip-obstruction-with-the-ancestor-fixed) on all 200 failures in aggregate and on the example with three winners. Treat it as a cross-check of existing results.

[Our ordering test](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/README.md#centroid-order-and-the-separate-liv-draft) keeps the unique centroid and varies which arm joins last. We grouped each first pair by Fitch profile, keeping its best price and every tie. On the six-tip barrier and U35's first synthetic ten-tip input, all three orders gave the same price and count on every partition. At ten tips, even the best tie break among minimum-size intermediate tables lost to another order on **10,017 of 18,711** partitions. On one partition the arm tables had 1, 40 and 69 profiles.

| First two sizes | Intermediate profiles | Total joins | Price | Named winners in partition |
|---|---:|---:|---:|---:|
| 1 × 40 | 22 | 1,558 | 26 | 18 |
| 1 × 69 | 24 | 1,029 | 26 | 18 |
| 40 × 69 | 537 | 3,297 | 26 | 18 |

Largest arm last used 6,475,016 joins overall. Largest input table last used 6,481,804. Perfect order knowledge would use 5,558,034 before selection costs. These measurements omit filtering, setup and reconstruction. Try a paid order selector on disjoint boundaries using only observed table sizes and sampled joins. Compare with the filtered chart, charge samples and storage, refund saved work to blind trials, and reconstruct the winning names and all support before accepting a gain.

## A36 · One hidden word must work for every cut

Start at [d10 ranks 1303, 2229, 47, 564 and 120](A35-B35/d10-priorities.tsv), together 29.98% of the surviving upper. Replay the 70 retained rows and [A35's individual test](A35-proof.md#how-much-can-one-new-word-actually-save) on each signed domain. [LIII's common-witness failures](../../strassen/composition/campaign53_boundaries.md) and [weighting at equality](../../strassen/composition/campaign53_tradeoff.md) motivated the following Larch3 test.

For fully observed sites S with N distinct words including the reference, let c(C) pay the changes on sites C. After splitting changes into unit steps and contracting unchanged edges there are at most s = c(S) − N + 1 extra distinct words. When s = 1, add at most one word x to the observed set. In its Hamming graph, remove edges changing a site in C. There must be a **single** choice, including the option of no insertion, giving at most c(C) + 1 components for every C. Deleting the corresponding tree steps proves necessity. Keep initially tight cuts because x can be isolated on them.

[The pilot and proof](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/words/README.md) give a seven-tip example passing all 65 individual tests. Take reference `0000`, tips `0001 1101 1001 0111 1110 1100 0101` and costs (3,2,1,2). Number sites from one. Cut {3} needs `0110` or `1111`. Cut {3,4} needs `0100` or `1000`. The two cuts start with three and five components. Together they can save at most one with one insertion, and at most two with any number. Hence 2c₃ + c₄ + c(S) ≥ 13. The proposed costs pay 12. All 10,395 named trees satisfy the inequality, with 220 equalities.

On 4,614 old slack-one trials the individual tests rejected three. The common word rejected **18 more**, including twelve requiring initially sufficient cuts. The 18 are nine distinct combinations of sites and costs on already excluded offers.

Three combinations already fail on smaller projections. Three others have new weighted rows. For the other three, even arbitrary affine inequalities valid on the unrestricted six-site projection cannot separate the proposed costs. Each is the exact midpoint of two realizable cost vectors. For example, on sites 167, 306, 336, 375, 489 and 575,

~~~
(1,2,3,2,3,2) = ((1,1,3,1,4,2) + (1,3,3,3,2,2)) / 2.
~~~

[Six reconstructed endpoint trees](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/words/midpoint.txt) use all 297 names and include the reference in their Fitch costs. They need not meet the signed address or global score. **Branch on slack 0, 1 and at least 2** where the extra separation can matter. Compare the literal test, the weighted rows and the incumbent. Keep one charge per tree regardless of witness multiplicity, cap descendants by their parent, and credit only new independently replayed reductions at 628. Test the minority-site signal elsewhere.

At [d2](A35-d2.md#next-targets) propagate actual loss edges with one consistent completion of the ambiguous tip at fixed leaf 11 and zero slack. Price slots 5, 11 and 72 together in box 3 at fee one and slack two. At [d6](A35-d6.md#where-to-go-next) start with measured keys 0 and 5 at zero allowance and full key 60. On the 40 misses at keys 46, 50 and 90, bound two or three site differences on a common resolution. Compare with the sum of separate maxima, charging the other sites once.

## S36 · Which contexts can safely share a state?

For adjacent rules start with the [six-tip separator counterexample](S35-separators.md#where-the-theorem-stops). Every pair of three nested clades occurs three times among 102 optima. The joint count is zero. Retain the single-rule theorem and test a shared separator assignment for both rules. Compare literal treelists, joint support and equality counts.

For each possible exterior record feasibility, feasible choices, minimum-cost choices, minimum bill and named multiplicities. Group children only under equality of the responses the caller needs across **all** relevant exteriors. In LIII's third forest coordinate, feasibility had eight classes, minimum-cost openings 94 and minimum bill 104. Check inclusion between partitions explicitly. At the [54-child junction with six exceptions](S35-positive.md), preserve forbidden pairs, rank and inverse rank, sampling and the full equality count. Keep the existing refusal as a work control.

## B36 · Can a changed quote be skipped?

For a fixed unambiguous grammar with fixed acceptance at 629, let N(A) count enabled named trees. For disjoint rights A, new payment D and proposed purchase Q, compute

~~~
N(A ∪ D ∪ Q) − N(A ∪ D) − N(A ∪ Q) + N(A).
~~~

This counts exactly the newly available trees requiring rights from both D and Q. A Boolean pass tracking use of each bundle can certify zero for the union of a whole menu and thus every subset. Check eligibility, conflicts, ties and competitors before skipping. Fall back on overlap, removals, multiple derivations per name or changing score criteria. With overlap, one duplicate can cancel one new name.

On the [14-tip control](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/mixed/README.md), 2,660 comparisons against literal names agreed, including 1,004 zeros. The eventual winner's gain stayed at 65 while a competitor rose from 3 to 7, creating two ties. Replay [trial 13236](B35-enrichment.md) across siblings and charge all dependency passes against full recomputation. Keep the paired credit test, four distinct rights, outside counts and [two- and three-move work](B35-distance.md) in the baseline.

For repeated menus test [LIII's cache policy](../../strassen/composition/campaign53_online.md) against scanning, always maintaining and an offline schedule. For setup cost B, accumulate observed lower bounds on scan savings after maintenance, clipped to [0,B]. Buy for the next request at B and discard at zero. Compare every prefix, including rebuilds and a final unused purchase. One Strassen trace lost 98,158 visits to scanning. Check the fee assumptions anew when the menu changes.

## T36 · Which observations earn their price?

1. [Payment contrasts](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/payments/README.md) extend [LIII's distinction between reading and storing](../../strassen/composition/campaign53_readiness.md). On 57 history pairs with identical bank, grammar and room, the minimum fixed membership panels need six questions to distinguish the 32 count changes, seven for the 33 room changes and nine for every pair. Two parity bits suffice on each panel. One arbitrary bit can separate the first two targets individually given full payment sets. No minimum panel for either permits it, across 512 and 2,048 panels respectively. Test updates and held groups separately. These codes separate observed contrasts only. Retain full payment records for authorization.
2. Keep the eight [file reversals](T35.md#four-archived-files). On three histories all four files gave identical nine-field summaries across histories, yet one required `687a24` and two required `7ecc0f` for the highest count after refill. Adding one immediate returned count separated the labels in sample, with no resulting cell spanning two founder groups. Hold out entire groups. Compare a constant file, blind, four attempts, a paid immediate quote, a contingent refill and pricing every refill. Include unavailable files, rejected work and no purchase. Keep the separate local donor test with one-rotation tolerance.
3. [Repricing the frozen XLVII first action](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/README.md#evidence) extends [LIII's temporal replay](../../strassen/composition/campaign53_decisions.md#admission-on-later-temporal-cohorts) through T35. Across A27–31 and A33–35 we checked 960 distinct native keys and 320 distinct seeds. A32 lacks native prefixes. On T35, all 40 offers gained two points and 30 matched the native first topology. At rewards 6, 10 and 12, zero reads earned 0, 96 and 256, one read earned −40, 68 and 216, and two reads earned −40, 36 and 176. This prices a fixed first action separately from the live continuation.

For a common reward per point the advantage of knowing the bills over the better constant peaks when twice the reward equals the mean bill. Even perfect information on T35 could earn at most 36.4 before 40 mandatory unit reads. Only A28 allowed a win among the three thresholds. **Freeze reward 9 and destination depth at most 17** for fresh cohorts. It gained 10 over both constants there and lost elsewhere. Retain the three original settings, both constants and the native replay. Separate mandatory, optional and already paid observations.

## Replay and exchange

The [archive](../../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/README.md) contains the six pilot programs, evidence and environment instructions. From the research checkout with its sibling archives, run

~~~bash
bash ../ogi-phylo-results/larch3-strassen-lii-liii.GVnB0owo/verify.sh --panels
~~~

The driver compares seven deterministic Strassen panels byte for byte and runs 18 selected controls. The SHA-256 digest of the local archive manifest is `b7264b89638f3bd42b66936e761754e2c1f376b30b1dbe236e86d015cd06768c`.

The results suggest three tests for the next Strassen review. Check retained bits after restricting to minimum physical question panels, compare the cost of a new probe against the best constant at the reward crossing, and check for alternate ways to supply the same object before transferring the sign of a joint effect. No dependency on Strassen enters the Larch3 build.
