# Which new contacts should root repair buy?

[Generator and grader](expand_generated.py) · [Earlier panel](root_generated.md) · [Matched results](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/matched/summary.tsv) · [Asymmetric results](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/extra/matched/summary.tsv) · [Paired checks](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/diagnostics.txt)

**Repricing overlapping seeds solves one earlier miss. Spectral iteration adds little over a single contraction.** Under a three-contact expansion budget, the two rankings tie on every earlier and five-seed case. On the additional seven-seed panel, spectral wins three cases and loses two. The pair-residual ranking wins 18 and loses 14 against spectral there. Both the opportunity to improve and the strength of the signal depend on the constructed interactions.

The unrestricted exchange algorithm attains the exhaustive minimum in **288/288** grammars for the least total metered work. All reported optima concern these finite grammars of donor partitions. The native receipts certify individual witnesses. None of these scores proves a global lower bound.

## What was measured

Every run starts with the same source and donors for that case. Base repair uses degree two, four contacts, 512 trials and one million combinations. A contact uses a parent slot and child partition whose adjacency is absent from every input. Expansion reruns the chart with an optional pivot contact and up to three other distinct contacts. With `--root-expand 0` it can already combine seeds from profitable offers. Adding one or three admits that many new contacts sharing a slot or child with a seed. Full admits the whole menu, with the same pivot restriction.

The [native ranker](../../src/larch3_root_modes.cpp) transfers mass from seeds through shared endpoints. Direct counts seed neighbors. Random uses one fixed draw per case. The sparse matrix indexed by seed and unordered pair accumulates measured gains on profitable triples and quartets containing those three marks. Contraction sums each row. Spectral applies six normalized passes of the matrix times its transpose to that direction. Residual projects the cubic weights off additive pair effects, then distributes each seed's residual energy over its endpoint neighbors. It falls back to direct when the residual is unavailable. This last arm was added after the initial runs and designed on a separate FHB example.

We enumerated 180,554 trees across the three panels, retaining hard multifurcations. The oracle computes Sankoff costs including the fixed reference edge, sharing identical subtrees and allele patterns. It reads back every native witness and checks the named tips, observations, topology, total and reference-edge cost. For each menu it recomputes the entire attainable frontier after making the pivot optional. All 4,608 final runs passed. The oracle checks the resulting prices conditional on the selected menu.

## Earlier 96 cases

Regeneration matched all archived input bytes, optimum scores through zero, one, two, four and unrestricted contacts, and the prior degree-two and exchange scores. Base repair reaches 93 four-contact minima. Seed-only reaches 94, including [case 16](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/matched/prior-016/seed/trace.json) where admitting overlapping pairs at pivot 1 combines contacts 0, 1 and 5 for 52 instead of 53. Adding contacts changes no further minimum. Only 44 cases have more than one candidate and 39 have more than three.

Two distinct limits explain the remaining misses.

* [Case 57](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/matched/prior-057/full/trace.json) needs 21 and 26 in every optimal support through four. Neither is in the full menu. A second pivot over that menu cannot help. Test a wider neighborhood or exchange.
* [Case 75](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/matched/prior-075/full/trace.json) admits every required mark. The unique optimum support is 1, 6, 21 and 23. Pivot 4 leaves room for only three of them. A second chart at seed 1 or 21 would cover it.

## Controlled competition

The 120 new cases use seed 684201721 plus case number. Three inputs supply different random resolutions of five triples of names under a hard root with ten children. The other children are a cherry, two singleton names and a pair and singleton from three gate names. The gate costs the two donor roots 26 additional changes. Each grammar has 22 names and 729 trees. Names, child order, resolutions, positions and allele identities are randomized.

Each slot gets one visibly beneficial alternative. Repeated columns reward a particular combination of one, two or three resolutions. The designated resolution ties two states at that child. Either other resolution votes for the alternate state. Fixed children and the reference give the alternate state an initial lead of one fewer than the number of required switches. Only the complete combination lowers the root price. Two pair rewards link a common pivot to partners. A larger triple reward requires the pivot plus one or two hidden alternatives with no visible singleton payoff. Across three equal strata the hidden alternatives occupy the strongest visible slots, random slots or weakest visible slots. Each stratum balances one and two hidden alternatives.

All 120 have five seeds and ten competing contacts. Each seed has two equally ranked neighbors, one sharing a slot and one sharing a child. Both gain-based rankings choose identical sets, with cutoff ties in every case. Five seeds cannot sustain a cubic residual after projection onto all pair effects. Residual always falls back to direct here.

After seeing these ties we fixed an additional 72 cases at seed 186543007 plus case number. The same geometry now has two extra visible resolutions, unequal singleton weights, four pair rewards, six random visible triple rewards and a hidden triple worth 40. The gate weight equals the count of other columns. All 72 have seven seeds, ten candidates and nonzero residual signal. No cases were removed by outcome. The two controlled panels deliberately create interactions, so the improvement rates estimate neither prevalence nor expected gains on natural data.

The table counts improvements over seed-only repair, followed in parentheses by total changes saved. Every such improvement reaches the exhaustive four-contact minimum. The unrestricted score is lower in all 192 controlled cases.

| Ranking | Five seeds, add 1 | Five seeds, add 3 | Seven seeds, add 1 | Seven seeds, add 3 |
|---|---:|---:|---:|---:|
| Direct | 4 (14) | 22 (93) | 10 (242) | 29 (728) |
| Random | 4 (21) | 23 (97) | 5 (139) | 19 (484) |
| Contraction | 11 (34) | 33 (111) | 11 (255) | 29 (705) |
| Spectral | 11 (34) | 33 (111) | 9 (204) | 30 (733) |
| Residual | 4 (14) | 22 (93) | 13 (341) | 34 (863) |
| Full menu | 120 (561) | 120 (561) | 72 (1,805) | 72 (1,805) |

At three additions, contraction and spectral both win 25/40 in the positive stratum, 8/40 when blind, and 0/40 when reversed. Random wins 9, 8 and 6. With two hidden requirements, the gain rankings win only 7/60 compared with 26/60 for one. The sign of the correlation matters more here than iteration count.

In the asymmetric follow-up, spectral changes seven contraction selections at one addition, losing twice and tying 70 times. At three it changes ten selections, winning three, losing two and tying 67. Residual changes 59 spectral selections at three and wins four more cases overall. At this cutoff all 72 contraction and spectral rankings and 48 residual rankings have ties. Interpreting the small net differences requires caution. A useful next test would reserve one slot for a different endpoint when both neighbors of a seed tie, measured against random tie-breaking over multiple draws.

## Recall and cost

A strict support is a nonempty contact set through size four whose best attainable price beats every attainable proper subset. Count a recovery when an expansion frontier realizes that exact support and price and the original offers and winner missed it. Base covered 616/652, 3,600/3,960 and 4,824/5,130. Seed-only adds five earlier supports. Full adds 15, 360 and 306 over base respectively. This separate recall measure can improve while the winning score stays fixed.

The totals below pool all 288 cases. Child CPU includes process startup and file I/O. Invocation order was shuffled deterministically. Small CPU differences on a shared host are descriptive only. Work is the native counter for the whole call. Products count expansion chart products.

| Method | Additional strict supports | Work, millions | Child CPU, seconds | Products |
|---|---:|---:|---:|---:|
| Unrestricted exchange | — | 38.04 | 1.077 | — |
| Base repair | 0 | 114.89 | 1.428 | — |
| Seed-only | 5 | 155.32 | 1.630 | 8,809 |
| Random 3 | 158 | 163.74 | 1.654 | 10,921 |
| Direct 3 | 196 | 165.81 | 1.668 | 11,160 |
| Contraction 3 | 230 | 165.30 | 1.657 | 11,187 |
| Spectral 3 | 234 | 167.14 | 1.678 | 11,193 |
| Spectral 3 cold | 234 | 169.09 | 1.705 | 20,261 |
| Residual 3 | 222 | 166.35 | 1.667 | 11,105 |
| Full | 681 | 192.53 | 1.768 | 17,298 |
| Full cold | 681 | 193.92 | 1.792 | 26,223 |

All 576 cold comparisons give identical frontiers and byte-identical winning trees. Incremental recomputation cuts expansion products by 45% for spectral three and 34% for full. Whole-call work drops only 1.2% and 0.7% respectively. The initial repair still dominates.

## Reproduce

From the repository root, use a fresh directory. Planning writes all inputs and exhaustive prices before native execution. Every call gets 60 billion work units, 1024 MiB and 30 seconds.

```sh
Q=../ogi-phylo-results/atg-expand.Ys1Rjz5f
out=$(mktemp -d)
python3 -B docs/atg/expand_generated.py "$out"
python3 -B docs/atg/expand_generated.py "$out/extra" --asymmetric
for p in "$out" "$out/extra"
do
  python3 -B docs/atg/expand_generated.py "$p" --binary "$Q/install/bin/larch3"
  python3 -B docs/atg/expand_generated.py "$p" --check
done
python3 -B "$Q/generated/diagnose.py"
```

The last command checks the archived runs against each other. [Main plan](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/matched/plan.json) and [additional plan](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/extra/matched/plan.json) record the installed binary, driver, Python version, inputs and arms. To regrade the archive directly, run the two `--check` calls on `$Q/generated` and `$Q/generated/extra`. The original [pre-residual runs](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/generated/panel-a/table.tsv) agree with all 3,024 matching final runs on every original non-timing field, menus, frontiers and witness bytes.
