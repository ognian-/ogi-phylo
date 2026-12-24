# B33 · Which unpaid prices does a purchase need?

**The native purchase filter kept 2,438 of 11,570 menus on the fresh d10 chart.** It returned all 1,604 ordered purchases, with their exact values. After paying for them it priced 886 of 10,279 active menus and returned another 31 purchases. Paying for those left 10,251 active menus. Of these 3,188 still had ties, but none had a reserved decision with a legal continuation on both leads.

The [bank of offers](A33-B33/b33-reply-build.tsv) is fixed across all branches, including the small updates. It contains every middle with at least two distinct intact offers from the entire B33 acquisition. We price these offers against the B32 grammar and its extensions inside the new chart. This offline experiment gave the [sampler](B33-enrichment.md) no access to future proposals. All counts concern the constructed score-629 family.

## Two different requests

A middle is a named clade and can have several physical states. Each of the 11,570 live middles in this sample has one state. This limits what the timings say about multi-state inputs. An unpaid intact offer consists of a lower split at this middle and an upper split attaching it. We follow the [B32 price and reservation rules](B32-replies.md). For each unpaid cell, subtract the paid count from the count with its two names enabled. A lead tie pairs an intact offer and a missing cell with positive contact at the same price. Choose a highest-priced tie, breaking ties by ascending crossed cell and then intact offer. A purchase needs an intact continuation for **each** lead. A continuation differs from the lead on both names and cannot reuse the initial intact offer.

Rank tied menus by decreasing lead price and then increasing middle mask. A menu reserves all its enabled names unless an earlier reservation blocks it. This happens even when a continuation is missing. In each reserved balanced menu buy the first maximum over both leads and all their legal continuations. Each purchase grants four distinct names. A full quote retains every price, all ties and every legal continuation of the selected pair. The filtered request promises the ordered purchases and values alone.

### Before pricing a purchase

For an intact-offer graph with edges $E$, a missing cell $(x,y)$ between enabled names is a candidate exactly when

$$
\deg x+\deg y<|E|.
$$

The row and column share no edge. A continuation for the crossed lead must be outside their union. Conversely, use any intact offer in the row as first lead. A column offer continues that lead and an offer outside the union continues the crossed lead. This argument tests structural possibility only. Actual contact, ties, legal seconds and rankings still require exact prices.

The [native filter](../tests/topology_family/b33_reply_engine.hpp) connects menus sharing **any** enabled name, including a lower role at one middle serving as an upper role elsewhere. Keep a whole connected component if any menu passes the degree test. Components do not affect one another's reservations. Each omitted component therefore has no purchase and cannot block a surviving one. At each update rebuild the components, checking only names that occurred at multiple middles in the initial bank. There were five such names here.

With this fixed bank, grants only remove names. Any missing cell whose row and column survive was already missing before the grant. A witness for the two legal seconds is also an earlier witness. The shared-name graph can only lose edges. Thus an omitted component can never acquire a candidate or block a surviving one. We can safely filter the parent's retained menus on each update. This argument would need revision for a growing offer bank.

The [controls](A33-B33/b33-reply-controls.tsv) feed the actual native filter and pricer the two [minimal B32 examples](B32-replies.md#two-minimal-examples), checked separately by enumerating the named trees. On [six tips](A33-B33/b33-reply-conflict.tsv) pruning solely by local degree would buy a blocked reply worth eight. After a grant retires the blocking menu the purchase is legal and worth eleven. On [seven tips](A33-B33/b33-reply-obstruction.tsv) unchanged paid middle counts conceal a new tie with a best gain of 35. Guard has to check unpaid inputs too. Native and Python degree checks against literal continuations agree on [all 66,064 matrices](A33-B33/b33-reply-degree.tsv) of orders two through four.

### The two switches for full quotes

We [fixed the protocol](../tests/topology_family/b33_reply_protocol.txt) on B32 evidence before seeing the B33 price results. Every method uses the same bank and drops menus with fewer than two surviving offers. No method drops a full quote simply because the previous balance or tie count was zero.

* **Guard** first checks every paid middle coordinate. If they agree it also checks ownership and both inputs of every enabled unpaid role term. A complete match reuses the table and decision. Otherwise it recomputes current prices and can reuse a decision when the intact offers match and all contacts and prices scale by the same positive factor.
* **Screen** prices directly. A complete rectangle excludes a crossing. For at most eight intact offers and an original rectangle of at most 64 cells, it tests equality with the intact prices before constructing a full decision. Positive cases and larger nonrectangular cases use the usual chooser.
* **Size** uses Guard through four newly enabled physical products and Screen above four.
* **Probe** uses Screen above 64 products. Otherwise sample $k=\min(64,n)$ of the parent's $n$ rows at zero-based indices $\lfloor jn/k\rfloor$ for $0\leq j<k$. Use Guard if at least a quarter retain all their paid inside and outside counts. A cold start or empty parent uses Screen. This predicts verification cost. Passing the sample never authorizes reuse of an individual row.

The [purchase comparison](A33-B33/b33-reply-methods.tsv) has four methods too. **Static** keeps the initially filtered set and screens each surviving row. **Restart** rebuilds the purchase filter from the original bank. **Carry** refilters only the parent's retained set and reuses a degree result when the intact offers are unchanged. Both use Screen. **Buy-Probe** applies the same sample rule to the parent's reduced book, then carries the filter and uses the selected pricer. The implementation records each [route decision](A33-B33/b33-reply-routes.tsv) after the count and before pricing. Probe and Buy-Probe supply the two books for the next update. Actual purchases come exclusively from Buy-Probe.

## Grants and outcomes

There are [55 updates](A33-B33/b33-reply-flow.tsv) and a cold start. A small update grants the first intact double alone, or the first 1, 4, 8 or 32 distinct rights of each first stream, all separately. Each history starts with a first draw I, then adds a common prefix S of 50,000 attempts from the second draw. From there each of four arms C, Y, R and F extends separately to its full endpoint. The same six transitions run on the four pooled histories. Reoffering pooled C is a no-op. A final branch from pooled C grants the rest of the bank. We keep both controls separate from ordinary updates.

The [payment branches](A33-B33/b33-reply-purchases.tsv) buy the first decision alone, or all the initial decisions together followed by one complete new round. The first 1,604 decisions enable 6,416 distinct named rights and 6,421 physical products. The next 31 enable 124 more rights. Buying both rounds grows the starting family by 0.08746%. The two actual gains exceed the sums of local quotations by 0.01147% and 0.00058% respectively. The one-decision control matches its quote exactly.

| After payment | Live menus | With degree witness | Priced for purchases | Full ties by middle | Returned purchases |
|---|---:|---:|---:|---:|---:|
| None | 11,570 | 2,437 | 2,438 | 4,652 | 1,604 |
| First decision alone | 11,569 | 2,436 | 2,437 | 4,651 | 1,603 |
| All first decisions | 10,279 | 885 | 886 | 3,218 | 31 |
| Both rounds | 10,251 | 854 | 855 | 3,188 | 0 |

The [full menu totals](A33-B33/b33-reply-menus.tsv) and [filter inventory](A33-B33/b33-reply-shape.tsv) count decisions available at each stage. The first-decision control and the two-round branch both start from the same grammar. They are separate purchases.

## What the choices cost

The [native study](../tests/topology_family/b33_reply_study.hpp) rotates eight methods over eight rounds per stage, once per position. Each observation uses thread CPU time for the switch, filter, live prices, reservation and extraction, remaining query overhead and disposal. Verification is separate and runs before disposal, so it can affect cache behavior. We keep the original acquisition outside these measurements. Chart setup, activation and the selected physical count are charged separately. The [cost ledger](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/replies/reply-costs.tsv) reports medians of total times. For [paired ratios](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/replies/reply-ratios.tsv), take the median ratio across the eight rounds of each stage, then the median across stages. Lower ratios are better. The win columns below count paired stage ratios below one. The separate overview uses the lower of two stage medians when scoring the switch. The host clock slowed markedly during some updates. We give more weight to work counts and paired results than to absolute times.

### The same update size can favor different choices

The [small updates](A33-B33/b33-reply-summary.tsv) split into two groups using the **pre-price** Probe choice. In the eight selecting Guard, 58 or 59 of 64 sampled rows were unchanged. In the remaining twelve only zero or three were unchanged. In particular A0-8 and A2-8 each enabled eight products. Guard could reuse 10,356 complete tables in A2-8 and none in A0-8. Testing update size alone misses this distinction.

| Small updates | Changes | Guard / Screen | Guard lower | Buy-Probe / Carry | Buy-Probe / Probe |
|---|---:|---:|---:|---:|---:|
| Probe chose Guard | 8 | 0.261 | 8 | 0.251 | 0.344 |
| Probe chose Screen | 12 | 1.008 | 5 | 0.996 | 0.361 |
| Combined | 20 | 0.931 | 13 | 0.975 | 0.356 |

Probe reused 84,066 complete tables against Guard's 85,941 and Size's 75,228. Of 86,237 live observations with unchanged paid bases, 296 had stale tables. Guard checked the unpaid inputs and excluded every one of them. Across all twenty, Probe cost 0.987 times Guard and 0.974 times Screen at the paired median. The strong result is identifying high-reuse cases before pricing. Probe and Size were close overall. The purchase filter reduced 231,393 live observations to 48,760 while preserving all 32,080 ordered decisions. Buy-Probe was cheaper than full Probe on all twenty changes. Static retained the same number of rows as Carry here and avoided its degree and component work.

### History grants changed every surviving price

Across the [30 history changes](A33-B33/b33-reply-summary.tsv), **all 1,246,276 surviving contacts and prices changed**. Guard reused no complete table. It did recognize 23,902 uniform rescalings after pricing. Even in the 297 cases with unchanged paid bases, each quote changed. Both full-quote switches chose Screen every time. Probe cost 0.818 times Guard by paired median and was cheaper on all 30 changes.

The [status ledger](A33-B33/b33-reply-status.tsv) records 43,279 fresh retirements and 10,220 surviving menus that lost one or more offers. Among the survivors, 55 previously untied menus gained ties at 36 distinct middles. In 53 of the 55 the intact offers were unchanged. Sixteen became purchasable. A further menu that was tied but lacked a continuation also became purchasable.

The [transfer audit](A33-B33/b33-reply-transfer.tsv) found 16 instances at five distinct middles where offers and leads were unchanged but keeping the old ordered maximum would lose trees. All 16 were reserved. The largest relative [loss](A33-B33/b33-reply-witness.tsv) was 0.1266% of the new best local gain. In the pooled first draw, the initial lead remained (550347, 550348) and the number of ties remained four. The best ordered continuation moved from (748916, 748917) to (1099788, 1099789).

The purchase filter priced 47,270 of 255,526 active menu observations, **81.5% fewer**, while preserving all 31,052 purchases. It kept only 32,817 of 101,825 tied menus. Eleven retained observations had a shared-name connection but no degree witness. The direct computation reserved every tied menu on these data. The six-tip example is essential to test an actual blocked reservation.

| History method | Menus priced or held | Contact dots | Role terms | Sum of median quote times |
|---|---:|---:|---:|---:|
| Guard | 255,526 | 1,246,276 | 1,104,426 | 5.832 s |
| Probe | 255,526 | 1,246,276 | 1,104,426 | 4.851 s |
| Static | 63,340 | 515,613 | 353,715 | 1.864 s |
| Restart | 47,270 | 454,319 | 290,840 | 1.653 s |
| Carry | 47,270 | 454,319 | 290,840 | 1.561 s |
| Buy-Probe | 47,270 | 454,319 | 290,840 | 1.562 s |

Buy-Probe cost 0.325 times full Probe by paired median and was cheaper on every history change. Carry and Buy-Probe perform the same pricing here. Carry beat restarting from the complete inventory on every history change. Its benefit over Restart was modest compared with the benefit of asking only for purchases.

### Counting still dominates

At startup the common chart setup and projection took 31.606 CPU seconds. Full Probe took 179 ms locally. Buy-Probe took 65 ms plus 14 ms once to build its shared-name index. Across the 30 histories, [activation and counting](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/replies/reply-count-times.tsv) took 387.899 CPU seconds. Including both, [total charges](../../ogi-phylo-results/larch3-A33-B33.E0k2xWC6/replies/reply-overview.tsv) fell from 392.750 seconds for Probe to 389.461 for Buy-Probe, a saving of **0.84%**. The local comparison matters most when the caller already needs the inside and outside counts.

Reoffering the pooled C grants left the count unchanged. Probe could keep all 3,282 tables and Buy-Probe all 361, returning the same 249 decisions. Granting the remaining 409,345 named rights retired the entire bank. The empty result serves only as a control.

### Next test

Move the structural purchase test before the count. Keep the full inside pass for the total. For outside counts, request retained middles and the parent states used by their upper roles. Mark their ancestor closure and evaluate only the contributions needed for those targets. Compare against both count methods, charging the marking work and checking every requested outside coordinate and every decision. Rebase the cache whenever the request set grows. If new intact offers arrive, rebuild affected components from the complete inventory, including previously retired rows.

## Checks and replay

The [native driver](../tests/topology_family/b33_reply.cpp) recomputes all 415,975 states from scratch and by the B29 difference scan at every update. It compares all inside and outside counts, changed-state masks and totals. The [count choice](A33-B33/b33-reply-work.tsv) uses the scan through eight activated physical products and a full count above that, following B31. The union check compares both counts against the entire 33,999,737-product chart state by state. The [history checker](../tests/topology_family/b33_reply_inputs.py) derives all grants from the packets and checks all 30 branch and pool endpoints against the acquisition.

Across the cold start and 55 updates, Python independently repriced 533,870 active observations and matched 66,619 ordered purchases, including repeated decisions on different branches. Each timed answer is checked against an independent full reference, including every retained price, tie, legal second, maximum, reservation, relative order and purchase. Python [expands the local products](../tests/topology_family/b32_reply_quote.py) from archived vectors and [rebuilds the component filter](../tests/topology_family/b33_reply_books.py) by graph traversal, checks both samples and recovers the ordered purchases. It rejects altered route, filter, price, grant and reservation controls. The original acquisition independently priced the initial purchases too.

On the joint branch a [separate Python count](../tests/topology_family/b33_reply_physical.py) indexes claims by the other daughter and evaluates all 32,818,601 enabled products. It reproduces the [total and every remaining quoted input](A33-B33/b33-reply-physical.tsv), covering 41,673 distinct names in 41,678 role occurrences and 41,710 physical placements.

The [driver](../tests/topology_family/b33_reply.sh) uses Bash, gzip, GNU core utilities, C++20 with GMP and Python 3.11 or later with its standard library. The [read-only check](../tests/topology_family/b33_reply_verify.py) uses the deposited vectors and physical recount receipt. It authenticates the [inputs and deterministic outputs](A33-B33/b33-reply-sources.tsv), checks the [protocol digest](A33-B33/b33-reply-lock.sha256), reconciles the trial schedule and timing summaries, and compares all 18 public tables byte for byte. The full command repeats both native and Python physical counts. It needs the B32 archive and the complete sibling B33 enrichment, with a new or empty destination. Times vary by host. The original acquisition ran in stages.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A33-B33.E0k2xWC6
tests/topology_family/b33_reply.sh --check "$run/replies" "$root"
tests/topology_family/b33_reply.sh "$run/replies-replay" "$root"
~~~
