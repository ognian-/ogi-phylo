# When uphill contacts pay on historical donors

**The automatic pilot found the productive contacts. The rule choosing which combination to publish left points behind.** On FHB the pilot found all 210 known directed savings with a one-point initial debit. All six orders published the same 59,414 tree. Ordinary repair and unrestricted exchange both reached 59,412 using less work than the 32-contact uphill run. In a separate retrospective analysis, the quadratic forecast around one shared contact missed exactly the 39 known [D1 quartet gains](expand_frozen.md) on the pessimistic side.

[Driver](route_frozen.py) · [Native runs](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/uphill.tsv) · [Direct controls](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/controls.tsv) · [Live d4](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/live.tsv)

## The pilot and the eligible combinations

For missing contacts \(U\), let \(C(U)\) be the optimum when any subset of \(U\) is allowed, and let \(B=C(\varnothing)\). Force \(a\) alone at cost \(F(a)\). An uphill anchor has \(1\le F(a)-B\le K\). Its entry at partner set \(U\) is \(C(U)-C(U\cup\{a\})\) when positive and every proper subset of \(U\) gives zero gain. Partners are singletons or pairs. Every positive entry therefore requires the entire support. Only the jointly improving checked tree can be published.

When the catalog exceeds 32 contacts, the [native pilot](../../src/larch3_root_seed.cpp) prices ordinary replies through degree two. It first favors globally strict pairs with a flat optional endpoint, then competing root-specific improvements. It tries to cover distinct parent slots and keeps whole supports. A seeded priority over stable identities fills free places. The hash control uses the same priorities with no pilot. The follow-up chart reprices forced supports through degree three on the resulting panel.

* On the [18 historical inputs](temporal_frozen.md) at \(K=1\), the pilot produced two verified trees, FHB and its donor reversal FBH. Eleven completed panels had no eligible anchor and two had no joint gain. The hash control produced no trees, with ten and five such stops respectively.
* Both methods hit the width cap on the stronger Startmat pair and both d4 variants. All six separate eight-contact retries finished without a winner. Each primary method completed 342 contact prices in total. The pilot had 27 eligible occurrences and the hash control six. These counts include repeated grammars.
* On FH, increasing \(K\) to two exposed three gains with partner 7898. The emitted tree used 6042 and 7898 and scored 59,415. Ordinary repair used those plus 13705 and reached 59,414. Excluding gains already visible on a smaller partner set suppresses this better combination. The same issue excludes the 59,413 triple 3371, 8117, 10572 in FHB.

The nominal allowance was five billion native work units **per run**. Exits without a tree can avoid much of assignment and checking. Adding up the relatively cheap unsuccessful probes and comparing that total with 18 checked controls would overstate the efficiency of uphill selection.

## FHB at equal allowance

F is the 59,416 literal, H the graft DAG and B the portfolio literal. Every listed score includes one unit on the reference edge. Plain and wide repair use 3371, 8117, 10572 and 12271. Unrestricted exchange reaches the same total using 1,834 missing contacts. The uphill pair is 3371 and 10572. Forcing 3371 costs 59,417, opening 10572 alone costs 59,415, and together they save one more point.

| Fresh call | Score | Metered work |
|---|---:|---:|
| Ordinary repair | 59,412 | 1,662,938,729 |
| Direct expansion by 47 | 59,412 | 1,700,466,586 |
| Unrestricted exchange | 59,412 | 1,663,565,106 |
| Pilot, 32 contacts, residual | 59,414 | 1,826,724,731 |
| Pilot, first 12 | 59,414 | 1,667,465,441 |
| Pilot, first 2 | 59,414 | 1,631,591,636 |
| Explicit 12, residual | 59,414 | 1,568,851,456 |
| Explicit 11 omitting 10572 | 59,415 | 1,563,324,492 |

The explicit diagnostics used [known opportunities](retention_frozen.md). The 12-contact panel contains every endpoint of the six pair and 204 hidden triple savings with debit one. Removing 10572 eliminates the six pair gains. The emitted triple then uses 3371, 8117 and 10576. The pilot independently recovered the 12-contact set in its first 12 nominations and the productive FH set in its first four. These shorter sizes were chosen with hindsight.

## Test the selected contacts together

The 32-contact FHB pilot yielded 11 active rows and 43 distinct partner sets. The entries are all one. Ranking is cheap relative to generating and checking the tree. `best` selects the lowest-cost qualifying response directly and reports only its winning row. `shuffle` greedily covers independently permuted columns within each arity, then uses the real responses. The [last column](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/closure.tsv) reprices the union of the selected anchors and their most frequently useful singleton partner, 10572, **offline**. The optional union may omit anchors.

| Order | Selected anchors | Actual partner sets covered | Rank work | Optional union |
|---|---|---:|---:|---:|
| Sum | 3371, 8117, 8280 | 39 | 492 | 59,413 |
| Distinct rows | 3371, 8117, 12271 | 43 | 792 | 59,412 |
| Residual pivots | 3371, 8117, 12271 | 43 | 1,760 | 59,412 |
| Greedy | 3371, 8117, 10576 | 43 | 995 | 59,413 |
| Shuffle | 3371, 17878, 8280 | 43 | 3,302 | 59,412 |
| Best | 3371 | 25 | 972 | 59,414 |

Two practical controls follow. Compare the selected union with the best exact response already in the degree-three chart, including those with a smaller profitable partner set. If three selected anchors share a partner, reprice that one extra quartet exactly. A favorable forecast needs a checked realization. Distinct rows and one shuffled control matched the residual choice on this retrospective score.

## Where the quadratic forecast breaks

Write \(f(S)=C(S\cup\{h\})\), with \(h=10572\). The shared contact remains optional. For a triple \(T\) of other marks, the unique quadratic extrapolation from all proper subsets is

\[
\widehat f(T)=f(\varnothing)-\sum_{a\in T} f(\{a\})+\sum_{\{a,b\}\subset T} f(\{a,b\}).
\]

All inputs need at most three openings including \(h\). The residual \(f(T)-\widehat f(T)\) is the third mixed difference. Use the independent historical frontier through four contacts as truth. Dropping contacts absent from every strict conditional support preserves the residual census. Deleting any such contact cannot change any menu value through this degree, so terms containing it cancel in pairs.

| [Conditional pool](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/conditional.tsv) | Triples | Forecast too low | Forecast too high |
|---|---:|---:|---:|
| Other 11 compact contacts | 165 | 0 | 0 |
| Other 31 pilot contacts | 4,495 | 25 | 0 |
| All 35 contacts in strict conditional supports | 6,545 | 95 | 39 |
| Each other compact contact used as hub, pooled | 1,815 | 775 | 0 |

All [134 nonzero residuals](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/residuals.tsv) on the active pool have magnitude one. Every pessimistic error has flat proper subsets. Their supports and prices match all 39 earlier missed quartets exactly. Conversely the 12 forecast minimizers at 59,412 include eight true minimizers and four optimistic errors. The four share 4256 and 4261. Breaking this tie by lower summed singleton costs isolates the eight actual minima on these data.

This suggests keeping separate budgets for combining individually helpful contacts and for checking triples with flat proper subsets. A pair-based screen can find the best tree here while losing every one of those 39 alternatives. These nested pools come from the same observation basis. They provide no independent estimate of transfer to another dataset and no global lower bound.

## One live d4 decision

The three [live runs](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/live.tsv) started from the same grammar commit with identical route features. Each used a single search job and a 500 million proof-work cap. The fixed uphill route priced 16 contacts, found no saving and fell back to ordinary repair. Automatic routing selected expansion. Charged work including the decision, request and conditional pricing was 28,466,174 for base, 50,843,467 for uphill and 28,466,198 for automatic. Each screened the same 14,349 candidate. All three independently replayed to **[9,370, 14,240]** with the same checked literal and reference cost zero. The proof supplies the interval endpoints.

## Reproduction

The driver checks the older 54 control witnesses by SHA-256 against their independently graded contact decompositions. All three FHB controls were repeated on the current executable with identical witnesses and work. The uphill grader checks panel identity and fill, forced prices, pair prices, directed savings, rankings by exact rational arithmetic where needed, and the actual reference cost, observations and used contacts of emitted trees. It reuses pinned independent forced prices on unchanged unpublished panels. The pilot nominations themselves are native observations. Every stage has a capture plan, binary digest and logs. Timings are descriptive on a shared host.

Use the sibling results checkout, Python 3, Linux `taskset` and GNU `timeout`. Change CPU IDs to suit the host. The three capture binaries correspond to the ordinary control run, the separate explicit and short-panel diagnostics, and the installed routing build.

```sh
Q=../ogi-phylo-results/atg-route.tAtovJ2i
OLD=../ogi-phylo-results/atg-retain.azY9KPvd
D=docs/atg/route_frozen.py
OUT=$(mktemp -d)/frozen
python3 -B "$D" controls "$OUT" --binary "$OLD/install/bin/larch3" --cpus 4,6
python3 -B "$D" targeted "$OUT" --binary "$Q/preview/bin/larch3" --cpus 4,6
for stage in automatic retry live
do
  python3 -B "$D" "$stage" "$OUT" --binary "$Q/install/bin/larch3" --cpus 4,6
done
taskset -c 4,6 python3 -B "$D" grade "$OUT"
# Regrade the archived experiments or repeat native proof checks.
taskset -c 4,6 python3 -B "$D" grade "$Q/frozen"
for arm in base uphill auto
do
  python3 -B tools/larch3_joint_replay.py "$Q/frozen/live/d4/$arm/run" --larch3 "$Q/install/bin/larch3"
done
```
