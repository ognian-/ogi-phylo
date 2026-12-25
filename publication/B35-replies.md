# B35 · Repeated payments and changing offers

[B34](B34-replies.md) left an unpaid quote at market 4640. Paying it ended the B34 sequence. The new B35 chart also needed **four rounds**. Its orders had 6,714, 441, 19 and one purchase. Every middle purchased again had been paid in the immediately preceding round. A 14-tip example below shows why that pattern cannot justify ignoring other middles.

All counts are exact within the two supplied score-629 d10 grammars. An empty quote means no remaining purchase passes the [reserved balanced rule](B33-replies.md#two-different-requests). Other grants may increase the count. We draw no conclusion about global optimality or about the number of globally optimal trees.

## How payment changes the next decision

The [protocol](../tests/topology_family/b35_reply_protocol.txt) was fixed before opening the new B35 chart. The B34 control starts with the B33 rights, and the B35 test starts with the B34 rights. An intact offer names an unpaid lower and upper split. The rule compares intact offers with crossed combinations having positive contact. It requires a price tie and a legal continuation on both sides, then reserves disjoint names in a fixed order. Each selected pair of moves grants four distinct names. We grant the whole order at once. The next order uses the actual paid grammar and only the intact offers left unpaid.

Every [payment round](A35-B35/b35-reply-purchases.tsv) must activate new products, strictly increase the root count and gain at least the sum of its isolated quotes. The quoted gains count trees made possible by one purchase while all other new permissions are absent. A tree in that gain needs at least one of the purchased names. Because different purchases use disjoint names, their isolated gains are disjoint. Joint payment can add more trees using multiple purchases. A single purchase must give exactly its quote. Every payment consumes four new names, so the procedure terminates on a finite bank.

### Closing the B34 control

The complete orders had 1,572, 36, one and one purchases. The [trace](A35-B35/b35-reply-trace.tsv) shows that the same middle at market 4640 received four different payments. Its fourth payment used names 969257, 969258, 986883 and 986884. The gain matched [B34's last quote](A34-B34/b34-reply-extra.tsv), about $5.00560 \times 10^{122}$ trees.

After rounds two, three and four there were still 10,377 live menus and 3,082 menus with ties. Exactly 181,972 outside coordinates were marked each time. The number of [legal continuation paths](A35-B35/b35-reply-menus.tsv) nevertheless fell from nine to five to zero. A repeated aggregate count cannot establish that the answer is unchanged.

The [third payment](A35-B35/b35-reply-invalidation.tsv) gives a stronger counterexample. Every bit of the middle, upper-parent and ancestor masks matched the preceding round. Yet 2,793 marked outside values changed, and the sole reserved purchase switched to four different names. The fourth payment preserved the same ancestor mask once again. An answer cache must account for the paid permissions as well as the offer list.

### The fresh B35 sequence

| Round | Purchases | New rights | Active products added | Gain in trees | Above isolated quotes |
|---|---:|---:|---:|---:|---:|
| 1 | 6,714 | 26,856 | 26,871 | $6.731550 \times 10^{126}$ | 0.043504% |
| 2 | 441 | 1,764 | 1,764 | $3.402257 \times 10^{125}$ | 0.001197% |
| 3 | 19 | 76 | 76 | $1.289444 \times 10^{124}$ | 0 |
| 4 | 1 | 4 | 4 | $1.049919 \times 10^{123}$ | 0 |

Of the 6,714 [distinct middles](A35-B35/b35-reply-lifetime.tsv) purchased, 6,273 were paid once, 422 twice, 18 three times and one four times. Market 25693 lasted through the final round. The 28,700 permissions raised the count from about $2.38214985 \times 10^{129}$ to $2.38923557 \times 10^{129}$, a **0.297451%** increase. That is 2.3952% of the gain from activating the entire [B35 inventory](B35-enrichment.md). The latter uses a different budget.

The [terminal check](A35-B35/b35-reply-stopping.tsv) still found 23,497 live menus and 7,381 with ties. None had two legal sides. The highest single intact offer among these menus still had gain $1.86918 \times 10^{124}$ at market 25931. It was outside the rule and remained unpaid.

### Can we reprice only the last winners?

The [retrospective comparison](A35-B35/b35-reply-revisit.tsv) takes only previously purchased middles that still pass the current structural screen. A second version includes their complete components under shared unpaid names. Both run the same reservation rule on the resulting subset. Completing a component prevents a missed competitor there. It cannot detect a new opportunity in a different component.

On the four B35 payment updates the smaller calculation recovered all orders by pricing 594, 27, one and zero menus. Together that is **622 of 12,725** screened rows. It also passed the ten first-stream prefix controls. On the four full first draws the same shortcut missed 2, 3, 2 and 3 purchases respectively. Including the shared-name components missed exactly the same purchases.

The [14-tip control](../tests/topology_family/b35_reply_fixture.py) is an abstract binary clade grammar with a single state per clade. Two menus A and B have disjoint permission names. An unpaid lower split of B places A as a child. Both menus have paid inside and outside counts of one. Initially all six role masses in A are one. B has lower masses $(1,3,2)$ and upper masses $(1,4,6)$, paired in that order. Its nine single-move prices are distinct.

Only A can be purchased first. It adds eight trees and raises A's inside count to three. B's first lower mass is now three too. B gains a balanced tie without sharing a purchased name with A. The resulting order adds 65 more trees. [Exhaustive enumeration](A35-B35/b35-reply-fixture.tsv) checks every single and joint quote over all 136 binary trees in the full inventory. The paid counts are 2, 10 and 75. Repricing only the previous winners or only their name-sharing components would stop at 10.

### A continuation through the sibling

The [acquisition](B35-enrichment.md) identified one starting tie where exchanging the upper name changes the availability of an offer at the sibling. B35 trial 13236 has a continuation on only one side within the original middle. The registered rule therefore declines this purchase. In a separate [retrospective recount](A35-B35/b35-reply-remote.tsv) we permitted a continuation using the other child of upper split 608054. Both leading moves have gain $1.79508039 \times 10^{120}$.

| First move | Available continuation | Where | Total gain from the four names |
|---|---|---|---:|
| 608053, 608054 | 404286, 404287 | Same middle | $3.18914365 \times 10^{120}$ |
| 608053, 404287 | 926140, 608054 | Sibling | $4.67234306 \times 10^{121}$ |

We [recounted the root](../tests/topology_family/b35_reply_trace.hpp) with exactly these four additional permissions in each case. The first total matched the local price calculation. The second was **14.65 times larger**, or 32.23 times the incremental gain after subtracting the equal first gains. This compares two complete purchases. It does not isolate an interaction premium or establish their place in a global reservation order.

### One middle coordinate can need two upper contributions

The B35 offer middles each have a single state. Ten upper roles nevertheless have two [physical placements](A35-B35/b35-reply-placements.tsv). Both terms were positive in every case at the starting and terminal grammars. Keeping only the first placement in the role index (the larger product number) gave exactly one seventh of the mass for name 384253, one third for six other names and one fifth for the remaining three. The [placement audit](../tests/topology_family/b35_reply_trace.py) removes each term in turn, checking changes only where the corresponding offer is still live. At the start, dropping one term changed the set of ties in 10 of 20 tests. At the terminal grammar eight of the roles were live and four of 16 such tests changed ties.

## Changing offers at fixed permissions

A fixed grammar determines all inside and outside counts. The offer list determines which coordinates the [purchase screen](B34-replies.md#what-to-mark) needs. Three banks expose offers from the first stream alone (0), all first streams (1), or every stream (2). We give each method the same two sequences, 011202 and 211020. Each bank is requested twice, with one consecutive repetition in each sequence. We test both sequences at the starting grammar and after the first complete payment on both charts. B35 adds the first one-credit draw.

The [native implementation](../tests/topology_family/b35_reply_windows.hpp) holds the permission generation fixed through each sequence. It checks the generation and bank identity before returning a repeated answer. A different bank triggers a fresh eligibility and reservation calculation from that bank's complete inventory. Each method computes the full inside counts once.

| Outside snapshot | Work when the bank changes |
|---|---|
| Dense | Keep every outside count. Use the same stored vector. |
| Envelope | Keep the ancestor closure of every possible target over all physical products. |
| Minimal | Close the current requests under active parents, retain only the intersection with the previous mask and fill the newly required entries. |
| Growing | Check each requested coordinate for validity. If any is missing, close the requests and add those coordinates to the previous mask. |

The union of two ancestor-closed masks is closed. When extending either dynamic snapshot, clear each missing entry and process all active incoming products in top-down order, including those from parents already retained. The inside counts stay fixed. Thus each needed parent has its full outside value by induction. No product can change a previously valid entry while permissions remain fixed. If the screen has no targets, the implementation skips ancestor marking.

The [sequence bills](A35-B35/b35-reply-schedule.tsv) start with a loaded physical chart and include installing the permissions, the first count, establishing the envelope where used, checking the cache, filtering and preparing each changed offer list, marking and filling missing coordinates, pricing and reservation. Dense and Envelope both use immutable vectors without copying. A consecutive repeat needs only the identity check and returns the cached order. Changed queries compare all four actual price calculations to the unfiltered oracle. We count each physical product visit, integer product addition and validity probe separately.

Across the six B35 sequences the calculations had the following costs. The two orders at a fixed grammar use the same measured initial count charge. Each sequence is charged as a separate task, including one envelope setup where applicable. The [CPU ratios](../../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/replies/reply-windows.tsv) are paired medians against Dense.

| Method | Integer products | Physical visits including marking | CPU seconds | CPU ratio |
|---|---:|---:|---:|---:|
| Dense | 634,998,504 | 446,230,044 | 119.114 | 1.000 |
| Envelope | 338,393,236 | 449,087,718 | 62.353 | 0.444 |
| Minimal | 446,676,632 | 830,260,942 | 56.136 | 0.496 |
| Growing | **329,171,400** | 560,934,718 | 46.440 | **0.389** |

Growing also made 8,900,137 validity probes. It had the lowest total CPU charge in five of six sequences, taking a paired median of 0.956 of Envelope's time. On the four B34 controls it took 0.326 of Dense's time and 0.976 of Envelope's. Dense was expensive to initialize, even though its already available snapshot required no count repair. The smallest [offer bank](A35-B35/b35-reply-banks.tsv) had no purchase in any B35 sequence. The first wave at the starting grammar had 1,315, and the complete bank had 6,714. Carrying only the first wave's eligible rows into the final bank would miss 5,160 purchases.

### Why the order can change visits but cannot change Growing's arithmetic

Let $M_i$ be the exact ancestor mask at query $i$. For a set $S$, write $e(S)$ for the number of active parent-to-child contributions into $S$, counting each daughter separately. Minimal computes $e(M_i\setminus M_{i-1})$ outside products per query, starting from the empty mask. Growing computes **exactly** $e(\bigcup_i M_i)$ across the entire sequence. Each child receives all of its incoming products on its first insertion and never again. The order can still affect how often Growing has to close targets or visit active parents. The replay checks the union formula directly against the physical incidence counts.

On the initial B35 grammar, Growing used 54,984,805 products in either order. Beginning with the narrow bank took 112,265,663 physical visits. Beginning with the widest took 74,768,523. In this example the first complete mask already covered every subsequent request.

Even when offers are added in order, the masks need not be nested. A [two-by-two example](../tests/topology_family/b35_reply_windows.py) has one paid inside and one paid outside, both one. Give the two lower roles masses one and one, and the two upper roles masses one and two. Offer all cells except the lower-right one. The upper-right and lower-right cells tie at five. Each has a legal continuation, with a combined gain of eleven. Adding the missing intact cell leaves the same permissions but no crossed cell, so this middle no longer needs a price.

### Counting after permissions change

The [native transition](../tests/topology_family/b35_reply.cpp) recomputes eligibility and marks the new target closure. It uses [B34's restoration formula](B34-replies.md#how-to-restore-an-omitted-value) for at most 256 newly activated physical products and direct demand counting above that threshold. Old prices can be reused only through eight products and only after checking identical offers, middle values and all role inputs. We also evaluate the earlier eight-product count rule, both count methods individually, the dense count and the envelope. Each change includes an independent full native comparison. Snapshots used by the fixed-permission experiments stay separate.

We test ten distinct prefix lengths of the first stream, from 1 to 1,024 rights, plus four complete first draws under the one-, three-, six- and nine-credit policies. Each starts at the same grammar. We compare methods on matched workloads because the prefixes and draws overlap.

The [transition bills](A35-B35/b35-reply-charges.tsv) separate those prefixes and draws from the actual payment sequence. Methods share activation, filtering, target preparation, the local price calculation and reservation. Demand and Envelope use the same measured inside pass. The native driver rotates the count order. The [machine ledger](../../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/replies/reply-cpu.tsv) charges ancestor marking to every dynamic update. Only the cold line includes opening the chart and bank. We exclude verification and receipt writing. Each method supplies one observation per update. The shared machine's clock rate varied substantially, so exact arithmetic and visit counts are more reliable than small timing differences.

| B35 work | Dense products | Selected products | Dense CPU seconds | Selected CPU seconds | Median ratio |
|---|---:|---:|---:|---:|---:|
| Four payment rounds | 423,215,076 | 115,457,151 | 38.938 | 8.776 | 0.195 |
| Ten prefixes | 1,057,196,835 | 319,462,620 | 190.502 | 67.635 | 0.364 |
| Four complete draws | 424,026,789 | 220,421,609 | 46.181 | 18.706 | 0.392 |

The [four rounds including the initial reply](A35-B35/b35-reply-summary.tsv) required 170,441,956 products against 528,934,146 dense. Total [CPU charges](../../ogi-phylo-results/larch3-A35-B35.uaa3dHT0/replies/reply-timings.tsv) were 61.547 and 109.655 seconds. Using restoration after every payment further reduced arithmetic to 123,415,088 products and took 63.372 seconds.

Extending differential restoration from eight to 256 products helped the third payment, which activated 76 products. That update took 1.122 seconds with restoration against 5.148 with direct demand counting. On the five prefixes where the rules differed, restoration reduced arithmetic every time but lowered CPU time only twice. The 16-product prefix alone took 22.832 seconds with restoration versus 4.009 with direct demand. A larger threshold is a useful candidate for later purchases and remains unresolved for general grants.

The first eight permissions left the same requested and marked coordinates as the starting grammar. They also preserved the 6,714 chosen sets of names. **Every one of those 6,714 quoted gains changed.** Checking names and mask identity alone would have accepted all the stale values.

## Next test

Test a sibling continuation rule on fresh offers. Before selecting a lead, identify all legal responses at either child of a shared upper split and reserve every affected name. Measure the isolated gain of each response and the extra gain from granting both moves. Compare the resulting order and total paid count with the existing rule at the same permission budget. Trial 13236 is a control for this comparison.

For repeated queries, retain valid outside values at fixed permissions and measure the cost of obtaining new ones without revisiting every marked parent. After payment, use previously selected middles to choose a work order. A skipped component still needs a certificate that its available names, role inputs and reservation can produce no new purchase. Test that certificate against the 14-tip grammar and the four d10 draws with missed purchases.

## Verification and replay

The [independent physical reader](../tests/topology_family/b35_reply_proof.cpp) indexes by the opposite daughter. It independently counts the initial and every paid grammar, verifies the exact closure of each requested mask, and recomputes the [terminal prices](A35-B35/b35-reply-projection.tsv) from the physical products. For each fixed grammar the [incidence counts](A35-B35/b35-reply-strata.tsv) group states, incoming terms and outgoing visits by membership in the three masks. The [window checker](../tests/topology_family/b35_reply_windows.py) uses these counts to reconstruct validity probes, newly restored entries, product visits and arithmetic for both request orders. The [order checker](../tests/topology_family/b35_reply_check.py) independently reconstructs all full and restricted quotes, legal continuations, payments and name sets from the deposited vectors and acquisitions.

The [answer ledger](A35-B35/b35-reply-answers.tsv) covers five B34 stages with 53,249 live price rows and 1,610 ordered decisions, and 19 B35 stages with 514,222 live price rows and 98,598 ordered decisions. The four complete first-draw counts match the acquisition. Only the header and first four rows of its portfolio count file are used and included in the digest. The sibling, placement and previous-winner tests are retrospective diagnostics, excluded from the registered method costs.

The [driver](../tests/topology_family/b35_reply.sh) requires Bash, gzip, GNU core utilities, C++20 with GMP and Python 3.11 or later with its standard library. It needs the B33 and B34 archives and the complete sibling B35 enrichment. The read-only command verifies the [protocol digest](A35-B35/b35-reply-lock.sha256), [input and output digests](A35-B35/b35-reply-sources.tsv), reruns the independent physical and local proofs, reconciles machine times and compares all 27 public tables byte for byte. The full command repeats native acquisition with a fresh or empty destination. The recorded acquisition ran in stages. Times vary by host.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A35-B35.uaa3dHT0
tests/topology_family/b35_reply.sh --check "$run/replies" "$root"
tests/topology_family/b35_reply.sh "$run/replies-replay" "$root"
~~~
