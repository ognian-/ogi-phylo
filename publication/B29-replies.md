# B29 · Updating exact reply prices after a grammar change

**Refresh every live price. Use the difference scan for a single double and full counts on the measured large batches.** Both count methods and the cache preserved every tested value, complete tie set and ordered choice across 30 updates. Holding the old answers fixed failed even on menus whose available purchases stayed identical.

On the new B29 test a single double took **0.70 versus 3.52 CPU seconds** including activation, counting and fresh local decisions on a ready chart. The ten extensions each changed more than 400,000 outside counts out of 415,409. Their difference scans used more products than a fresh recount in every case.

## What changed

Use B27 to B28 for development and B28 to B29 for the new test. For each transition [load the larger verified chart](../tests/topology_family/b29_reply.cpp), turn off all newly offered named splits and recover the old inventory. A purchase enables **every physical placement** of a named split. This calculation requires a fixed accepting chart with a common state numbering and monotone grants. Rebuild the index and prices on a different chart. The experiments count additional named optimal trees at score 629 within that chart.

The [protocol](../tests/topology_family/b29_reply_protocol.txt) specifies fifteen branches per chart. From the inherited grammar try the first intact double of the first adaptive base stream, its first 128 and 2,048 distinct rights, the pooled adaptive base and the full union. From that base try each of four paired extensions separately and each arm pooled. In B28 the extensions use P and R. In B29 the base is four new adaptive histories and the matched extensions use proportional P and adaptive Y. The [branch counts](A29-B29/b29-reply-flow.tsv) agree with the separate acquisition ledger on all eleven shared B29 base and extension endpoints. These branches overlap. Adding their gains would count trees repeatedly.

The original B29 menu had 8,512 tied crossings, forming 9,394 pairs with intact leads at 3,330 middles. The replay recovered all 1,087 balanced purchases and 3,670 legal paths. In 474 cases both leads had a common best second. Joint pricing improved on the first direct path in 103 cases. The corresponding B28 check recovered all 773 purchases and 2,702 paths.

## What goes wrong with stale choices

The full-union test keeps every offered name fixed in the two withholding panels. Every positive contact price changed in all four comparisons. None of the 374 zero contacts in either ambiguous panel gained support. The last four columns each count a middle once even when several tests there change.

| Transition and panel | Positive contacts | Lead tie set changed | Joint winning set changed | Ordered choice changed | Strict loss |
|---|---:|---:|---:|---:|---:|
| B27 to B28 historical | 37,841 | 11 | 21 | 13 | 9 |
| B27 to B28 ambiguous | 6,100 | 12 | 19 | 19 | 8 |
| B28 to B29 historical | 7,858 | 2 | 2 | 1 | 1 |
| B28 to B29 ambiguous | 6,100 | 10 | 19 | 19 | 8 |

A strict loss requires the same lead pair and a legal old winner whose updated value falls below the new maximum. Replacing a lead can also change the winning set. In a [B29 historical example](A29-B29/b29-reply-examples.tsv), both leads originally won with second (685105, 685106). The first ordered choice survived while the other lead lost its tie. Another old winner (161840, 161841) lost strictly to (730559, 730560). Historical names use the previous claim IDs, ambiguous names are local to the middle, and a winning path gives the lead side followed by the two reply IDs.

The [decision ledger](A29-B29/b29-reply-decisions.tsv) separates changes of the offered menu from changes of price on identical menus. The B29 double changed 15,809 of 57,446 retained prices. Exact equality or proportionality certified 10,052 local decisions, 233 needed a new calculation and one menu changed. After 128 rights all 57,059 positive retained prices changed. The stable menus still kept their tie sets and selected paths, but four menus changed and one reservation changed.

## Updating the entire chart

For an enabled physical product from parent $p$ to children $x,y$, let $I$ and $O$ denote inside and outside counts, with primes marking the new inventory. On a previously enabled edge the [upward scan](../tests/topology_family/b29_reply_flow.hpp) adds
$\Delta I_x I_y + I'_x \Delta I_y$
to $\Delta I_p$. Simultaneously it adds $O_p\Delta I_y$ to $\Delta O_x$ and the symmetric term for $y$. Newly enabled edges contribute $I'_x I'_y$ and $O_p I'_y$ with the symmetric term. A descending pass visits only changed parents and adds $\Delta O_p I'_y$ to $\Delta O_x$ on every now-enabled edge, and symmetrically for $y$. These identities include both changes on a product exactly once.

An alternative stores both incoming incidences per product. Seed new edges on old counts and propagate each nonzero inside change through its enabled incoming products. Use the updated sibling when already visited and the old sibling otherwise. Both methods check each changed flag and both complete vectors against an independent full recount. The union also checks them against the native chart. See the [build](A29-B29/b29-reply-build.tsv) and [product counts](A29-B29/b29-reply-work.tsv).

| B29 update | Changed inside | Changed outside | Full products M | Scan products M | Full CPU s | Scan CPU s |
|---|---:|---:|---:|---:|---:|---:|
| Double | 16,454 | 91,572 | 86.70 | 13.90 | 3.39 | 0.57 |
| 128 rights | 179,365 | 391,616 | 86.70 | 82.62 | 4.81 | 4.12 |
| 2,048 rights | 270,872 | 396,220 | 86.71 | 101.41 | 5.10 | 7.20 |
| Adaptive base | 312,645 | 411,251 | 88.25 | 108.38 | 5.43 | 7.61 |
| Full union | 324,469 | 411,912 | 90.01 | 112.31 | 5.70 | 8.37 |

These are count passes only, with millions of attempted multiply-adds. The optional incoming index cost another 481,733,064 bytes and 0.89 CPU seconds to build. Its double, 128 and base passes took 0.96, 10.30 and 16.28 seconds. Keep the contiguous scan. At 128 grants the scan lost in development and won in the new test. The fixed candidate policy used the scan only for the double and kept direct local pricing throughout.

Over the ten B29 extensions full counts used 88.31–89.82 million products and the scan used 104.96–110.39 million. Their respective median times were 8.50 and 11.00 seconds. The [timings](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/replies/reply-times.tsv) are single thread CPU measurements on a busy host. Two B29 extensions favored the scan on time alone. The pooled Y full pass was an outlier at 39.56 seconds. Use the deterministic work ledgers for comparisons across hosts.

Both alternatives pay for activation. The scan includes changed flags and temporary vector disposal. The common initial [B29 setup](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/replies/B29/time.tsv) took 18.05 seconds to load and index the chart and offers, 4.31 to project the inherited grammar and 0.79 to build the menus, before the first local pricing. The update comparison excludes these common steps, construction of the accepting grammar, audit comparisons and output.

## Repricing one middle

In the [three tests](../tests/topology_family/b29_reply_menus.hpp), each named lower split contributes a vector $L_l$ of child inside products by physical middle state. Each named upper split contributes the vector $U_u$ of parent outside times sibling inside. Use every placement, including ones whose factors begin at zero. Let $I,O$ at the middle exclude the offered rights.

* **Historical** reopens the first 773 balanced trials of the prior archive. Translate the prior IDs by literal split. Subtract the two leads and all offered legal seconds from the current middle, once per distinct right. Their lower child and upper context factors cannot traverse the same middle twice, so subtraction gives the withheld basis. Keep both prefixes even if their values separate.
* **Ambiguous** repeats [B28's multi-state challenge](B28-replies.md#actual-ambiguous-cuts). Withhold every incident right, setting $I=O=0$. Freeze up to six named rights per side selected on the prior chart by support diversity. Test all positive contacts and take a highest equal-price lead pair in each available class of shared lower, shared upper or disjoint rights. Each lead must have a disjoint second.
* **Unpaid** considers all intact doubles observed across the successor histories. Remove every double containing an already purchased right. At middles with at least two surviving doubles, enumerate every positive unobserved crossing tied with an intact lead. Take a highest such tie, reserve the surviving rights in decreasing tie price across middles, then use intact disjoint seconds excluding the intact lead. The historical and ambiguous tests are local counterfactuals. None of the three tests adds a purchase to the sampler.

The [price calculation](../tests/topology_family/b29_reply_prices.hpp) uses $H(l,u)=L_l\cdot U_u$ and $V(l,u)=L_l\cdot O + I\cdot U_u + H(l,u)$. For disjoint offers $(l,u)$ and $(j,v)$ the joint gain is
$V(l,u)+V(j,v)+H(l,v)+H(j,u)$.
A separate [audit](../tests/topology_family/b29_reply_audit.hpp) expands $(I+L_l+L_j)\cdot(O+U_u+U_v)-I\cdot O$ on every tested path. The original pooled trials, ordered prices and winning actions match both native archives.

The cache checks the dirty input flags of every surviving role until the first hit. Recompute that role if needed, then only the dots whose actual inputs changed. A decision can be shared on an identical menu if every price and contact stays fixed or all acquire one common positive multiplier. Exact cross products certify this sufficient condition. All legal orders, ties and joint maxima then survive. The multiplier can differ by middle, so **always rerun global ordering and reservation**. Compare cached and direct tables, including each per-lead best set, all joint winners, chosen order and reservations. The [menu](A29-B29/b29-reply-menus.tsv), [price work](A29-B29/b29-reply-prices.tsv) and [invalidation](A29-B29/b29-reply-transfer.tsv) ledgers separate these tests.

## Does sharing pay?

The combined cache was slower even with changed-state flags already available. Sharing on the ambiguous middles saved time in every branch. The [development](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/replies/B28/time.tsv) and [test](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/replies/B29/time.tsv) measurements below give median ratios of local CPU time for refresh over direct pricing and selection, paired within each of 15 branches. Ratios below one favor refresh. The main comparison ends when the ordered decisions and reservations are ready.

| Panel | B28 ratio | Faster branches | B29 ratio | Faster branches |
|---|---:|---:|---:|---:|
| Historical | 1.210 | 0 | 1.284 | 1 |
| Ambiguous | 0.799 | 15 | 0.777 | 15 |
| Unpaid | 1.137 | 3 | 1.240 | 2 |
| Combined | 1.098 | 1 | 1.123 | 2 |

The [follow-up](../tests/topology_family/b29_reply_local.txt) isolates the decision from the count update. Recompute all physical prices directly without any changed flags. Compare deciding from scratch with testing exact proportionality and retaining a proved decision. The [native control](../tests/topology_family/b29_reply_local.cpp) runs the double, 128 grants, base, first paired extensions and union. It alternates which method runs first over eight pairs per panel and branch, including output disposal. These are exploratory timings on the same menus.

The first pass gave an unusually large penalty on the B28 historical menu. Repeating the test with two reusable GMP integers per panel for the cross products reduced that penalty. The [paired measurements](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/replies/reply-local.tsv) give the following medians of branch ratios. Each cell also reports the number of faster paired observations. The unpaid comparison excludes the empty union menu.

| Panel | B28 ordinary | B28 buffered | B29 ordinary | B29 buffered |
|---|---:|---:|---:|---:|
| Historical | 6.37 · 0/48 | 1.09 · 0/48 | 1.20 · 10/48 | 1.07 · 14/48 |
| Ambiguous | 0.87 · 48/48 | 0.70 · 48/48 | 0.90 · 44/48 | 0.71 · 48/48 |
| Unpaid | 1.07 · 8/40 | 0.98 · 26/40 | 1.11 · 9/40 | 1.02 · 11/40 |

**Keep the buffered scale check for repeated decisions on the ambiguous cuts.** It won all 96 paired observations and preserved the complete ties after full physical repricing. This saves milliseconds on a local query. The global count pass still takes seconds. Keep direct decisions for the historical and unpaid menus, and validate on new multi-state menus before broadening the shortcut.

## Replay

From the research checkout use Bash, C++20 with GMP and Python 3.11 or later with its standard library. The [driver](../tests/topology_family/b29_reply.sh) expects completed B27 and B28 archives and a sibling B29 `enrichment`. For a native replay choose an empty destination or a new directory beside that enrichment.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A29-B29.mhdFDpuN
tests/topology_family/b29_reply.sh --check "$run/replies" "$root"
tests/topology_family/b29_reply.sh "$run/replies-replay" "$root"
~~~

The [read-only check](../tests/topology_family/b29_reply_verify.py) validates the [source and detailed output digests](A29-B29/b29-reply-sources.tsv), reconstructs stream grants, unpaid menus, native winners and complete joint winning sets, and checks counters and timing sums. It rejects a changed winner, a damaged lead tie, a stale unpaid menu and an incorrect strict-loss count on in-memory copies. A fresh run also rebuilds the native counts, prices and decisions. Both paths compare all nine deterministic tables byte for byte. Timings depend on the machine.
