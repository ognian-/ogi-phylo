# Which extra contacts pay for themselves on frozen donors?

[Driver](expand_frozen.py) · [First pass](root_qualification.md) · [Measured prefixes](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/residual/measured.tsv) · [Full historical panel](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/panel.tsv) · [Mode and tie checks](expand_modes.md)

**All 39 missing strict supports were recovered natively.** On F,H,B, residual ordering needed 15 additional contacts and direct incidence needed 25. The saving was just **0.028% of total work** at full recall. With room for only four new contacts, spectral ordering recovered 12 supports, twice as many as contraction. The best assigned tree remained **59,412 including UA 1** throughout. Direct unrestricted exchange and ordinary root repair both reached that score without the additional pass.

These are retrospective coverage measurements. We knew the D1 misses when designing the expansion and saw the other orders before adding residual scoring. The supports are alternatives on one frozen donor grammar. None of these tests improves the global interval.

## Equal numbers of new contacts

F is the 59,416 literal, H the historical graft DAG and B the combined portfolio literal. At degree two the ordinary producer recovered 415 of [454 exact strict supports](d1_results.md) through four contacts. A strict support beats every proper subset after reoptimizing the enabled grammar. The 39 misses were quartets costing 59,414. Each included contact 10572, which had the most above-additive pairs on the first pass.

Start from the 30 marks in the improving proposals. Admit up to *k* of 47 new marks sharing a parent slot or a child partition with a seed. Allow the pivot 10572 for free, then solve exactly with up to three other marks. A free mark need not be used. The grader removes it from the conditional key and retains it in the actual set whenever used. The seed-only frontier had 85 entries. All 47 additions gave 124 entries including the conditional baseline, 85 already known and 39 new. Every measured frontier matched the D1 minimum over eligible subsets and the corresponding uncompressed Python prices from the earlier expansion.

Each cell counts **new strict supports out of 39**. Random uses one fixed seed, 799403361. The last two columns give the exact uniform mean and standard deviation and the maximum achievable coverage in hindsight. The zero row is shared. All other orders and budgets below received native measurements.

| Added | Direct | Random | Contraction | Spectral | Residual | Uniform | Ceiling |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 1 | 0 | 0 | 2 | 2 | 0 | 0.34 ± 0.83 | 4 |
| 4 | 2 | 0 | 6 | 12 | 2 | 1.46 ± 1.82 | 20 |
| 8 | 17 | 1 | 15 | 15 | 12 | 3.18 ± 2.89 | 35 |
| 15 | 38 | 5 | 15 | 15 | 39 | 6.93 ± 4.68 | 39 |
| 16 | 38 | 5 | 15 | 15 | 39 | 7.54 ± 4.93 | 39 |
| 24 | 38 | 9 | 22 | 15 | 39 | 13.26 ± 6.77 | 39 |
| 32 | 39 | 17 | 22 | 22 | 39 | 20.53 ± 7.95 | 39 |
| 47 | 39 | 39 | 39 | 39 | 39 | 39 | 39 |

Only 11 of the 47 neighbors occur in the misses. Sixteen quartets need one additional mark, 17 need two and six need three. At budget *k*, each particular choice of *j* relevant marks occurs in exactly C(36, k−j) subsets. Enumerating all 2,048 relevant subsets gives the [uniform distribution summaries](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/residual/coverage.tsv) while respecting shared marks across quartets. The hindsight ceiling uses hidden answers.

Direct counts neighboring seeds. Contraction sums measured gains using each triple and all triples contained in each quartet. Spectral propagates this signal through the seed-by-pair matrix. Residual removes additive pair effects and splits residual energy across neighboring marks at each endpoint. [Separate ablations](expand_modes.md) isolate that splitting step and tie sensitivity. Deterministic direct ordering scores particularly well on this catalog's ID ties. The residual prefix gained 16 supports in a single step from 14 to 15. The result depends on the budget.

## Equal work and reuse

We also determined the first prefix admitting all 39 by checking the full ranked lists against the known supports. We then [ran those sizes](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/boundary/points.tsv) on the installed binary, using the existing [15-mark residual run](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/residual/native/FHB/residual-15/run/RESULT.json). Choosing where to stop this way requires the answers.

| Order | First full prefix | Additional chart joins | Total metered work |
|---|---:|---:|---:|
| Residual | 15 | 2,443 | 1,697,988,096 |
| Direct | 25 | 2,434 | 1,698,470,112 |
| Contraction | 38 | 2,541 | 1,699,810,509 |
| Spectral | 37 | 2,522 | 1,699,848,022 |
| Random | 45 | 2,573 | 1,700,141,872 |

The [work envelope](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/residual/envelope.tsv) gives the best measured coverage affordable at each total work cap on the original comparison grid, before the retrospective boundary checks. At 26 million units above plain repair, spectral reached 12, contraction six, random five, direct two and residual two. At 35 million, direct reached 38 and the residual 15-mark run exceeded the allowance by 49,367. At 36 million residual reached all 39. The envelope also uses hindsight. It does not charge for experimenting with multiple settings.

Plain repair cost 1,662,938,729 and unrestricted exchange 1,663,565,106. Each run had a fresh allowance of 60 billion native work units, 4,096 MiB and 300 seconds. Expansion had a local one-billion cap. Mode work is included in selection. At 47 additions contraction used 15,368 mode units and spectral 302,177. The residual run at 15 used 112,393. Chart costs dominate. We draw no timing conclusions from these concurrent runs.

| Direct additions | Active heads | Extra joins, reused / cold | Expansion work, reused / cold |
|---:|---:|---:|---:|
| 0 | 81 | 1,422 / 39,016 | 20,594,691 / 35,773,647 |
| 16 | 91 | 2,380 / 39,960 | 34,579,770 / 49,546,393 |
| 47 | 102 | 2,601 / 40,169 | 37,526,670 / 52,490,037 |

All three cold and incremental runs matched on the seed list, ranked menu and entire frontier. At 47 additions the incremental solver reused 36,584 internal partitions. Eliminating 93.5% of the joins saved 28.5% of expansion work and 0.87% of end-to-end work. The latter includes the first pass, tracing, assignment and verification.

## Other donor pools

The [18 comparisons](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/panel.tsv) used direct order with up to 47 additions. Reversing H and B reproduced the same expansion. FB had two seeds and zero neighboring additions. FH had eight seeds and 19 neighbors. Neither improved on the first pass, which already covered all three FB and nine FH strict supports at best TOTAL 59,414. The twelve d-series rows including the two d4 order checks, the later Startmat pair and the five-input pool adding both 59,406 phase C literals to F,H,B produced no seeds. The latter pools stayed at 59,407 and 59,406 respectively. The ordering repeats are sensitivity checks. Only FHB and its repeat had previously missed supports to recover.

All published tree hashes matched the prior independently checked trees. A [separate check of the five-input pair](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/verify_cross.json) confirmed names, selected partitions, literal scores and optimal fixed-tree assignments. Proposal prices are advisory. Each run published only its winner.

## A cheaper feasibility screen to test

An additional [offline check](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/reachable.tsv) asks whether a candidate and the pivot can even occur together. Charge one per nonpivot mark. Every unused sibling has an unmarked completion. In a bottom-up pass keep the cheapest path to the pivot and the two cheapest distinct child slots. In a top-down pass keep the minimum cost to each parent with and without a pivot requirement in its exterior. For a proposed edge, the pivot can be above its parent, in another slot, or below its chosen child. Taking the least of these three possibilities prices structural feasibility in linear time in the admitted grammar.

Thirty-five neighbors can coexist with the pivot at some root. Focusing on root 13, the most frequent root among first-pass offers using the pivot, leaves 29. Restricting that root to the pivot plus a single candidate would lose one hidden quartet. Allowing one more mark preserves all 11 useful neighbors. Filtering the existing residual list to structurally feasible marks at this root would bring complete recall to 13 additions. This is a retrospective rank calculation. Other roots and traces omitting the pivot can still matter. A safe scheduling experiment would postpone the other marks and retain the original fallback.

## Reproduction

Use an installed public build, the sibling archives and an unused directory. For parallel execution pass a comma-separated list of available logical processors with `--cpus` on each run command. The archived [first panel](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/PLAN.json) used build e226b7f6. The [follow-up](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/residual/PLAN.json) used installed build 9191e22d with residual ordering. Plain work and both direct 47 controls agreed between builds. The grader checks those counters and the two expansion traces after normalizing the added residual flag.

```bash
q=docs/atg/expand_frozen.py
bin=/path/to/larch3
out=$(mktemp -d)/frozen
python3 -B "$q" run "$out" --binary "$bin"
python3 -B "$q" grade "$out"
python3 -B "$q" run "$out/residual" --binary "$bin" --residual
python3 -B "$q" grade "$out/residual" --residual
python3 -B "$q" run "$out/boundary" --binary "$bin" --boundary
python3 -B "$q" grade "$out/boundary" --boundary
python3 -B "$q" check-cross "$out/verify_cross.json"
python3 -B "$q" reach "$out"
```
