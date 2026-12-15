# Historical donors and contextual root repair

**Edge identities survive donor additions much better than local mark numbers. Pair values can change even when both edges survive.** Three Startmat pairs that previously needed both contacts become two complementary pairs and one redundant pair after adding a donor. All 54 fixed-input runs reproduced the archived literal witnesses. Six shared-grammar runs checked memory and evidence handling on d4. None produced a strict expansion candidate, so these runs give no evidence of a search gain from temporal steering.

## What changes with the donor

Follow the [original fixed donor panel](expand_frozen.md). F starts at 59,416, H supplies a Hamming graft and B supplies a combined portfolio witness. Marks enumerate missing parent-slot-child alternatives locally. Match alternatives across grammars by the two-word lineage fingerprint within the same named observation basis. The key is advisory. Every price below comes from the current chart.

For singleton savings \(g_i,g_j\) and pair saving \(g_{ij}\), define \(I=g_{ij}-g_i-g_j\). Opening a contact permits its use. A strict pair beats **both** singles. A joint-only pair is strict with both singles flat. An additive pair can be strict.

| Frozen panel | Missing marks | Winning singles | Strict pairs | Joint-only | Positive I | Negative I | Verified total |
|---|---:|---:|---:|---:|---:|---:|---:|
| FH | 13,734 | 4 | 3 | 3 | 3 | 6 | 59,414 |
| FB | 1,706 | 2 | 1 | 0 | 0 | 0 | 59,414 |
| FHB or FBH | 18,377 | 7 | 15 | 0 | 6 | 12 | 59,412 |
| Stronger Startmat pair | 2,824 | 0 | 0 | 0 | 0 | 0 | 59,407 |
| Two 59,406 witnesses plus FHB | 17,460 | 0 | 0 | 0 | 0 | 0 | 59,406 |

All three FH joint-only pairs share contact 7898. In FHB the same edge has ID 10572 and saves one on its own. Partners 6042 and 6183 now yield two points each together with it, retaining interaction +1. The pair with 13705 still saves one together, so its interaction falls to zero. All six negative interactions stay negative. FB's sole strict pair remains additive. This suggests carrying partner identities and repricing each endpoint before using old pair effects. A binary joint-only flag misses the two surviving complementarities. The [pair-level table](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/transport.tsv) shows every prior strict or signed pair.

| Donor change | Still missing | Of those, renumbered | Now installed | Newly missing |
|---|---:|---:|---:|---:|
| FH → FHB | 13,694 | 13,682 | 40 | 4,683 |
| FB → FHB | 1,612 | 1,612 | 94 | 16,765 |
| FHB → stronger cross | 17,138 | 17,108 | 1,239 | 322 |

These are comparisons of frozen unions. The [lineage checks](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/lineage.tsv) also reproduce the entire key-to-mark map under donor reversal FHB/FBH and d4-combined/d4-native. No duplicate key appeared within a panel. This empirical check gives no guarantee against collisions elsewhere.

## Scope of the fixed-input test

The [18 cases](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/panel.tsv) include d1–d10 and both additional d4 orientations. All twelve d-series panels had zero improving singletons and zero strict pairs. The totals in the first table include normal repair and expansion. The pair counters describe only the original degree-two chart. They exclude later repairs and any unseen alternative.

The [probe census](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/prices.tsv) covers 589,872,189 optional pairs summed across panels, including repeated donor orders. On 17 panels the driver independently checked 437,455,119 implicit pair values through the archived exact support frontiers. It compared all counters, signed per-mark maxima and all 3,179 explicit four-corner samples. If a pair has no retained two-mark support and at most one improving singleton, its interaction vanishes and it cannot beat both singles. Only the remaining sparse supports and the pairs of improving singles need explicit checks. The stronger cross panel lacks an independent full frontier. Its native census and 256 samples passed internal checks. The sample is deliberately enriched for effects and should never estimate prevalence.

Each case ran on one pinned CPU with degree two, a 47-neighbor expansion limit and seed 799403361. The first two arms alternated execution order. The third always ran last with empty history and therefore used the direct fallback. All three reproduced the archived score, UA, witness SHA-256, offers and expansion frontier. These are witness-only results.

| Arm | Sum CPU seconds | Sum elapsed seconds | Metered work | Trace bytes |
|---|---:|---:|---:|---:|
| Direct | 68.64 | 68.72 | 9,527,221,136 | 172,506 |
| Direct with temporal recording | 68.88 | 69.10 | 9,536,105,091 | 44,048,619 |
| Temporal order, empty history | 76.12 | 77.55 | 9,536,105,204 | 44,048,658 |

One run per arm on a shared host gives descriptive timings only. Recording added 0.093% metered work. All cases retained the same reported peak allocation. Full trace volume increased about 255-fold. A compact mode that emits only changed lineage records merits testing.

## Live shared d4

Each [run](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/live.tsv) used three single-job slices and one independently replayed proof. All returned the bounded interval **[9,370, 14,240]**, checked literal total 14,240 and UA 0, under the deliberately small 500 million proof-work cap. The lower endpoint belongs to these receipts only. The telemetry supplies no lower bound.

* Ordinary d4 direct and temporal modes each visited the root once. The slices never changed generation. Root work rose from 5,049,528 to 15,506,828, including 10,421,650 for the request preview. Delaying the preview until a strict contender exists could eliminate most of that overhead here.
* Adding the first d4-combined input to the d4 pair tested cold and prefix history on the same donors. Prefix history matched all 74 missing contacts across generations 1 and 2, with no price changes.
* Starting from d4-combined and adding each original d4 input separately produced 68 or 38 missing contacts. Both branches matched all 32 prior contacts despite 32 or 20 local ID changes. Both reported 32 changed records solely because the number of partners grew. All extrema stayed zero. The [visit log](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/visits.tsv) separates previews, memory lookups and gate evaluations.

No shared visit had a strict candidate. Each stopped with `no_strict_gain`. The grammar supplied the independently verified witness. A test of gate efficacy needs eligible expansion wins and paired continuation trajectories.

## Reproduction

Run from the repository root with the sibling results checkout, Python 3, Linux `taskset` and GNU `timeout`. The [driver](temporal_frozen.py) verifies the archived direct controls and replays shared results in separate processes. Adjust the two CPU IDs to the host. The archived [plan](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/frozen/PLAN.json) pins inputs and binary. The three capture stages have separate script snapshots in the archive.

```sh
Q=../ogi-phylo-results/atg-temporal.CjBMtnKj
OUT=$(mktemp -d)/frozen
for stage in run prefix branch
do
  python3 -B docs/atg/temporal_frozen.py "$stage" "$OUT" --binary "$Q/install/bin/larch3" --cpus 9,11
done
python3 -B docs/atg/temporal_frozen.py grade "$OUT"
# Check the archived measurements without rerunning the solver.
python3 -B docs/atg/temporal_frozen.py grade "$Q/frozen"
```
