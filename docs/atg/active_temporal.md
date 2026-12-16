# Predicting donor choices across producer schedules

The best registered selector by total regret in this experiment was **direct without reply-set features**. The full spectral lift led both direct variants when paths came first at 1M. Its lead disappeared at 5M and with delayed paths. The most useful positive result was that a local block's price and its whole-alignment cost can be computed jointly on the physical grammar, even with many tied derivations.

## A fully observed menu

The [temporal plan](../../../ogi-phylo-results/atg-active.yHXtlBEJ/temporal/plan.json) and [panel plan](../../../ogi-phylo-results/atg-active.yHXtlBEJ/panel/plan.json) precede generation. We used the previous memory release on 64 new synthetic founders, seed 7719319, disjoint from 2,112 predecessors. Each start used the same hold and wide prefix. The 449 equal-cost rooted NNI parents produced 438 eligible parents, 2,329 improving first moves and 12,866 improving replies. Each parent supplied its cheapest strict terminal with lexical canonical ties, stopping after the first move when no improving reply existed. The enumeration covered 12,905 paths and 8,137 distinct terminals summed within founders. Both proposed trees were physically materialized and independently repriced.

After the [menu seal](../../../ogi-phylo-results/atg-active.yHXtlBEJ/temporal/menu.json), the panel drew up to two eligible parents per founder without replacement by independent hash order. Sixty-two founders had two sampled choices, one had one, and test-034 used the no-donor fallback. All 125 sampled pairs and all 64 ordinary controls received all four schedules, yielding 756 eight-job continuations. Paths ran first or after five jobs on each reset at a requested cap of 1M or 5M. No selector controlled which responses were acquired. Blinded runs could proceed during fitting. The [forecast lock](../../../ogi-phylo-results/atg-active.yHXtlBEJ/temporal/lock.json) fixed all forecasts, choices and sensitivity predictions before held inspection. The [panel report](active_panel.md) covers replay, costs, controls and paired uncertainty.

## Which block gains survive?

Each physical node keeps its stored genome and named child partition for identity. Each slot permits its actual children. Internal states remain free. The registered forecast builds a persistent source, neutral and terminal chart, refreshing changed parents and ancestors. On the two updates it recomputed 4,687 of 36,237 internal node entries. Six triples use one occurrence each from the 18 most frequent distinct biallelic patterns, tied by first column. The full objective includes every column and the reference edge.

For derivation D write C for its full cost, B for one triple's cost, f for min C and b for min B. Three channels answer different questions.

* The penalty is min C among B=b, less f. An arbitrary optimal block witness could overstate it.
* The deficit is min B among C=f, less b. Zero means at least one full optimum preserves this block optimum.
* The near deficit allows C up to f+1. Different triples can use different derivations. Within each query the block and the full cost always use the same derivation.

Of 199 strict block improvements after both admissions, 195 had zero penalty and four required a full loss. Across all 750 final block queries, 155 had positive deficits. One extra full unit left 152 positive. Thus even a block with unchanged minimum can conflict with the new full optimum. These are restricted grammar measurements. They supply no unrestricted parsimony certificate.

### An exact alternative to derivation enumeration

The registered small-panel oracle enumerated up to 10,000 derivations, with independent eight-state triple and singleton checks. As a secondary scalability experiment, [the compact computation](active_temporal_compact.py) reads actual published physical edges and merges equal Fitch boundary signatures. For biallelic data, two masks record columns forced to reference or alternate. Pending multifurcations store threshold masks for the number of children demanding each allele. The minority count is the internal cost, majority determines the outgoing mask, and ties send ambiguity. The fixed reference charges forced alternate columns.

For each signature retain derivation count, f, full-optimum multiplicity, and the per-block tuple (b,q,r,n) with q the minimum full cost at b, r the minimum block cost at f and n the minimum block cost through f+1. A slot union adds counts, minimizes (b,q) and (f,r) lexicographically and adds tied full multiplicities. For n, branches at f contribute n and those at f+1 contribute r. A Cartesian product multiplies counts and ties and adds the objectives and conditional minima. Its one-unit channel is min(n₁+r₂,r₁+n₂) because integer nonnegative excess can be spent in at most one factor. Common transition costs then shift each channel. These operations are exact since equal signatures have identical effects above the interface.

All channels, counts and ties matched the oracle on 495 prior and 375 fresh stages. Source bytes agreed across clocks. There were 393 and 313 distinct physical inputs, respectively. Peak partial signature counts were 44 and 42, versus maximum derivation counts of 51 and 80. A deliberately favorable fixture with forty independent quartets and shared outgoing signatures represented 2⁴⁰ derivations in 521 local products. Its second block minimum 40 requires full cost 200, while full cost 160 gives block 80 and slack one gives 79. Distinct signatures can still grow exponentially. The fixture establishes exact aggregation under reuse. Runtime on larger mixed data remains open. Ten tests include 200 randomized channel comparisons and 40 mixed-boundary grammars checked by exhaustive ancestral-state assignment. The compact verifier rejects ambiguous and multiallelic observations.

## Registered forecasts

Training used [the previous panel](memory_temporal.md), 165 measured donor pairs crossed with the same four schedules. Its earlier candidate selection limits transfer. All forecast methods saw identical sampled choices. The direct model used standardized ridge, normalized used degree-scaled incidence, and spectral added 24 fixed probes of off-diagonal products and applied a ridge filter in the singular basis. Residual applied the lifted filter after direct regression. Shuffle permuted residual labels within founder and schedule. No-reply retained immediate moves and follow-up opportunities from the delivered terminal while suppressing the eleven reply-set features from the previous ablation. Price chose the cheapest delivered pair. Lexical ties were fixed.

Features include physical slot growth and coherent triple gains, compensation, conditional mask changes, strict follow-up gains, legal reply overlap, and interactions with the schedule. For each of four job pairs and each producer family (paths, paid and other), separately predict the probability of at least one visit and the total gain conditional on visiting. Clip probabilities to [0,1] and conditional gains at zero. Sum their products from the initial physical score to forecast each stage. The grade checks all 42,000 bins and score conservation. Scores pool within tip symmetries preserving the starting tree, both donors and physical price, leaving 114 distinct groups among 125 sampled choices. Work is forecast separately on named actions. Fitting gives equal mass to founder by clock within each target.

## Held outcomes

Each cell gives **regret at eight jobs / regret at 64M suffix work**, lower better. The reference is the better sampled donor on that clock, with the last affordable published checkpoint for the work measure. Ordinary is a separate control. Totals across clocks reuse founders. They summarize this crossed panel and do not provide independent replicates.

| Rule | Early 1M | Early 5M | Late 1M | Late 5M | Total |
|---|---:|---:|---:|---:|---:|
| Price | 79 / 48 | 64 / 49 | 38 / 29 | 43 / 34 | 224 / 160 |
| Direct | 89 / 54 | 48 / 33 | 24 / 18 | 32 / 23 | 193 / 128 |
| No-reply | 86 / 55 | 39 / 24 | 24 / 18 | 29 / 23 | 178 / 120 |
| Normalized | 77 / 56 | 44 / 39 | 40 / 31 | 33 / 24 | 194 / 150 |
| Spectral | 73 / 49 | 58 / 50 | 37 / 28 | 32 / 23 | 200 / 150 |
| Residual | 101 / 70 | 40 / 25 | 32 / 23 | 36 / 27 | 209 / 145 |
| Shuffle | 101 / 70 | 39 / 24 | 44 / 35 | 39 / 30 | 223 / 159 |

Spectral changed 20, 18, 19 and 17 direct choices respectively. Terminal wins and losses were 8–6, 4–6, 3–8 and 3–4. Against no donor the spectral selector saved 94, −10, 267 and 291 at eight jobs, or 86, −34, 223 and 239 at 64M. The early 5M control deserves special attention since the extra structural proposal can hurt.

[Forecast losses](../../../ogi-phylo-results/atg-active.yHXtlBEJ/temporal/losses.tsv) distinguish level from ordering. Pooled founder-weighted terminal RMSE was 5.98 normalized, 6.13 direct, 6.21 no-reply and 6.28 spectral. Within-founder centered RMSE was 1.97, 2.00, 2.05 and 2.07 respectively. Price alone reached 1.79 centered. Work RMSE in millions was 29.46, 11.89, 11.33 and 37.58. Good absolute forecasts leave considerable uncertainty between actions.

The [producer audit](../../../ogi-phylo-results/atg-active.yHXtlBEJ/temporal/calibration.tsv) found a paid visit in 61.1% of job pairs and a paths visit in 39.2%, with equal founder weight. Direct Brier losses were 0.112 and 0.107 versus spectral 0.135 and 0.133. In a separate split audit of 4,000 donor jobs, 711 of 4,404 initially absent reply incidences appeared in admitted offers and 640 survived in the final witnesses. Restricting to replies outside the initial strict NNI and first-move sets left 179 of 2,260 observed, 144 retained. Paths first surfaced 144 of those 179, paid 35. Split overlap gives structural evidence only. It cannot attribute a gain causally.

### Exploratory ablations and next experiment

Frozen sensitivity predictions yielded total regret of 195 / 131 direct and 214 / 163 spectral without access conditioning, 204 / 146 and 208 / 155 without compensation, and 214 / 142 for direct with clock inputs zeroed. These small differences warrant replication. Picking an optimal donor independently per clock in hindsight saved 81 over the best fixed donor per founder at eight jobs (19 founders contributed), or 60 at 64M (15 founders). Compared with its own single predicted choice averaged over clocks, no-reply saved 44 / 38 and spectral 25 / 11. These comparisons have different baselines.

Next, predict the signed difference between two actions' conditional gains on the same producer. Separate the probability of visiting paths from the probability of actually using a split unavailable to the immediate neighborhood. Estimate those terms on measured reply uptake and retain a direct/no-donor control on a new independent draw. The current evidence supports retaining the compact exact profile as a research feature and withholding any default spectral switch.

## Cost and reproduction

The two-lane full-menu pass used 5.06 CPU seconds enumerating and 106.17 CPU seconds delivering and checking physical bytes, 63.01 seconds elapsed. Feature passes used 9.25 prior and 22.43 fresh CPU seconds including complete menu context. Fitting and sealing took 3.31 CPU seconds. These offline costs are additional to native work. The separate compact replay and uptake checks are validation costs. The [archive](../../../ogi-phylo-results/atg-active.yHXtlBEJ/temporal/) contains the forecasts, stage channels, audit tables and raw logs.

```sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
U=$(realpath ../ogi-phylo-results/atg-active.yHXtlBEJ)
python -B -m unittest discover -s docs/atg -p 'active_temporal_test.py'
python -B docs/atg/active_temporal_prefix.py "$U" --check
python -B docs/atg/memory_temporal_validate.py "$U"
python -B docs/atg/active_temporal_profiles.py "$U" --check
python -B docs/atg/active_temporal_profiles.py "$U" --fresh --check
python -B docs/atg/active_temporal.py "$U" --check
python -B docs/atg/active_temporal_compact.py "$U" --check
python -B docs/atg/active_temporal_uptake.py "$U" --check
python -B docs/atg/active_temporal_grade.py "$U" --check
```
