# B32 · When can an unpaid menu retire?

**A menu with no tie today can gain a winning reply after a grant elsewhere.** Seven tips suffice. Six tips already show why a menu with no legal joint purchase can still stop a purchase at another middle. Both bounds are sharp under the conditions below.

On the new d10 chart, buying all 717 selected replies left 6,706 menus with two or more offers. Seven still had a reserved, balanced decision. Buying those seven left 6,700 active menus, 1,907 tied and no further balanced purchase. The [full ledgers](A32-B32/b32-reply-menus.tsv) cover constructed trees at score 629. They imply no new score bound.

The answer depends on the query. A full quote must keep tracking prices even at untied middles. If only ordered balanced purchases are needed, a degree test plus a check for shared rights reduced the number of active menu observations requiring pricing by **86.0%** across the 20 B32 history updates. The reduced calculation kept every one of the 7,856 purchase decisions.

## What changes on a grant

Keep the immutable physical chart for one campaign. Its old permissions form the starting grammar. Paying for a named split enables **all** its physical products. A middle is a named clade. A lower split divides that clade, and an upper split has it as one daughter. An intact offer is a pair observed together in one proposal. It survives only while both names are unpaid. Collect the current lower and upper names from the surviving offers. A crossed lead pairs these names in a different combination with positive contact. Every grant has two consequences to check. It can remove offers by name and can alter physical counts even at distant states.

For physical state $s$ at this middle, let $I_s,O_s$ be the paid inside and outside counts. Lower mass $L_{x,s}$ sums the products of the two daughters' inside counts over placements of split $x$. Upper mass $U_{y,s}$ sums parent outside count times sibling inside count for split $y$. Their contact $\sum_s L_{x,s}U_{y,s}$ counts trees using both rights together. A local purchase of distinct lower names $X$ and distinct upper names $Y$ adds

$$
\sum_s\bigg[(I_s+\sum_{x\in X}L_{x,s})(O_s+\sum_{y\in Y}U_{y,s})-I_sO_s\bigg].
$$

This counts each new tree once by its physical state at the middle. One offer uses one name on each side. The two-offer reply uses two distinct names on each side. It includes both mixed products. Prices from different middles can interact. The [purchase ledger](A32-B32/b32-reply-purchases.tsv) reports both the sum of isolated prices and the actual gain after all rights are granted together.

Follow the [earlier tie rule](../tests/topology_family/b29_reply_prices.hpp). Compare every intact price with every positive crossed price. Take the highest tie, breaking equalities by crossed cell and then intact offer in ascending name order. Each lead admits as a second any other intact offer that avoids both of the lead's names. Exclude the original intact lead from both lists. A trial is **balanced** if both lists are nonempty. Retain all equal winners. Rank tied menus by decreasing lead price and then increasing middle mask. Reserve every enabled name of a menu when none has been reserved earlier. This reservation occurs even for an unbalanced trial. Buy the first joint maximum in each reserved balanced trial.

The initial bank includes every middle with at least two distinct intact offers in the *whole* acquisition. This uses the same bank on both arms of each comparison. The reply study is an offline evaluation. It does not expose future offers to the sampler or change which histories were drawn. Within this bank, one or zero surviving offers imply permanent retirement for tie pricing. Purchases cannot add an intact offer or restore a lost name. This argument would need revisiting if the chart or offer bank grew.

## Two minimal examples

### A new tie on seven tips

The [named-tree enumerator](../tests/topology_family/b32_reply_fixture.py) has one state per clade. The root is ABCDXYZ and the middle is ABCD. Each of three offers pairs a lower split isolating A, B or C with an upper split attaching X, Y or Z in that order. The paid inside and outside counts are both one. The lower and upper masses both start at $(1,2,3)$. The nine [cell prices](A32-B32/b32-reply-obstruction.tsv), read by rows, change as follows.

| Lower split | Before, upper X, Y, Z | After, upper X, Y, Z |
|---|---|---|
| A | 3, 5, 7 | 5, 8, 11 |
| B | 5, 8, 11 | 5, 8, 11 |
| C | 7, 11, 15 | 7, 11, 15 |

Pay for BCD splitting into C and BD. This adds one paid tree, going from eight to nine. The first lower mass becomes two. The paid middle counts and all unpaid names stay fixed. Previously no intact price equaled a crossed price. Now the two tied leads of highest price are B with Y and A with Y. In both cases the best second is C with Z. Both routes add 35 trees. The third legal path adds 19. Discarding untied menus would lose both best routes.

**Why seven is least.** Assume one unambiguous state per clade, named binary trees and positive contact for each intact offer, with no new offers. At a middle of at most three tips, every positive lower mass is one. There is only one possible interior on each daughter of a fixed split. With at most two external tips every positive upper mass is likewise one. The upper sibling and the context remaining above its parent each have only one resolution. A missing cell in the live rectangle then ties an intact cell in its column or row, respectively. All live masses are positive in this one-state setting. Thus on at most six tips, an untied live rectangle must be complete. Deleting names leaves it complete. This lower bound does not assume that prices or paid totals stay fixed.

### A reservation on six tips

The [second enumeration](../tests/topology_family/b32_reply_shape.py) uses ABCDXY. At ABC two diagonal offers tie with crossed prices of four. No crossed lead has a legal continuation. At ABCD, three offers admit a balanced trial at a lead price of three. The split ABCD into ABC and D is an upper name at the first middle and a lower name at the second. ABC reserves it first. Skipping that middle would [incorrectly buy](A32-B32/b32-reply-conflict.tsv) a reply worth eight at ABCD.

After buying ABC into B and AC, the first middle has one surviving offer. It retires. ABCD can now reserve a balanced trial with joint gain eleven. Both steps enumerate all trees before and after each local purchase.

**Why six is least.** A tied middle needs two distinct lower names, hence at least three tips. Two distinct upper names require at least two external tips. Up to five tips, every tied middle must therefore have size three. Two distinct such middles cannot share a named split. This would require one to contain the other or both to be disjoint children of the same split. A blocking reservation first becomes possible on six tips.

## A cheaper question when only purchases matter

The following [second experiment](../tests/topology_family/b32_reply_shape.py) was designed retrospectively. It asks for the ordered **balanced purchases** and their values. It omits some nonpurchasable ties and prices. The full quote comparison below retains those too.

Think of intact offers as edges $E$ of a bipartite graph on their surviving names. First ignore numerical requirements, including positive contact and equality of lead prices. A missing cell $(x,y)$ admits some intact lead for which both branches have legal seconds exactly when

$$
\deg(x)+\deg(y)<|E|.
$$

The row and column of a missing cell are disjoint sets of offers. A legal second for the crossed lead must be outside their union. Conversely, choose any intact lead in the row. An offer in the column differs from the lead on both sides. A third offer outside the union serves as the crossed continuation. Both row and column are nonempty by construction. The [finite check](A32-B32/b32-reply-degree.tsv) compares this test to explicit branch enumeration on every bipartite matrix of orders two, three and four.

A structural witness after more grants would also have been a witness earlier. The requisite offers would all have survived. The missing cell could never have been intact because both its names are still unpaid. The structural test is therefore permanent on a fixed bank. To protect reservations, connect middles sharing any enabled right. Keep **every** middle in a component with at least one structural witness. Every omitted component has no purchase and cannot block a retained component. Future grants can only remove edges from this conflict graph. In particular components can split, and once omitted they stay irrelevant.

[The replay](A32-B32/b32-reply-shape.tsv) carries that reduced inventory through each branch. It starts each new quote with only those previously retained menus, removes purchased offers and rebuilds the graph. Every step checks the resulting candidate set against restarting on all current offers. It recomputes prices from integer vectors and reproduces the complete ordered list of purchases from the full reference, including each named lead, second and price.

### Purchase results

| B32 stage | Live | Repriced for purchases | Full cells | Repriced cells | Purchases |
|---|---:|---:|---:|---:|---:|
| Inherited grammar | 7,342 | 1,219 | 33,849 | 11,130 | 717 |
| After the simultaneous purchases | 6,706 | 514 | 27,105 | 4,122 | 7 |
| After the seven follow-ups | 6,700 | 507 | 27,042 | 4,055 | 0 |
| Four first menus pooled | 3,229 | 348 | 13,868 | 3,103 | 203 |
| Pooled complementary endpoint | 605 | 31 | 2,426 | 250 | 15 |
| Pooled adaptive endpoint | 760 | 40 | 3,086 | 333 | 22 |
| All 20 history updates | 96,793 | 13,576 | 431,749 | 121,973 | 7,856 |

The last row counts repeated observations across branches. The filter examined 57,853 carried offers for continued eligibility and 27,755 cells for degree conditions across these updates. It omitted 71.7% of the current price cells. At the B31 starting point one additional menu survived solely because it could interfere with a candidate. No such additional retention was needed on B32, and on neither real sample did omitting the conflict check alter a purchase. The six-tip example explains why that check remains necessary.

The [purchase-only timings](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/replies/reply-shape-costs.tsv) use the Python verifier with current role vectors already available. Four paired rounds alternate the order of full and filtered recomputation. Both pay for removing bought offers, local pricing and reservation. The filtered variant also pays for the graph and degree test. The median paired CPU ratios were 0.562 at the B32 start, 0.111 after the 717 purchases, 0.103 after the follow-ups and 0.229 at the pooled first menus. These measurements do not include the physical count or rebuilding role vectors. They do not predict the speedup in a native solver.

## Measuring the complete quote

The [native protocol](../tests/topology_family/b32_reply_protocol.txt) compares every live table and all its decisions. This is a different output requirement from purchase-only selection. Every method must agree on each physical mass, price, contact, tie, legal order, winning set, lead ordering and reservation.

### Histories and real grants

[The flow ledger](A32-B32/b32-reply-flow.tsv) identifies each parent. B31 supplies eight comparison transitions, including its endpoint purchases and seven transitions from the earlier study. Its original flow, work, menu, price, transfer, tie and decision records agree on every common transition. B32 adds 33 transitions. These overlap and do not constitute independent sample draws.

* **Eight small updates.** For each adaptive first stream take its first intact double alone, then separately its first eight distinct split rights. Each starts at the inherited B31 grammar.
* **Three purchases.** Start by buying just the highest-ranked reserved balanced reply. Separately buy all 717 such decisions simultaneously, then the seven remaining decisions on that branch. Each uses four distinct unpaid named splits.
* **Twenty history updates.** On each of the four paired histories, first pay for the adaptive stream F alone. Extend it to S by paying for the common 50,000 attempts of its second stream. From S branch to C and Y, each at its acquisition limit. Repeat all four steps with the pooled histories. The pooled F stage is called `base`.
* **Two retirement controls.** Offer the entire pooled C extension again to the pooled C endpoint. No right should be charged twice. In a separate update from that endpoint grant every remaining right.

Actual gains on the single, simultaneous and follow-up purchases were respectively $6.3411\times10^{123}$, $7.9292\times10^{125}$ and $5.0527\times10^{123}$ named trees. The first and last gains exactly equal the quoted sums. Simultaneous purchases added $3.6783\times10^{121}$ trees beyond the sum. Distinct names prevent two baskets from buying the same rule. A tree can still use newly paid rules from several baskets. These gains lie **within** the full [enrichment](B32-enrichment.md). They cannot be added to its total again.

The four complementary extensions left fewer active menus than their paired adaptive extensions. The number of available balanced purchases did not move in a fixed proportion. Each listed endpoint is on its own first adaptive history and each arm starts its final tranche at the same S.

| Pair | Active after S | Active after C | Active after Y | Reserved balanced after C | Reserved balanced after Y |
|---|---:|---:|---:|---:|---:|
| 0 | 6,107 | 4,849 | 4,976 | 387 | 411 |
| 1 | 6,134 | 5,001 | 5,090 | 390 | 392 |
| 2 | 6,184 | 4,924 | 5,055 | 383 | 376 |
| 3 | 6,101 | 4,920 | 5,086 | 388 | 397 |

### What stayed usable

[The status ledger](A32-B32/b32-reply-status.tsv) separates previously retired, newly retired and currently live rows. Zero and one count the intact offers left after the grant. For example, `already_one` counts previously retired rows with one offer left now. Among active rows, `stable` retains the same offer set and `thinned` retains fewer. Ties and prices can still change in either group.

Across the 20 history changes there were 26,907 already retired observations, 6,441 new retirements with no offer left and 16,699 with one. Of 96,793 live observations, 3,308 lost some intact offers. Twenty previously untied menus gained ties, at 15 distinct middles. All twenty kept **exactly the same names**. Six gains at five middles yielded reserved balanced decisions. A further tied but unbalanced menu became balanced. These events independently rule out permanently dropping a menu just because it has no actionable reply now.

Buying the 717 decisions at the start retired 636 menus. Of these, 65 lost every offer and 571 retained one. Another 81 retained at least two but lost some. Each of the 6,706 live tables changed. In the follow-up order of seven purchases, six more menus retired and one more thinned.

Across the 20 history updates, [every retained contact](A32-B32/b32-reply-transfer.tsv) changed its value and price, in 431,749 observations. Among 93,485 observations with the same menu, 12,729 preserved prices up to a common scale. Lead ties changed 30 times and the selected balanced path changed 17 times. In six cases the old reply was **still legal, on the same pair of leads, and strictly worse**. The [witness ledger](A32-B32/b32-reply-witness.tsv) gives the exact named rights and losses. It also lists first ties on previously untied menus and newly balanced trials on previously unbalanced tied menus. These are counts of transitions, including repeated middles across branches.

For example, the adaptive extension Y0 kept all five offers and the intact lead `(949184,949185)`. The old second `(864422,864423)` now gains $1.4046\times10^{122}$ trees together with that lead. Switching to `(319016,319017)` gains $1.4084\times10^{122}$. Staying with the old choice loses $3.8015\times10^{119}$ trees, about 0.27% of the new maximum. Rights here are one-based row numbers of the current chart's claims, excluding the header.

The repeated C grant added no rights and changed none of the 605 live menus. Granting the rest of the union from C retired all 605. Every menu then had zero unpaid offers.

When paid inside and outside counts stay fixed at every physical middle state, no currently intact offer can be removed. Each such pair has strictly positive contact. On some common state both its lower term and upper term are positive. Buying either right would strictly increase at least one of the paid counts. Unpaid masses can still change through other grants. This explains why the [B31 identity guard](B31-replies.md#what-can-be-retained) also checks the inputs of the unpaid products.

Outside the repeat and final retirement controls, paid totals alone would have reused 451 stale tables among 39,591 identical paid bases. All 235 cases with fixed paid totals on the 20 history changes were stale. These particular stale rows kept their ties. The seven-tip example shows why that is unsafe to assume.

### Live work and timing

The [engine](../tests/topology_family/b32_reply_engine.hpp) runs all six methods with the same current counts. The two original B31 controls process the entire bank. **All-Proof** certifies proportional prices for action reuse where possible. **All-Guard** first tests for identity and can share an old immutable table. Both include already retired menus. The other four methods first inspect the parent's active menus, stopping at the second surviving offer. They retain the original identifiers and quote only these live menus. They charge this filter separately. Physical quoting still reconstructs the precise offers from the complete local list.

* **Direct** rebuilds the physical price table and every decision.
* **Proof** and **Guard** use their B31 checks on the live rows only.
* **Screen** computes every current price. An intact rectangle cannot have a crossed lead. For at most eight offers and at most 64 original cells, a direct equality scan can also rule out any tie before sorting. On all other cases it calls the complete decision procedure. A negative result skips work only for this quote. Screen supplies the book used by subsequent grants.

[The work ledger](A32-B32/b32-reply-methods.tsv) distinguishes contacts evaluated from those shared by Guard. The [six timing rotations](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/replies/reply-observations.tsv) place every method at every position once per update. They use thread CPU time. The compact reports separate filtering, live pricing and local decisions, global reservation, remaining overhead and disposal. For the original controls, `other_ns` includes the entire query before disposal. The full comparisons exclude writing, reference checks, graph construction, activation and the shared count pass.

For each update take the median ratio across paired rounds, then the median across updates. A live ratio excludes filtering, global reservations and disposal. The total ratios include all of them. The 20 history updates are the four pairs and the four pooled steps. A round win means strictly less CPU time.

| Method on the 20 history updates | Live ratio to Proof | Total ratio to All-Guard | Total ratio to Direct | Total wins over All-Guard |
|---|---:|---:|---:|---:|
| Direct | 0.836 | 0.856 | 1.000 | 114 / 120 |
| Proof | 1.000 | 0.975 | 1.131 | 101 / 120 |
| Guard | 1.010 | 0.981 | 1.144 | 85 / 120 |
| Screen | 0.753 | 0.780 | 0.914 | 119 / 120 |

**Removing retired rows erased the apparent bulk advantage of Guard.** Neither version held a single live table on these 20 changes. All-Guard reused 26,907 already retired rows. On the compact book Guard beat Proof in only 35 of 120 live price comparisons. Screen skipped decision sorting on 11,915 complete rectangles and 51,447 negative scans. It beat compact Direct in 116 of 120 complete comparisons.

The eight small updates were different. Guard kept 26,582 live tables and its median live ratio to Proof was 0.626. In aggregate over the 31 small, purchase and history changes, [summing the median total times](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/replies/reply-costs.tsv) gives 2.453 CPU seconds for All-Guard, 2.659 for Screen and 2.908 for compact Direct. Activation and the selected physical count cost 295.04 seconds. The host clock slowed markedly during some passes. The paired comparisons and work counts are more informative than these absolute totals.

For the next native test, use the degree and conflict filter only when the caller requests balanced purchases. For full quotes test a switch between Guard on small changes and Screen on bulk ones, including the cost of deciding which to use.

## Checks and replay

The [new chart](A32-B32/b32-reply-build.tsv) has 415,859 physical states and 32,812,180 products. The native [driver](../tests/topology_family/b32_reply.cpp) recomputes the entire chart and an independent difference scan on every transition. It compares all inside and outside integers, changed-state masks and totals. Following B31, it carries the scan for at most eight activated products and a full count otherwise. Both methods always run as [controls](A32-B32/b32-reply-work.tsv). The union matches the native chart state by state. The [grant checker](../tests/topology_family/b32_reply_inputs.py) reconstructs all rights from proposal order, checks the shared prefixes and compares all 20 B32 history endpoints with the acquisition. It also reproduces the initial ordered purchases from the archived tie experiment.

A separate [physical reconstruction](../tests/topology_family/b32_reply_physical.py) indexed the offers by the opposite daughter after the 717 purchases. It evaluated the 31,816,799 enabled products in Python and recovered the [exact total](A32-B32/b32-reply-physical.tsv), the paid bases of all 6,706 remaining active menus and every unpaid role vector. There were 26,825 distinct named rights in 26,826 role occurrences and 26,847 physical placements. On every transition a separate [local calculation](../tests/topology_family/b32_reply_quote.py) expands the deposited vectors by the displayed product formula. It reconstructs the tie inventory, prices each continuation and verifies the global reservations.

The [read-only verifier](../tests/topology_family/b32_reply_verify.py) uses the deposited vectors. It checks the [source and detailed output hashes](A32-B32/b32-reply-sources.tsv), the physical receipt, the trial schedules and every deterministic table. It rejects a damaged winning price, inverted reservation, overstated reuse and omitted payment in memory. The [driver](../tests/topology_family/b32_reply.sh) uses Bash, C++20 with GMP and Python 3.11 or later with its standard library. The old B30 and B31 archives and a complete sibling B32 `enrichment` are required for new acquisition. Use a new or empty output directory.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A32-B32.KvjqtxmH
tests/topology_family/b32_reply.sh --check "$run/replies" "$root"
tests/topology_family/b32_reply.sh "$run/replies-replay" "$root"
~~~

The original acquisition ran in stages. The read-only check compares all 15 publication tables byte for byte. Clock reports in the archive depend on the machine.
