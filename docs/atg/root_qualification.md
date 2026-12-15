# What root-conditioned repair recovers on frozen donors

[Reproduction driver](root_qualify.py) · [Native comparisons](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/grade/summary.tsv) · [Original D1 prices](d1_results.md) · [Python D2 method](d2_frozen.md)

**Native repair recovered 415 of 454 strict supports on F,H,B.** It tied unrestricted exchange at **59,412 including UA 1**, using four missing adjacencies. A separate Python experiment recovered the **39 remaining quartets** by carrying one contact into the baseline and expanding the set of contacts around known winners. The extra pass found more ways to improve the baseline. The best score stayed 59,412.

These are retrospective comparisons on a fixed grammar. Neither the 59,412 result nor the coverage of this catalog supplies a global lower bound over topologies.

## Score and construction controls

Each contact permits one previously missing link from a named parent partition through a child slot to a child partition with exactly that slot's names. Equal partitions pool observed outgoing choices. Assignment is free on internal nodes. The empty menu uses no missing links. Full exchange opens all of them. A strict support has a lower minimum than every proper subset when use of enabled contacts is optional.

F is the 59,416 literal, H the historical graft DAG and B the combined portfolio literal from [the D1 input manifest](d1_contacts.py). The other cases use the [phase C source and donor pins](qualify_grammar.py). Startmat in the table denotes that separate, later pair. Each row has its own contact catalog. FBH reverses the order of the last two FHB inputs. The last two d4 rows exchange the same tied trees in opposite orders. These repeats test ordering sensitivity.

Both public modes and a separate [direct lexicographic chart](d1_contacts.py) reached the same TOTAL in every row. The three counts in the last column are the actual numbers of missing links in the repair witness, the score-only full witness and a direct optimum breaking ties by fewest missing links.

| Inputs | Source | Empty | Common TOTAL | Missing links available | Used, repair / full / fewest |
|---|---:|---:|---:|---:|---:|
| FHB | 59,416 | 59,416 | 59,412 | 18,377 | 4 / 1,834 / 4 |
| FB | 59,416 | 59,416 | 59,414 | 1,706 | 2 / 456 / 2 |
| FH | 59,416 | 59,416 | 59,414 | 13,734 | 3 / 1,574 / 3 |
| FBH | 59,416 | 59,416 | 59,412 | 18,377 | 4 / 1,827 / 4 |
| Startmat | 59,408 | 59,407 | 59,407 | 2,824 | 0 / 703 / 0 |
| d1 | 11,870 | 11,870 | 11,870 | 6 | 0 / 1 / 0 |
| d2 | 493 | 493 | 493 | 42 | 0 / 0 / 0 |
| d3 | 9,365 | 9,365 | 9,365 | 116 | 0 / 12 / 0 |
| d4 | 14,242 | 14,240 | 14,240 | 74 | 0 / 14 / 0 |
| d5 | 392 | 392 | 392 | 54 | 0 / 10 / 0 |
| d6 | 853 | 853 | 853 | 14 | 0 / 5 / 0 |
| d7 | 4,247 | 4,247 | 4,247 | 2 | 0 / 1 / 0 |
| d8 | 2,217 | 2,217 | 2,217 | 0 | 0 / 0 / 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 0 / 0 / 0 |
| d10 | 629 | 629 | 629 | 58 | 0 / 8 / 0 |
| d4 combined first | 14,240 | 14,240 | 14,240 | 32 | 0 / 9 / 0 |
| d4 native first | 14,240 | 14,240 | 14,240 | 32 | 0 / 3 / 0 |

All d-series witnesses have UA 0. The Startmat variants have UA 1. On the later Startmat pair and all twelve d rows the empty grammar already attains the full exchange optimum. The [four-contact reference](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/truth/summary.tsv) found no strict support there. In particular the two units at d4 and one at Startmat came from pooling existing choices. Attributing them to new contacts would overstate the producer's contribution.

The large mark counts in the full column reflect arbitrary choices on ties. If one sparse optimum suffices, use lexicographic DP as a control. On FHB it found an optimal four-mark realization in 45,994 joins. Repair offers more information about alternative constructions.

## Discovery and repricing on FHB

The [advisory trace](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/repair/FHB/run/trace.json) preserves seven distinct root baselines. Root 5 wins without new links at 59,416. Root 13 costs 59,418. Paying that two-unit disadvantage once permits several local gains to add up. The first proposed support at root 13 uses 3371, 8117, 10572 and 12271. Its verified literal scores 59,412. Reversing H and B reproduced the repair trace and tree byte for byte.

Both modes received 60 billion work units, 4,096 MiB and 300 seconds per case. Repair allowed four contacts, one million partial combinations and 512 trials unless specified. The default chart produced 951 improving local actions and 124,460 compatible partial combinations. It repriced 415 distinct offers including 29 nested ones. Every support, root, forecast, repriced score and UA matched the independent [Python reconstruction](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/oracle/summary.tsv). Every price reached the corresponding D1 enabled-set optimum. The native winner alone was exported as a literal. For FB all three forecasts were strict and correct. FH reproduced four singletons, three pairs with flat proper subsets and two optimal triples.

| FHB method | Strict supports by size 1 / 2 / 3 / 4 | Flat-proper triples / quartets | Optimal supports | Chart products |
|---|---:|---:|---:|---:|
| Native degree 1 | 7 / 15 / 84 / 48 | 68 / 0 | 8 | 42,711 |
| Native degree 2 | 7 / 15 / 93 / 300 | 68 / 216 | 8 | 47,657 |
| D1 exact through four | 7 / 15 / 93 / 339 | 68 / 216 | 8 | 92,837 |

A flat-proper support has the empty-menu score on every proper subset. [Degree one](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/single/FHB/run/RESULT.json) used 1,571,187,076 work units. The [one-trial degree-two run](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/one/FHB/run/RESULT.json) still found the optimum with 1,619,454,296 units while reporting a truncated menu. Enumerating all the forecasts had already consumed the degree-two chart. Limiting **combinations** to one instead exposed only singleton 4256 at 59,415. The [fallback](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/fallback/FHB/run/trace.json) retained an exact pair already available in the chart, 4261 and 10519 at 59,414.

The [full native run](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/full/summary.tsv) used 38,857 products and 1,663,565,106 metered work units on FHB. [Default repair](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/repair/summary.tsv) used 1,662,938,729 units including intake, generation, reconstruction and output. A difference below 0.04% in these implementation counters gives little reason to choose between them for speed. The runs shared the machine and were timed once per setting.

## Recovering the 39 missed quartets

Every missed strict quartet costs 59,414 and has exactly one profitable strict proper subset, singleton 10572 at 59,415. Once that contact is open the three other marks yield a one-unit gain together. Every smaller addition is flat. This suggested a second pass after examining the D1 misses. The rule below reads only the first pass, the contact catalog and the donor grammar during discovery. It needs evaluation on independent cases.

1. Choose the most frequent endpoint of pairs whose joint saving exceeds the sum of individual savings. The six such pairs in the first pass form a star at 10572. Open that pivot at zero additional contact count. Its use remains optional.
2. Start from the 30 marks in the 415 offers. Add every catalog entry sharing either the same **parent and slot** or the same **child partition** with a seed mark. Stop after one step.
3. Keep all unmarked choices. Restrict additional marks to this union. Run the exact subset-dominance chart through degree three on that grammar. Restore the original IDs before counting actual uses. Reconstruct the surviving traces with all uncompressed original positions and the reference edge.

The [coverage check](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/grade-expand/summary.tsv) separates vocabulary coverage from measured prices. The first three rows below give upper limits from set inclusion. Only the combined vocabulary received the additional degree-three chart.

| Allowed vocabulary | Marks including pivot | Missed quartets expressible by IDs |
|---|---:|---:|
| First-pass winners | 30 | 0 |
| Include same slot | 56 | 5 |
| Include same child | 53 | 23 |
| Include either | 77 | 39 |

Opening the pivot and simply repeating degree-two reattachment across the full catalog gave [84 correct offers](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/pivot/summary.tsv), all already known. The restricted degree-three pass produced the conditional baseline and 123 strict conditional supports. Of the 124 [reconstructed supports](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/expand/FHB/replay.json), 85 repeated old results and [39 were new](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/grade-expand/FHB/expand.json). All 39 arose at root 13. A separate native assignment of [2011, 2730, 10572, 12274](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/verified/FHB/checked.json) checked 59,414 with UA 1. Rereading that literal confirmed the reference, 33,039 named sequences, 12,452 internal partitions and exact marks.

The extra pass used 40,169 joins and peak width 111. Together the two Python charts used 87,826 joins, before paying for combination search and replay. The stronger implementation opportunity is **reusing unmarked replies**. The 77 marks touch [38 parent partitions and 102 including their ancestors](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/heads/summary.tsv). The other 36,584 partitions admit no retained mark below them. Each required at least one cold join. Reusing an identical empty-menu chart there leaves at most 3,585 joins for the second pass under the same reductions. This is a count bound for a proposed incremental implementation. Only the cold run was measured. Preserve empty-menu responses at every head and charge separately for indexing, filtering and witness reconstruction.

The two passes jointly cover all 454 strict supports in this retrospective test. Completeness here comes from the independent D1 comparison. The incidence rule alone cannot exclude untested supports elsewhere. For spectral proposals, compare the simple incidence expansion against a weighted operator on the same slot-by-child matrix. Give both the 30 seeds and 47 extra marks, keep the same pivot, and charge each for selecting and pricing its enlarged vocabulary. Here any method confined to the original 30 marks has zero possible recall on the 39 remaining supports.

## Reproduction

Run from the repository root with Python assertions enabled, the historical sibling archive and an installed public Release binary. The [native plan](../../../ogi-phylo-results/atg-root.m5SE6Evt/history/final/repair/PLAN.json) pins the tested executable. Each output directory must be fresh. The grader independently reads actual edges and names, solves the four-state fixed-tree problem, recovers every selected named production, and compares the used contact IDs to the trace. D1/FHB and FB use prior pinned reference prices. The remaining reference frontiers are recomputed. FBH uses the same canonical support identities as FHB.

```bash
h=$(mktemp -d)
bin=/path/to/larch3
q=docs/atg/root_qualify.py
python3 -B "$q" truth --cases FH,Startmat,d1,d2,d3,d4,d5,d6,d7,d8,d9,d10,d4-combined,d4-native --out "$h/truth" --workers 3
python3 -B "$q" oracle --out "$h/oracle" --workers 3
for mode in repair full; do
  python3 -B "$q" "$mode" --binary "$bin" --out "$h/$mode" --workers 3
done
python3 -B "$q" grade --out "$h/grade" --workers 3
python3 -B "$q" repair --cases FHB --binary "$bin" --degree 1 --out "$h/single"
python3 -B "$q" repair --cases FHB --binary "$bin" --trials 1 --out "$h/one"
python3 -B "$q" repair --cases FHB --binary "$bin" --combinations 1 --out "$h/fallback"
for arm in single one fallback; do
  python3 -B "$q" grade --cases FHB --repairs "$arm" --out "$h/grade-$arm"
done
for mode in pivot expand grade-expand; do
  python3 -B "$q" "$mode" --cases FHB --out "$h/$mode"
done
```

For the additional native assignment of the first new quartet, pass `--binary /path/to/private/larch3` to `expand` with the historical assignment REPL. Without that flag the Python pass still checks every uncompressed score. The archive's `history/final` contains the installed build comparison. The parent directory holds Python controls, early native runs on a development build and the optional assignment receipt.
