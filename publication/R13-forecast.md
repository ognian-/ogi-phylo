# R13 · Which rows start paying when the partner changes?

A row can have zero payment alone, then help a different bank use its remaining capacity. Here we forecast activation of existing inequalities, including ingredients of paid cuts. A payment is a choice in one checked packing. It does not establish that the row is indispensable or that adding it raises the integer lower bound. This is an offline experiment and does not change certification policy.

**Keep the private occurrence prices.** Across the two informative held-out datasets, their inclusion raised average precision from 0.00647 to 0.03629. The residual spectrum improved the ordering of distant pairs relative to the direct partner model, but every hit in its 64-row lists was already in the direct lists. Only one dataset exhibited a change of active rows between the two partners. The temporal models therefore still lack an independent test.

## Joint fits and a directed switch

[Panel design](benchmark-r13-panel.sh) uses one focal bank A and two candidate partners B and C for each dataset. A standalone full fit on each of A, B and C supplies prices on all sites and private occurrence columns. AB and AC are two independent joint fits on these same inputs. Their common sites share capacity. Their private occurrence columns remain separate.

| Dataset | A | B | C |
|---|---|---|---|
| d1 | R12 feedback | Early portfolio | Early control |
| d3 | R12 continuation | Early portfolio | Early control |
| d4 | R12 late native | R12 integrated | R7 early |

The candidate partners have equal block overlap with A within each dataset. On d1 neither partner shares a block with A, so only sites can bridge the two price systems. On d3 each matches 1,376 of 1,700 blocks but only 2,849 of 9,140 private A columns. On d4 each matches all 964 blocks and all 9,730 private A columns. This changes how informative the occurrence substitutions can be. Dataset identity and overlap are confounded.

Three questions separate recognition of valuable rows from recognition of **which partner** makes them valuable.

1. For each side, which unpaid rows in its solo fit will the joint packing pay? Both sides count. The other side's prices and old payments are observable before solving.
2. On A, score every dormant row under B and C. Among rows paid on just one side of this comparison, did the higher score select the paying partner? This conditional test is evaluated after ranking. An A-only score must tie. Equal credit goes to tied predictions, and balanced accuracy weights the two directions equally when both exist.
3. Given the completed AB fit, which unpaid A rows will AC pay? This includes a `sidelined` subset that A paid alone. No AC label enters that dataset's AB→AC predictors. We use only this direction. Both joint fits start from the original A, so the comparison measures a prospective change of partner on a fixed bank. It does not model warm-starting AC on a modified AB grammar.

### Held-out results

| Dataset | AB activations on A / B | AC activations on A / C | A rows paid under one partner only, among solo-dormant rows |
|---|---:|---:|---:|
| d1 | 0 / 0 | 0 / 0 | 0 |
| d3 | 15 / 0 | 15 / 0 | 0 |
| d4 | 20 / 49 | 21 / 13 | 39 |

These are payments on the returned checked slates. All solo fits converged. The [native panel](../docs/atg/origins/partner-panel.tsv) includes the replacement d1 runs accepting one-sided output, both marked limited. They returned the original 317 A payments and none on the second side. This leaves possible alternative packings unresolved. The original d3 AB attempt hit a limit. Both d3 joint results use matched ordinary pricing, while the other datasets use partial pricing with full checks. Both d3 and d4 joint pairs converged. No new frontier score is claimed.

| Features | ROC AUC | Average precision | Hits in first 64 | Payment mass recovered |
|---|---:|---:|---:|---:|
| Local controls | 0.884 | 0.00693 | 0.250 | 1.29% |
| Local and partner exposures | 0.874 | 0.00527 | 0.500 | 2.59% |
| Local and solo site prices | 0.888 | 0.00647 | 0.000 | 0.00% |
| Local and all solo prices | 0.957 | 0.03629 | 1.375 | 4.28% |
| Paired direct features | 0.899 | 0.01488 | 0.875 | 3.51% |
| Paired plus residual spectrum | 0.916 | 0.01299 | 0.375 | 0.96% |
| Add a second spectrum after a walk | 0.936 | 0.01485 | 0.500 | 1.39% |

The [six informative cases](../docs/atg/origins/partner-coverage.tsv) comprise two sides from d3 and four from d4. Each model trains on the opposite dataset. We average within each dataset first and give d3 and d4 equal weight. For all solo prices, the four d4 sides AB-A, AB-B, AC-A and AC-C contributed 0, 4, 5 and 2 hits. Both d3 comparisons had AUC 0.960 and zero hits. The table therefore reports **(11/4 + 0/2) / 2 = 1.375**. The d3 labels coincide under the two partners. These are repeated measurements on the same bank.

The broader target including cut support gave the same ordering at the top, with average precision 0.02033 for full solo prices. Only three d4 sides used new cut inputs, with 5, 3 and 3 activations. As with the switch target, no other dataset provided positive examples for a held-out test on d4. See [all models by family](../docs/atg/origins/partner-summary.tsv) and the [per-case scores](../../ogi-phylo-results/larch3-r13.0nYf7N7K/forecast/report/scores.tsv).

### A recovery effect on d4

Of the 339 rows paid by A alone, AB sidelined 269, then AC restored 254 of those. Restorations account for **254 of the 274** apparent new payments after the switch. On the 41,834 AB-dormant rows, a binary score giving priority to any former solo payment already achieves ROC AUC 0.963 and average precision 0.876. Random tie-breaking within that group would recover 60.4 rows in 64 places on average. Among rows unpaid by A alone the partners diverge sharply. Just one row activated under both, 19 under B alone and 20 under C alone.

After observing this effect we [split the reported rankings](benchmark-r13-forecast-strata.sh) between rows sidelined by AB and rows dormant in both the solo and AB slates. The script inserts a reporting group in a temporary source copy, then checks the original held-out score hashes and all pre-existing metrics. No refitting takes place within the strata.

Among the 41,565 rows dormant in both slates, just 20 became paid. The [fixed scores](../docs/atg/origins/partner-strata.tsv) had average precision 0.00998 for the signed solo margin, 0.00422 for the leading residual amplitude and 0.00195 for the leading mode of directed changes. The binary former-payment score ties on this group, giving 0.00048. None of those scores hit in the first 16. Testing a learned temporal rule requires another dataset with genuine switches.

### Choosing a partner after screening on d4

The same exploratory pass compared [individual score components](../docs/atg/origins/partner-fixed.tsv) without training. On the 39 rows activated by just one partner, both leading residual amplitude and two-mode leverage chose the paying partner **27 times**. Each got 15 of 19 B-only rows and 12 of 20 C-only rows right, for 69.5% balanced accuracy. Scoring the signed margin under incoming site prices instead chose B on all 39. In the much harder absolute ranking task, solo margin had average precision 0.00811 across d4 sides, compared with 0.00404 for leverage. Neither spectral component found any first payments in the top 64.

The [trained partner scores](../docs/atg/origins/partner-switches.tsv) reached 28 of 39, using either partner exposures or all paired direct controls. Adding the first spectrum yielded 27 and adding both spectra yielded 26. The evidence supports a partner effect but gives no reason to replace the direct ranking. There is only one informative pair of partners.

The [screening diagnostic](benchmark-r13-forecast-choice.cpp) asks whether the choice signal survives a realistic shortlist. Rank dormant A rows by solo margin, breaking ties by original ordinal. For every selected row, allow one partner, using only the two precomputed scores for that row. The [counts](../docs/atg/origins/partner-choice.tsv) credit half of ties and allow the same row to pay in both fits.

| Rows screened | Always B | Always C | Uniform expectation | Incoming margin | Leading residual amplitude | Residual leverage |
|---|---:|---:|---:|---:|---:|---:|
| 64 | 0 | 1 | 0.5 | 0 | 0 | 0 |
| 256 | 0 | 4 | 2 | 0 | 2 | 1 |
| 1,024 | 3 | 6 | 4.5 | 3 | 5 | 3 |
| 41,585 | 20 | 21 | 20.5 | 20 | 28 | 28 |

Most of the gain appears beyond the shortlists. With every row offered, leading amplitude and leverage reached 2.203 and 2.221 units of payment weight, versus 1.815 for B and 1.290 for C. These totals combine data from two solves and have no interpretation as a packing or bound. This is one partner pair with many correlated decisions. Selecting either partner for a row in isolation may also change what other rows pay in a new solve.

## Earlier transfers

The archived [R12 experiments](R12.md) retain checked payment slates, with no full price trajectories. We reconstructed the old sparse inequalities and cut dependencies from twelve receipts and snapshots. On the receiver side we check each earlier row after shifting cut ordinals past any appended primitives. On the donor side we translate the **shape and incidence** subsequence in append order. All shapes transfer. An incidence needs a matching site set for every touched block. A private column matches by block site set and first-observation rank, including the reference. Every translated right-hand side, divisor and signed coefficient must match.

| Output | Old receiver rows newly paid / dormant | Transferred donor shapes or incidences newly paid / dormant | New to receiver and never previously used by donor, paid or used in a cut / eligible |
|---|---:|---:|---:|
| d1both | 0 / 21,506 | 0 / 5,852 | 0 / 5,789 |
| d4transfer | 66 / 33,332 | 30 / 10,958 | 24 / 10,635 |
| d4native | 36 / 37,737 | 3 / 6,298 | 3 / 4,037 |
| d4integrated | 49 / 37,737 | 26 / 10,958 | 21 / 10,565 |
| d4combined | 33 / 52,784 | 5 / 21,403 | 4 / 3,487 |

Here “new” compares row kind, index, right-hand side, divisor and translated coefficient vector with the old receiver. Counts retain donor duplicates. The last row recovers the four dormant donor ingredients highlighted by the R12 manual audit. The integrated and d1both fits included one and two feedback rounds respectively. This group combines several changes beyond partner choice. Reconstructing the twelve old slates took 57,796,475,596 native work units across 346.1 elapsed seconds. The [archive](../../ogi-phylo-results/larch3-r13.0nYf7N7K/forecast/legacy/) records individual costs, excluding original search.

Only d4 had any activations, so training on other archived datasets could not test discrimination. We compared fixed rankings instead. The direct panel consists of eight signed row responses to old positive and negative column loads, overlap, differences and paid cut activity. It uses no imputed price. `pressure` is the mean partner positive load across the row's columns, taking unmatched columns as zero. After seeing low receiver AUC for high pressure we also tested the reverse order and the spread of the eight responses. These controls are exploratory.

| R12 dormant rows | Ranking | ROC AUC | Average precision | Hits in first 64 | Payment mass recovered |
|---|---|---:|---:|---:|---:|
| Receiver | Degree | 0.432 | 0.00101 | 0 | 0% |
| Receiver | Low partner pressure | 0.805 | 0.00463 | 0.5 | 0.64% |
| Receiver | Leading residual mode after one walk | 0.705 | 0.01087 | 3 | 8.21% |
| Donor | Degree | 0.519 | 0.00204 | 0.25 | 0.09% |
| Donor | Low partner pressure | 0.635 | 0.01787 | 1 | 8.70% |
| Donor | Residual leverage | 0.711 | 0.00626 | 1 | 22.14% |

The apparent donor mass advantage rests on one row accounting for 84.6% of the three activated d4native payments by weight. Receiver smoothing found seven rows on d4transfer, one on d4native, four on d4integrated and zero on d4combined. Within incidence rows the average precision difference almost vanished, 0.00685 against 0.00674. These four related transfers cannot establish generalization.

## What changes when the same banks share occurrences?

On d4 the R13 AB joint and the R12 combined transfer use exactly the same two source banks. The [paired audit](benchmark-r13-forecast-contrast.cpp) checked all 95,056 rows after translating private occurrence ranks into B coordinates, including each cut's input multipliers. Joint pricing shared only sites and reached 11,053.6452, yielding 11,054. Transfer shared matching occurrences too and reached 11,054.3738, yielding 11,055.

| Rows dormant both in the original and the solo fit | Paid by joint | Paid by transfer | In both | In either |
|---|---:|---:|---:|---:|
| A, the late native donor | 20 | 5 | 2 | 23 |
| B, the integrated receiver | 49 | 33 | 10 | 72 |
| A shapes and incidences with no equal inequality in B | 4 | 4 | 2 | 6 |
| Distinct aligned inequalities across both banks | 57 | 34 | 11 | 80 |

Only 12 of 95 activated row identities recur. Even after merging duplicates by normalized right-hand side and signed coefficients in B coordinates, only 11 of 80 recur. This last comparison treats two private occurrences as comparable for analysis. They remain independent in the joint LP. The third row checks equality against **all** B inequalities, which removes two more candidates than the earlier comparison using kind and index. The [detailed counts](../docs/atg/origins/partner-contrast.tsv) include cut inputs. A predictor should condition on how the partner enters the solve. The observed selection changes also reflect solver paths and possible alternative optima, so this one comparison cannot isolate a causal effect.

## Measurements and controls

The [reader](benchmark-r13-forecast-data.hpp) requires a complete single frame, finite prices on every coordinate and signed loads matching the reported residual capacities within 0.00001. Joint versus solo comparisons require the same observation and reference, input proof digest, initial payments, blocks, primitive and cut catalogues. The [driver](benchmark-r13-forecast.sh) checks SHA-256 against the native result. Only the native checkers establish validity.

The [feature builder](benchmark-r13-forecast-features.hpp) uses separate fits plus the optional completed AB history. It never receives the outcome fit.

* `local` uses row type, right-hand side, width, degree, absolute coefficients, old payments, cut use, support position, overlap with paid columns and block load. `partner` adds matched partner exposures including peak load complementarity. `site` and `full` instead add solo site prices, then private occurrence prices and tightness. `pressure` alone ranks the positive margin obtained by substituting partner site prices while holding private prices fixed.
* `paired` combines these features and summarizes eight sensitivity probes. Each response is the inverse hyperbolic sine of the signed margin, scaled by the row divisor before transformation. The probes keep solo prices, replace shared sites by the partner's prices, interpolate site prices at 50%, take their maximum or minimum, replace only matched occurrence prices, replace all matched prices, or use partner sites with maximum matched occurrence prices. These hypothetical prices need not be feasible. The score includes a local average over neighboring rows.
* `spectrum` removes selected structural, price and response controls from the eight columns, then diagonalizes their 8 × 8 Gram matrix. Features are leading amplitude, residual amplitude beyond the first two modes, logarithmic leverage, and the fraction of energy retained. Tied eigenspaces stay intact. `diffused` adds the same decomposition after averaging through one row–column–row walk. Each primitive used by cuts contributes an additional token shared with those cuts. No dense row kernel is constructed.
* On the swap, `temporal` adds prior payments, ingredient use, margins, changes in margins and neighboring movement to `paired`. `combined` joins those fields with both spatial spectra. `change` augments `temporal` with summaries of four directed changes split into increases and decreases. These track movement from solo to AB prices, from AB to two prospective C substitutions, and in payment plus cut exposure from solo to AB. `change_spectrum` adds a residual decomposition of those eight channels, `change_diffused` adds the decomposition after a walk, and `all` includes the two spatial spectra too.

The [analysis](benchmark-r13-forecast.cpp) fits class-balanced least squares against ±1 with ridge penalty 0.01. Every fold holds out a complete dataset with every related bank, side and outcome. Each training dataset has equal weight shared among its two-class cases. Each feature is centered and scaled over its own known focal bank, with standard scores clipped to ±6. Scores are rankings. Results average two-class cases within datasets and then average datasets. Cases lacking a class remain in the coverage counts. There are at most three independent dataset groups.

`payment` counts newly positive direct weights. `ingredient` counts newly used primitive inputs to a selected cut, among previously unused inputs with at least one known cut. `support` counts either form of use among rows with neither. `loss` counts formerly paid rows losing direct payment. Indirect weight sums cut payment times input multiplier divided by the cut's generation divisor. These exposure totals can count the same cut more than once. ROC AUC and step-function average precision group tied scores. Shortlists use fixed input row order to break ties. Family and sidelined lists use 16 places, overall lists 64. `extra_vs_control` reports hits outside the degree shortlist for archives, outside the local shortlist through `paired`, and outside the `paired` shortlist for its extensions. It does not deduct displaced hits.

## Reproduction

The 15 included native fits consumed 751,012,173,176 work units, of which 571,135,770 went to history emission, and 10,455,932,369 verification units. Their summed elapsed time was 4,359 seconds. This excludes original acquisition, failed attempts, and separate comparisons. The full [primary analysis](../../ogi-phylo-results/larch3-r13.0nYf7N7K/forecast/report/) took 15.86 seconds on one shared-machine worker with 454 MiB peak RSS, including 2.80 seconds for decomposition. The [supplement](../../ogi-phylo-results/larch3-r13.0nYf7N7K/forecast/subgroups/) took another 30.66 seconds during thermal throttling. Its score hashes and existing per-case metrics match the original exactly. Where no training fold exists, the fixed scores run against an empty control shortlist. Ignore their `extra_vs_control` field in those cases. These figures do not estimate online savings.

The archived extraction needs the original R12 Ninja build, compiler and linked native libraries. The ranking analysis uses a host C++20 compiler and Bash. The [fixture tests](benchmark-r13-forecast.test.sh) exchange held AC outcomes while checking score hashes for every forecast in the held dataset. They also reject changed input identities, missing prices, inconsistent residuals and incomplete frames.

~~~bash
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r12.SDetaCcP
S=$A/larch3-r13.0nYf7N7K
T=$(mktemp -d)
publication/benchmark-r13-forecast-archive.sh "$A" "$R" "$T/legacy"
publication/benchmark-r13-forecast.sh "$T/legacy" "$S/panel" "$T/report"
publication/benchmark-r13-forecast.test.sh "$T/report/forecast"
publication/benchmark-r13-forecast-strata.sh "$S/panel" "$T/report" "$T/strata"
(cd "$T/report" && sha256sum --quiet -c SHA256SUMS)
g++ -std=c++20 -O2 publication/benchmark-r13-forecast-contrast.cpp -o "$T/contrast"
"$T/contrast" "$T/legacy" "$S/panel" | cmp - docs/atg/origins/partner-contrast.tsv
g++ -std=c++20 -O2 publication/benchmark-r13-forecast-choice.cpp -o "$T/choice"
"$T/choice" "$S/panel" d1 d3 d4 | cmp - docs/atg/origins/partner-choice.tsv
~~~
