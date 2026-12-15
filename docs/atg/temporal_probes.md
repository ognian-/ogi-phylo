# Does an immediately neutral contact become useful?

[Experiment](temporal_probes.py) · [Frozen donor design](expand_generated.md) · [Oracle counts](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/owners.tsv) · [Delayed examples](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/delayed.tsv) · [Native checks](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/summary.tsv)

**Yes, but the useful cases are sparse.** Among the 96 earlier generated grammars, 106 of 419 individually neutral contacts help for at least one later offer. Across all ordered neutral-contact and later-offer pairs they help in 189 of 8,865, spanning 46 grammars. A missing gain at degree two does not rule out a gain after two later offers.

## What was held fixed

A contact joins a parent slot to a child partition on the same named cover through an adjacency absent from the inputs. Let $C(U)$ minimize total changes, including the reference edge, over all roots and trees whose contacts form a subset of $U$. Write $B=C(\varnothing)$. These minima apply only to the frozen donor grammar. They are advisory for search. The native receipt verifies the emitted tree.

* Optional contact $a$ has no immediate gain if $C(a)=B$. The optimum may avoid it. We call it **neutral** only when a tree actually using exactly $a$ also attains $B$.
* With later offers $F$, compare fresh $C(F)$ against retention $C(F\cup\{a\})$. A strict gain requires $a$ in every optimum under the latter mask. For two offers, count a **hidden** gain only if $a$ also fails to help with either offer separately.
* For unordered pairs the interaction is $D=C(a)+C(b)-B-C(a,b)$. Positive values mean complementarity. Negative values mean substitution, including partial overlap. A zero interaction can occur for two useful additive contacts. We separately count pairs beating both singleton prices.

The oracle read all 180,554 named trees and their previously enumerated Sankoff prices. For each exact support of size at most three it minimized over roots, then minimized over subsets. This includes masks that no parse can realize exactly. All 288 original grammars and every tied singleton were retained.

## Physical replay and regeneration

We converted one minimizing tree per tied singleton into a new native donor. This adds exactly one historical adjacency without changing the partitions. The added donor can have a different reference-edge count under a tie among ancestral assignments. We checked its exact topology, named observations, reference and total. Native output witnesses were checked against both total and reference-edge counts.

For each grammar the first fresh process ran `--temporal --root-expand 3 --root-probes 256`. Another process reversed the entire source and donor order, regenerated all rights, and used a 4,096-row limit to expose every pair. Each of the 1,235 new donors then received its own process on that reversed basis. With $a$ now historical, the new probe at $b,c$ prices the original availability set $a,b,c$. Numeric mark IDs can shift. We rebuilt the original adjacency list directly from names, checked both lineage words on every slot including leaves, and verified the expected relabeling as $a$ became historical. The diagnostic hash never decides whether a contact is legal.

| Panel | Tied singletons | Gains after one offer / tests | Hidden gains after two offers / tests |
|---|---:|---:|---:|
| Earlier 96 | 419 | 189 / 8,865 | 25 / 105,027 |
| Five seeds, 120 | 600 | 0 / 17,400 | 180 / 243,600 |
| Seven seeds, 72 | 216 | 0 / 6,264 | 72 / 87,696 |

[Earlier case 1](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-001/fresh/trace.json) costs 29 with either contact 0 or 8 alone. [Making 0 historical](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-001/keep-0/trace.json) lets the old 8, now 7, reach 28. In [earlier case 13](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-013/fresh/trace.json), retaining 20 does nothing with 3 or 4 separately. The [same two offers together](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-013/keep-20/trace.json) improve 33 to 32. The two constructed panels deliberately plant such higher-order interactions.

Counting *all* contacts with no immediate optional gain gives 271 one-offer gains. The other 82 require a costly tree when forced alone. There are also 454 hidden two-offer gains, of which 277 have truly tied initial trees. Treating every flat optional price as a neutral donor would overstate what neutral admission can preserve.

## Qualification and actual repair scores

All 1,811 native calls passed an independent replay against the archived prices. On the 288 original inputs the explicit sample contained 63,769 of 105,009 unordered pairs. Independent enumeration matched every sampled price, summary and per-mark positive and negative extremum, as well as all prices in the full replay. The 33,341 original lineage entries matched the reconstruction and survived reversal. The full and sampled runs returned the same winning root, support, score and reference-edge cost.

| Panel | Pairs | Positive | Negative | Zero | Beat both singletons | Only the pair improves |
|---|---:|---:|---:|---:|---:|---:|
| Earlier | 21,489 | 154 | 168 | 21,167 | 239 | 121 |
| Five seeds | 52,200 | 240 | 0 | 51,960 | 1,200 | 0 |
| Seven seeds | 31,320 | 288 | 144 | 30,888 | 1,368 | 0 |

All 2,807 pairs beating both singletons and all 994 nonzero interactions occurred in the sample. This is a prioritized sample. Use the complete counts for prevalence. Probing consumed 505,642 of 167,178,285 metered units for the sampled calls. The complete reversed runs used 696,690 of 167,761,991 units. These figures exclude the offline enumeration and donor construction.

Across all 1,235 new donors, 4,118 of 436,323 later two-offer masks improved, including the 277 hidden cases in the table. The repair algorithm is also free to propose other offers. Comparing [its emitted trees](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/scores.tsv) against the fresh run for the same grammar gives 278 improvements, 957 ties and zero losses in total score. Of the gains, 203 came from the five-seed panel and 73 from the seven-seed panel. A neutral donor can change which supports fit the chart and its proposal schedule. Those changes do not enlarge the unrestricted partition grammar in this experiment.

**The two earlier-panel gains both resolve [case 57](expand_generated.md#earlier-96-cases).** The [fresh run](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-057/fresh/trace.json) reaches 53 from 54. Its two missing contacts 21 and 26 each have zero pair effect with every other contact. Admitting [21](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-057/keep-21/trace.json) or [26](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/prior-057/keep-26/trace.json) in a tied tree lets the degree-two chart combine the other with 4 for 52. This suggests testing small conditional charts with an extra neutral contact outside the ranked neighborhood.

## One retained contact under held-out offers

We split each grammar's contacts 16 times by deterministic permutation. The first half is available for calibration. Retain one tied singleton from that half, maximizing the sum of its marginal gains against the other first-half contacts. A control keeps the first eligible singleton in the same random order, also used to break ties. Evaluate **all** singleton and two-contact subsets of the second half separately. No retained right is itself a later offer. The extra scoring here is offline. The experiment keeps capacity fixed and makes no equal-time claim.

Of 1,536 earlier-panel splits, 1,284 had a tied candidate. The two methods selected different rights in 150. Across 91 grammars with at least one valid split, summing over repeated comparisons gives the following [paired results](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/splits.tsv). Savings are against dropping the optional right entirely.

| Later offers | Queries | Calibrated savings | Random savings | Query wins / losses | Grammar wins / losses |
|---|---:|---:|---:|---:|---:|
| One | 13,154 | 384 | 306 | 95 / 26 | 18 / 2 |
| Two | 73,410 | 3,878 | 3,042 | 1,021 / 308 | 20 / 2 |

The controlled panels give identical picks under both policies. No tied contact there has a positive pair signal. Repeated splits and futures share observations and often the same trees. These are dependent diagnostics on previously studied grammars. A next test would reserve a small fraction of retention slots for triples, then measure how much useful language survives an actual sequence of owner changes after charging regeneration.

## Reproduce

From the repository root with both sibling research archives available, the first command on the driver reconstructs the optional-price tables and emits the additional literal donors. The next runs native price and lineage checks. The final check reads archived files and repeats the Python verification without invoking a solver.

```sh
Q=../ogi-phylo-results/atg-temporal.CjBMtnKj
out=$(mktemp -d)
python3 -B docs/atg/temporal_probes.py "$out"
python3 -B docs/atg/temporal_probes.py "$out" --binary "$Q/install/bin/larch3"
python3 -B docs/atg/temporal_probes.py "$Q/probes" --check
```

The [plan](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/plan.json) pins the final executable, driver and input tables. A preliminary run failed its end-of-run binary digest check when the executable changed. All reported native results come from the complete rerun under the final digest. The [per-donor comparisons](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/probes/native/tests.tsv) use original mark numbers. Each native call receives 60 billion work units, 1024 MiB and 30 seconds.

This tests availability on a fixed donor basis by reintroducing a known neutral tree. In this small grammar complete regeneration of that same contact recovers its effect. Learning which contact to regenerate cheaply, or retaining it across changes to the underlying grammar, remains open.
