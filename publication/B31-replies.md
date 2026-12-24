# B31 · Choosing how to refresh a grant

**The frozen policy cut local reply time by 26.4% on the 37 new d10 updates.** It kept every price, named tie and reservation. Counting still dominates total cost. The policy used 15.1% fewer integer product additions than full recounts, but its measured combined time trailed a simpler policy based on B30. The timing gap is smaller than the variation in individual count passes.


## What the rule knows

The [protocol](../tests/topology_family/b31_reply_protocol.txt) uses a fixed accepting chart at score 629. Project the older grammar, then grant named splits. Each grant enables all its physical products on that chart. The number of **newly enabled products** is available during activation, before any new counts or prices. A proposed split already in the grammar adds zero to this measure.

Use 15 B30 transitions for development and 37 new B31 transitions for testing. The [flow ledger](A31-B31/b31-reply-flow.tsv) identifies each parent. On B31, take the first intact double and the first 1, 8, 64 and 512 distinct rights of each of four adaptive streams, each from the inherited grammar. This gives 20 small updates. The other 17 are the full union, the common base, each of the four shared 400,000-draw prefixes and their pool on that base, then the complementary and adaptive extensions of all five prefixes. The transitions overlap. The prices do not feed back into acquisition.

The [fit](../tests/topology_family/b31_reply_fit.py) compares a constant method with one split at 2, 8, 32, 128, 512 or 2,048 new products. Require at least three active observations on each side. Minimize the mean CPU ratio to direct evaluation, clipping individual development ratios at two and charging a 0.02 penalty for switching. Counts can switch only from a difference scan to a full pass. Fit each panel separately. Exclude the empty unpaid union from its individual comparison.

[Calibration](A31-B31/b31-reply-calibration.tsv), [candidate costs](A31-B31/b31-reply-fit.tsv) and the [selected rule](A31-B31/b31-reply-policy.tsv) were [locked](A31-B31/b31-reply-commit.tsv) before the B31 run. Its [native driver](../tests/topology_family/b31_reply.cpp) records all six [choices](A31-B31/b31-reply-routes.tsv) before computing the new counts. Only the selected results carry forward to the next requested update. Other methods run as controls. The B30 entries in the routes file are the direct development baseline. Applying the learned rule to those same observations is retrospective.

| Calculation | Frozen B31 rule |
|---|---|
| Physical inside and outside counts | Use the difference scan through eight products and a full pass above eight. |
| Historical replies | Use Guard through 128 products and Direct above 128. |
| Main ambiguous replies | Use Proof. |
| Extra ambiguous replies | Use Vectors. |
| Dense ambiguous replies | Use Guard. |
| Unpaid replies | Use Guard. |

### What can be retained

All four local methods return current integer prices, legal orders, complete per-lead and joint best sets, and a deterministic winner. They always rebuild global ordering and conflict reservations. Direct recomputes every table and decision. Proof is the [B30 statewise scale check](B30-replies.md) with an exact check on the completed price tables if needed. If all relevant values scale by one positive factor within a middle, every local tie and strict order survives. Vectors adds equality tests on current physical vectors to share dot products. The choices still retain their individual names.

[Guard](../tests/topology_family/b31_reply_policy.hpp) first tries to keep an immutable table and its decision. At each physical state of the middle, compare its full paid inside and outside counts. For a paid lower split each contribution is a summand of that inside count. For a paid upper split each contribution is a summand of the outside count. All summands are nonnegative and monotone under grants. If the total stays fixed every old summand stays fixed too. This proves equality of all paid role masses and any remaining bases after withdrawal. A failed test uses Proof.

Unpaid offers need more checks. A newly bought right can drop an offer. Even with the same menu, **unpaid terms are absent from the paid sums**. Guard checks each enabled name and every input of its products before sharing. Grants cannot revive an offer that is already unavailable. This argument requires a fixed chart and monotone grants. A change of chart or deletion of rights requires a new analysis.

### A strict loss on eight leaves

The [small grammar](../tests/topology_family/b31_reply_fixture.py) enumerates unordered binary trees on A through E and X, Y, Z. The tested middle is ABCDE. A grant splitting BCDE into B and CDE raises the paid family from 15 to 18 trees. Paid inside and outside at ABCDE both stay at one. Three unpaid lower masses change from $(5,2,1)$ to $(5,2,4)$ and all upper masses stay at one.

Both lead offers still cost 11. The three legal two-offer gains were 23, 20 and 20. They become 23, 29 and 29. Keeping the old answer [loses six trees](A31-B31/b31-reply-obstruction.tsv) and misses both winners. A [native test](../tests/topology_family/b31_reply_fixture.cpp) gives the same one-state projection to Guard and checks the new prices and both maximizing replies.

## Which menus changed

The [menu ledger](A31-B31/b31-reply-menus.tsv) follows the same 773 historical cases from B29 in both runs. B30 supplied 526 balanced purchases, so changing the historical sample to B30 would also change its size. The B31 starting prices and actions for those 773 cases match the B30 union. The unpaid panel uses each chart's own offers. On B31 it reproduces 4,393 tied crosses, 4,704 lead pairs at 1,880 middles, 448 balanced purchases and 1,461 paths. Both leads share a best reply in 224 cases and joint pricing beats the first direct path in 30.

Keep the B30 main and extra selection rules, up to six and eight choices per side respectively. The [dense panel](../tests/topology_family/b31_reply_menus.hpp) draws 8 to 12 remaining splits per side at each qualifying middle, capped at 24 middles. On B31 it also excludes every split already tested on any B30 ambiguous panel at that same middle. B30 had 24 such menus. B31 has 11, with 260 new split occurrences and 1,488 positive contacts out of 1,536 at the start. By comparison, 2,523 of 2,527 main and 1,112 of 1,146 extra occurrences also appeared in development. The test changes split choices within existing middles. It provides limited evidence about unseen state structures.

Across the 17 bulk changes, all 411,985 positive retained contact observations changed value. The [transfer ledger](A31-B31/b31-reply-transfer.tsv) shows 19 strict losses from keeping an old choice in historical cases and 18 in the main ambiguous panel. A loss requires the same lead pair and a legal old choice below the current best. At the union alone, the historical and main panels lost six and three times respectively. Counts of changes include repeated observations of a middle on different branches.

The [identity test](A31-B31/b31-reply-invalid.tsv) succeeded on all 3,139 paid cases with unchanged state totals. Among 20,704 unpaid cases with the same totals and available names, **487 tables changed**. None of those changed the named action on these histories. The eight-leaf case shows why an action change is still possible.

## Measured effects

### Counting

The [count ledger](A31-B31/b31-reply-work.tsv) records product additions and physical arc visits separately. For the difference scan, products include the inside updates, seeds for outside updates and final outside propagation. The full count uses one inside and two outside product additions per active physical product. Neither measure charges all integer copying, allocation or scanning.

| B31 transitions | Direct products | Routed products | Minimum products in hindsight | Choices matching the smaller count |
|---|---:|---:|---:|---:|
| 20 small | 1,855,452,882 | 1,331,767,936 | 1,315,981,414 | 16 |
| 17 bulk | 1,605,779,973 | 1,605,779,973 | 1,605,779,973 | 17 |
| All 37 | 3,461,232,855 | 2,937,547,909 | 2,921,761,387 | 33 |

All 17 bulk changes used fewer products with a full pass. On the 20 small updates the policy saved 28.2% of product additions. All four misses on that measure were the 64-right prefixes. There a scan used fewer products but took longer on every measured pair. Even one grant can affect very different numbers of states. The first grant of adaptive stream zero changed nine inside and 269,325 outside values. The first grant of stream one changed 172,075 inside and 181,555 outside values.

### Local decisions

The [local work](A31-B31/b31-reply-methods.tsv) counts every enabled cell as an evaluated dot, a copy from an equal current vector or a reference to a retained immutable table. All four methods run in rotated order eight times per transition and panel. [Thread CPU observations](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/replies/reply-observations.tsv) include menu assembly, weight calculation, sharing and certificate checks, selection, global reservation and result disposal. They assume the chart, prior answers and new counts are available. They exclude one-time setup, audits and output.

For each panel take the ratio of routed to direct time within a round, then the median among rounds and finally the median among transitions. A direct route paired with itself has ratio one. The empty unpaid union is excluded from that panel's comparisons. The all-panel cost still charges for processing its retirements.

| B31 panel | Median ratio, small | Median ratio, bulk | Faster round pairs, all |
|---|---:|---:|---:|
| Historical | 0.962 | 1.000 | 115 / 296 |
| Main ambiguous | 0.471 | 0.593 | 296 / 296 |
| Extra ambiguous | 0.291 | 0.411 | 296 / 296 |
| Dense ambiguous | 0.403 | 0.541 | 296 / 296 |
| Unpaid | 0.950 | 0.905 | 259 / 288 |

The ambiguous choices beat Direct in all 888 round pairs. Proof by itself also won all 888. On the disjoint dense menus the respective Guard to Proof ratios were 0.998 and 0.999. The extra identity test there contributed little.

The unpaid bulk improvement needs care. Among the 16 nonempty updates Guard held **no live table**. All 104 live tables with unchanged paid totals were stale. Guard reused 61,028 already vacant menus across these transitions. Its median ratio to Proof was 0.833. A useful next test is to remove retired menus from both methods before timing live quotes.

### Does the complete rule pay?

The [charges](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/replies/reply-charges.tsv) add the medians for the five panels to the measured count pass and one activation. Each count method ran once per transition with the order alternating. The combined figures sum those components. They exclude the work of running comparison methods. The B30-style comparator uses the difference scan only on a first double, Proof on ambiguous panels and on first doubles, and Direct elsewhere. That extends the old approach to the new panels and prefixes. Its choices on those cases are a comparison designed here.

| B31 CPU seconds | Always Direct | B30-style comparator | Frozen rule | Fastest per query in hindsight |
|---|---:|---:|---:|---:|
| Local replies | 5.199 | 4.182 | 3.828 | 3.808 |
| Counting | 314.20 | 295.10 | 302.11 | 279.88 |
| Combined with activation | 321.40 | 301.29 | 307.95 | 285.70 |

Local routing cost less than Direct on every transition and less in aggregate than the comparator. The [cost summary](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/replies/reply-costs.tsv) gives a median ratio of 0.751 across the 37 panel sums. Most of the gain comes from using the right method for each panel. In hindsight, keeping one method fixed per panel for the whole test cost 3.870 seconds.

Use caution interpreting the count times. At A0-8 the [difference scan](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/replies/B31/time.tsv) took 29.38 CPU seconds and the full pass 7.15. That single difference exceeds the entire combined gap to the comparator. At A2-64 both methods took over 42 seconds and at C-all they took 36 to 54 seconds. All charges are included. Shared-host slowdowns and one observation per count limit conclusions about timing. The gate is useful for reducing product work. A follow-up should compare a cheap estimate of affected states against activated product count on new histories, charging that estimate and repeating count pairs on a stable host.

## Independent checks and replay

Both count methods agree on every inside and outside entry, changed-state mask and total on each transition. The [final chart](A31-B31/b31-reply-build.tsv) has 415,722 states and 31,813,929 products. The final union agrees with the native chart and all 16 shared B31 base, prefix and extension endpoints agree with the separate acquisition. The native direct reference expands each joint purchase and rechecks every tied winner. Each measured answer must match the complete reference, including all numeric tables and reservations.

During acquisition a separate [Python calculation](../tests/topology_family/b31_reply_endpoints.py) reads the full physical charts, recomputes inside and outside counts and reconstructs every union vector on the three ambiguous panels. It enumerates the corresponding legal continuations and checks their [exact ties and prices](A31-B31/b31-reply-support.tsv). The [read-only check](../tests/topology_family/b31_reply_verify.py) uses these deposited vectors, authenticates the [source and detailed output files](A31-B31/b31-reply-sources.tsv), reconstructs stream rights and unpaid inventories, tests the paid historical controls and native purchases, and checks the policy commitments, work totals and trial schedules. In-memory negative tests include a changed route, an inflated reuse count, a damaged unpaid choice and a false dense winner.

From the research checkout use Bash, C++20 with GMP and Python 3.11 or later with its standard library. The [driver](../tests/topology_family/b31_reply.sh) needs the saved B29 and B30 inputs and a completed B31 `enrichment` beside the output. Use a new or empty directory for native replay.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A31-B31.hrSfmI5A
tests/topology_family/b31_reply.sh --check "$run/replies" "$root"
tests/topology_family/b31_reply.sh "$run/replies-replay" "$root"
~~~

The original acquisition ran in stages, followed by the assembled read-only check and native eight-leaf projection test. The replay rederives the policy from the original frozen B30 calibration. Fresh measurements cannot change the gate. The original acquisition also checked those calibration rows against the actual B30 trial clocks. The two paths compare all 15 publication tables byte for byte. Clock reports in the archive are machine-dependent.
